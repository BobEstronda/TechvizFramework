#include "InteractivePointWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InteractivePointActor.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "InteractivePointWidget"

namespace InteractivePointEase
{
	// 0..1 -> 0..1, slow at both ends.
	static float Smooth(float Alpha)
	{
		Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
		return Alpha * Alpha * Alpha * (Alpha * (Alpha * 6.f - 15.f) + 10.f); // smootherstep
	}

	// Moves Value toward Target so that a full 0..1 trip takes Seconds.
	static float Step(float Value, float Target, float DeltaTime, float Seconds)
	{
		return Seconds > 0.f ? FMath::FInterpConstantTo(Value, Target, DeltaTime, 1.f / Seconds) : Target;
	}
}

// =====================================================================================================================
// Dot (Slate)
// =====================================================================================================================

struct FInteractivePointBubbleStyle
{
	float Diameter = 30.f;
	float HoverScale = 1.6f;
	FLinearColor DiscColor = FLinearColor::White;
	FLinearColor ShadowColor = FLinearColor::Black;
	FLinearColor MarkColor = FLinearColor::White;
	FLinearColor RingColor = FLinearColor::White;
	FLinearColor EdgeColor = FLinearColor::Black;
	float ShadowWidth = 0.2f;
	float MarkWidth = 0.16f;
	float DashGap = 0.16f;
	float DashSpan = 40.f;
	float DashSpeed = 12.f;
	float HoverTime = 0.28f;
	float StateTime = 0.35f;
	float PressedScale = 0.9f;
	float PressTime = 0.08f;
};

class SInteractivePointBubble : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SInteractivePointBubble) {}
		SLATE_EVENT(FSimpleDelegate, OnClicked)
		SLATE_EVENT(FSimpleDelegate, OnPressed)
		SLATE_EVENT(FSimpleDelegate, OnReleased)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OnClicked = InArgs._OnClicked;
		OnPressed = InArgs._OnPressed;
		OnReleased = InArgs._OnReleased;
		SetCanTick(false);
		RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SInteractivePointBubble::Animate));
	}

	void SetStyle(const FInteractivePointBubbleStyle& InStyle)
	{
		Style = InStyle;
		Invalidate(EInvalidateWidgetReason::Layout);
	}

	void SetState(EInteractivePointState InState, bool bInstant)
	{
		State = InState;
		if (bInstant)
		{
			RingAlpha = RingTarget();
			ChosenAlpha = State == EInteractivePointState::Chosen ? 1.f : 0.f;
			PreviewAlpha = State == EInteractivePointState::Preview ? 1.f : 0.f;
		}
	}

	void SetHighlighted(bool bIn, bool bInstant)
	{
		bHighlighted = bIn;
		if (bInstant)
		{
			HoverAlpha = bIn ? 1.f : 0.f;
		}
	}

	// Disc radius hovered + dark ring + widest mark + the 1 px edge, with a little room for the antialiasing.
	float MaxRadius() const
	{
		const float Radius = Style.Diameter * 0.5f * Style.HoverScale;
		return Radius * (1.f + Style.ShadowWidth + Style.DashGap + Style.MarkWidth * 1.3f) + 3.f;
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(MaxRadius() * 2.f);
	}

	bool IsPressed() const { return bPressed; }

	// ---- Button behaviour -------------------------------------------------------------------------------------------

	virtual bool SupportsKeyboardFocus() const override { return false; }

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!IsEnabled() || !IsPressButton(MouseEvent) || !IsOverDot(MyGeometry, MouseEvent.GetScreenSpacePosition()))
		{
			return FReply::Unhandled();
		}
		Press();
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	// A fast second click arrives as a double click: treat it as another press.
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		return OnMouseButtonDown(MyGeometry, MouseEvent);
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!bPressed || !IsPressButton(MouseEvent))
		{
			return FReply::Unhandled();
		}
		const bool bOver = IsOverDot(MyGeometry, MouseEvent.GetScreenSpacePosition());
		Release();
		if (bOver && IsEnabled())
		{
			OnClicked.ExecuteIfBound();
		}
		FReply Reply = FReply::Handled();
		if (HasMouseCapture())
		{
			Reply.ReleaseMouseCapture();
		}
		return Reply;
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
	{
		Release();
	}

	virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override
	{
		// Hand over the round area only (the widget box is wider than the disc).
		if (IsEnabled() && IsOverDot(MyGeometry, CursorEvent.GetScreenSpacePosition()))
		{
			return FCursorReply::Cursor(EMouseCursor::Hand);
		}
		return SLeafWidget::OnCursorQuery(MyGeometry, CursorEvent);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		using namespace InteractivePointEase;

		const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
		auto Faded = [Opacity](FLinearColor Color) { Color.A *= Opacity; return Color; };

		const float Hover = Smooth(HoverAlpha);
		const float Ring = Smooth(RingAlpha);            // 0 dashes, 1 full ring (Escolhida / Em prévia)
		const float Closed = FMath::Max(Hover, Ring);    // how far the dashes closed into a ring
		const float Chosen = Smooth(ChosenAlpha);
		const float Preview = Smooth(PreviewAlpha);

		const float PixelScale = FMath::Max(AllottedGeometry.Scale, 0.01f);
		const float Pixel = 1.f / PixelScale;            // one screen pixel in local units
		const FVector2f Center = FVector2f(AllottedGeometry.GetLocalSize()) * 0.5f;
		const float Radius = Style.Diameter * 0.5f * FMath::Lerp(1.f, Style.HoverScale, Hover) * FMath::Lerp(1.f, Style.PressedScale, Smooth(PressAlpha));
		const float ShadowOuter = Radius * (1.f + Style.ShadowWidth);
		const float MarkInner = ShadowOuter + Radius * Style.DashGap * (1.f - Closed);
		const float MarkOuter = MarkInner + FMath::Max(Radius * Style.MarkWidth * (1.f + 0.3f * Preview), 1.5f * Pixel);
		const FLinearColor MarkColor = FMath::Lerp(Style.MarkColor, Style.RingColor, Chosen);

		const FSlateResourceHandle White = FCoreStyle::Get().GetBrush("WhiteBrush")->GetRenderingResource();

		// Dark translucent ring around the disc (tucked half a pixel under its edge).
		DrawBand(AllottedGeometry, OutDrawElements, LayerId++, White, Center, Radius - 0.5f * Pixel, ShadowOuter, 0.f, 360.f, Faded(Style.ShadowColor), Pixel);

		// Disc.
		{
			// MakeBox draws with the tint it is given (the brush color is not applied by itself).
			const FSlateRoundedBoxBrush Disc(FLinearColor::White, Radius);
			const FVector2f Size(Radius * 2.f, Radius * 2.f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId++, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Center - Size * 0.5f)), &Disc, ESlateDrawEffect::None, Faded(Style.DiscColor));
		}

		// Marks: four dashes turning slowly, closing into one ring (hover, Escolhida, Em prévia).
		const float Span = FMath::Lerp(Style.DashSpan, 90.f, Closed);
		const bool bFullRing = Span >= 89.5f;
		const float Start = FMath::Fmod(float(Time) * Style.DashSpeed, 90.f) - 90.f;
		const FLinearColor Edge = Faded(Style.EdgeColor);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			// Pass 0: the thin dark edge under the marks; pass 1: the marks.
			const float Grow = Pass == 0 ? Pixel : 0.f;
			const FLinearColor Color = Pass == 0 ? Edge : Faded(MarkColor);
			if (bFullRing)
			{
				DrawBand(AllottedGeometry, OutDrawElements, LayerId, White, Center, MarkInner - Grow, MarkOuter + Grow, 0.f, 360.f, Color, Pixel);
			}
			else
			{
				for (int32 Dash = 0; Dash < 4; ++Dash)
				{
					const float Grow2 = Grow / FMath::Max(MarkOuter, 1.f) * 57.2958f; // edge also past the ends
					DrawBand(AllottedGeometry, OutDrawElements, LayerId, White, Center, MarkInner - Grow, MarkOuter + Grow, Start + Dash * 90.f - Span * 0.5f - Grow2, Span + Grow2 * 2.f, Color, Pixel);
				}
			}
			++LayerId;
		}
		return LayerId;
	}

private:
	float RingTarget() const { return State == EInteractivePointState::Undefined ? 0.f : 1.f; }

	static bool IsPressButton(const FPointerEvent& Event)
	{
		return Event.GetEffectingButton() == EKeys::LeftMouseButton || Event.IsTouchEvent();
	}

	// Inside the outer ring of the dot at its current size (dark ring + marks).
	bool IsOverDot(const FGeometry& Geometry, const FVector2D& ScreenPosition) const
	{
		const FVector2f Local = FVector2f(Geometry.AbsoluteToLocal(ScreenPosition));
		const FVector2f Center = FVector2f(Geometry.GetLocalSize()) * 0.5f;
		const float Hover = InteractivePointEase::Smooth(HoverAlpha);
		const float Radius = Style.Diameter * 0.5f * FMath::Lerp(1.f, Style.HoverScale, Hover);
		const float Outer = Radius * (1.f + Style.ShadowWidth + Style.DashGap + Style.MarkWidth);
		return FVector2f::DistSquared(Local, Center) <= FMath::Square(Outer);
	}

	void Press()
	{
		if (!bPressed)
		{
			bPressed = true;
			OnPressed.ExecuteIfBound();
		}
	}

	void Release()
	{
		if (bPressed)
		{
			bPressed = false;
			OnReleased.ExecuteIfBound();
		}
	}

	// A ring band (or an arc of it) with a one pixel antialiased fade on every edge.
	static void DrawBand(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 Layer, const FSlateResourceHandle& Resource, const FVector2f& Center,
		float InnerRadius, float OuterRadius, float FromDegrees, float SpanDegrees, const FLinearColor& Color, float Pixel)
	{
		if (Color.A <= 0.f || OuterRadius <= InnerRadius)
		{
			return;
		}
		const bool bClosed = SpanDegrees >= 360.f;
		const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
		const FColor Solid = Color.ToFColorSRGB();
		FColor Clear = Solid;
		Clear.A = 0;

		// Radii: outer fade, outer edge, inner edge, inner fade.
		const float Half = Pixel * 0.5f;
		const float Radii[4] = { OuterRadius + Half, OuterRadius - Half, FMath::Max(InnerRadius + Half, 0.f), FMath::Max(InnerRadius - Half, 0.f) };
		const bool bSolidRow[4] = { false, true, true, false };

		// Angles: an open arc gets a one pixel fade at each end.
		const float MidRadius = (InnerRadius + OuterRadius) * 0.5f;
		const float FadeDegrees = bClosed ? 0.f : FMath::RadiansToDegrees(Pixel / FMath::Max(MidRadius, 1.f));
		const int32 Segments = FMath::Clamp(FMath::CeilToInt(SpanDegrees / 4.f), 3, 96);
		TArray<TPair<float, bool>, TInlineAllocator<100>> Angles; // degrees, solid
		if (!bClosed)
		{
			Angles.Emplace(FromDegrees - FadeDegrees * 0.5f, false);
		}
		const float SolidFrom = FromDegrees + FadeDegrees * 0.5f;
		const float SolidSpan = FMath::Max(SpanDegrees - FadeDegrees, 0.f);
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			Angles.Emplace(SolidFrom + SolidSpan * Index / Segments, true);
		}
		if (!bClosed)
		{
			Angles.Emplace(FromDegrees + SpanDegrees + FadeDegrees * 0.5f, false);
		}

		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		Vertices.Reserve(Angles.Num() * 4);
		Indices.Reserve((Angles.Num() - 1) * 18);
		for (const TPair<float, bool>& Angle : Angles)
		{
			const float Radians = FMath::DegreesToRadians(Angle.Key);
			const FVector2f Direction(FMath::Cos(Radians), FMath::Sin(Radians));
			for (int32 Row = 0; Row < 4; ++Row)
			{
				const bool bSolid = Angle.Value && bSolidRow[Row];
				Vertices.Add(FSlateVertex::Make(Transform, Center + Direction * Radii[Row], FVector2f(0.5f, 0.5f), bSolid ? Solid : Clear));
			}
		}
		for (int32 Column = 0; Column + 1 < Angles.Num(); ++Column)
		{
			for (int32 Row = 0; Row < 3; ++Row)
			{
				const SlateIndex A = SlateIndex(Column * 4 + Row);
				const SlateIndex B = A + 1;
				const SlateIndex C = A + 4;
				const SlateIndex D = C + 1;
				Indices.Append({ A, C, B, B, C, D });
			}
		}
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, Layer, Resource, Vertices, Indices, nullptr, 0, 0);
	}

	EActiveTimerReturnType Animate(double CurrentTime, float DeltaTime)
	{
		using namespace InteractivePointEase;
		Time = CurrentTime;
		HoverAlpha = Step(HoverAlpha, bHighlighted ? 1.f : 0.f, DeltaTime, Style.HoverTime);
		RingAlpha = Step(RingAlpha, RingTarget(), DeltaTime, Style.StateTime);
		ChosenAlpha = Step(ChosenAlpha, State == EInteractivePointState::Chosen ? 1.f : 0.f, DeltaTime, Style.StateTime);
		PreviewAlpha = Step(PreviewAlpha, State == EInteractivePointState::Preview ? 1.f : 0.f, DeltaTime, Style.StateTime);
		PressAlpha = Step(PressAlpha, bPressed ? 1.f : 0.f, DeltaTime, Style.PressTime);
		Invalidate(EInvalidateWidgetReason::Paint);
		return EActiveTimerReturnType::Continue;
	}

	FInteractivePointBubbleStyle Style;
	EInteractivePointState State = EInteractivePointState::Undefined;
	bool bHighlighted = false;
	float HoverAlpha = 0.f;
	float RingAlpha = 0.f;
	float ChosenAlpha = 0.f;
	float PreviewAlpha = 0.f;
	float PressAlpha = 0.f;
	double Time = 0.0;
	bool bPressed = false;
	FSimpleDelegate OnClicked;
	FSimpleDelegate OnPressed;
	FSimpleDelegate OnReleased;
};

// =====================================================================================================================
// UInteractivePointBubble
// =====================================================================================================================

TSharedRef<SWidget> UInteractivePointBubble::RebuildWidget()
{
	Bubble = SNew(SInteractivePointBubble)
		.OnClicked(FSimpleDelegate::CreateUObject(this, &UInteractivePointBubble::HandleClicked))
		.OnPressed(FSimpleDelegate::CreateUObject(this, &UInteractivePointBubble::HandlePressed))
		.OnReleased(FSimpleDelegate::CreateUObject(this, &UInteractivePointBubble::HandleReleased));
	return Bubble.ToSharedRef();
}

bool UInteractivePointBubble::IsPressed() const
{
	return Bubble.IsValid() && Bubble->IsPressed();
}

void UInteractivePointBubble::HandleClicked()
{
	OnClicked.Broadcast();
}

void UInteractivePointBubble::HandlePressed()
{
	OnPressed.Broadcast();
}

void UInteractivePointBubble::HandleReleased()
{
	OnReleased.Broadcast();
}

void UInteractivePointBubble::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (Bubble)
	{
		FInteractivePointBubbleStyle BubbleStyle;
		BubbleStyle.Diameter = Diameter;
		BubbleStyle.HoverScale = HoverScale;
		BubbleStyle.DiscColor = DiscColor;
		BubbleStyle.ShadowColor = ShadowColor;
		BubbleStyle.MarkColor = MarkColor;
		BubbleStyle.RingColor = RingColor;
		BubbleStyle.EdgeColor = EdgeColor;
		BubbleStyle.ShadowWidth = ShadowWidth;
		BubbleStyle.MarkWidth = MarkWidth;
		BubbleStyle.DashGap = DashGap;
		BubbleStyle.DashSpan = DashSpan;
		BubbleStyle.DashSpeed = DashSpeed;
		BubbleStyle.HoverTime = HoverTime;
		BubbleStyle.StateTime = StateTime;
		BubbleStyle.PressedScale = PressedScale;
		BubbleStyle.PressTime = PressTime;
		Bubble->SetStyle(BubbleStyle);
		// In the designer the preview state shows at once.
		Bubble->SetState(State, IsDesignTime());
		Bubble->SetHighlighted(bHighlighted, IsDesignTime());
	}
}

void UInteractivePointBubble::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Bubble.Reset();
}

#if WITH_EDITOR
const FText UInteractivePointBubble::GetPaletteCategory()
{
	return LOCTEXT("Palette", "Techviz");
}
#endif

void UInteractivePointBubble::SetState(EInteractivePointState InState)
{
	State = InState;
	if (Bubble)
	{
		Bubble->SetState(State, false);
	}
}

void UInteractivePointBubble::SetHighlighted(bool bInHighlighted)
{
	bHighlighted = bInHighlighted;
	if (Bubble)
	{
		Bubble->SetHighlighted(bHighlighted, false);
	}
}

// =====================================================================================================================
// UInteractivePointWidget
// =====================================================================================================================

namespace InteractivePointWidgetStyle
{
	// Figma kit (sRGB).
	static FLinearColor CardFill()        { return FLinearColor(FColor(0x1B, 0x18, 0x15, 0xEB)); }
	static FLinearColor CardOutline()     { return FLinearColor(1.f, 1.f, 1.f, 0.06f); }
	static FLinearColor CaptionColor()    { return FLinearColor(FColor(0xB5, 0xAC, 0xA1)); }
	static FLinearColor DetailColor()     { return FLinearColor(FColor(0xF4, 0xF0, 0xEA)); }
	static FLinearColor ButtonFill()      { return FLinearColor(FColor(0x3B, 0x34, 0x2B)); }
	static FLinearColor ButtonHover()     { return FLinearColor(FColor(0x4C, 0x43, 0x37)); }
	static FLinearColor ButtonTextColor() { return FLinearColor(FColor(0xDB, 0xC8, 0xA4)); }
}

void UInteractivePointWidget::BuildDefaultTree(UWidgetTree* Tree, float InCardWidth, float InCardGap, const FText& InButtonText)
{
	using namespace InteractivePointWidgetStyle;

	UHorizontalBox* Root = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Tree->RootWidget = Root;

	// Empty room the size of the card, left of the dot: the dot is the middle of the widget.
	USpacer* Balance = Tree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("Balance"));
	Balance->SetSize(FVector2D(InCardWidth + InCardGap, 1.f));
	Balance->SetVisibility(ESlateVisibility::HitTestInvisible);
	Root->AddChildToHorizontalBox(Balance)->SetVerticalAlignment(VAlign_Center);

	UInteractivePointBubble* Dot = Tree->ConstructWidget<UInteractivePointBubble>(UInteractivePointBubble::StaticClass(), TEXT("Bubble"));
	Root->AddChildToHorizontalBox(Dot)->SetVerticalAlignment(VAlign_Center);

	// Card: transparent gap + the dark card.
	UBorder* CardBorder = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
	CardBorder->SetBrush(FSlateNoResource());
	CardBorder->SetPadding(FMargin(InCardGap, 0.f, 0.f, 0.f));
	CardBorder->SetVisibility(ESlateVisibility::Hidden);
	Root->AddChildToHorizontalBox(CardBorder)->SetVerticalAlignment(VAlign_Center);

	USizeBox* CardSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardSize"));
	CardSize->SetWidthOverride(InCardWidth);
	CardBorder->SetContent(CardSize);

	UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrush(FSlateRoundedBoxBrush(CardFill(), 10.f, CardOutline(), 1.f));
	Panel->SetPadding(FMargin(14.f, 8.f, 8.f, 8.f));
	CardSize->SetContent(Panel);

	UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	Panel->SetContent(Row);

	UVerticalBox* Texts = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Texts"));
	if (UHorizontalBoxSlot* TextsSlot = Row->AddChildToHorizontalBox(Texts))
	{
		TextsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TextsSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* CaptionText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Caption"));
	CaptionText->SetColorAndOpacity(FSlateColor(CaptionColor()));
	CaptionText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	CaptionText->SetText(LOCTEXT("CaptionSample", "Bancada da ilha"));
	Texts->AddChildToVerticalBox(CaptionText);

	UTextBlock* DetailText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Detail"));
	DetailText->SetColorAndOpacity(FSlateColor(DetailColor()));
	DetailText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	DetailText->SetText(LOCTEXT("DetailSample", "Terrazzo areia · padrão"));
	Texts->AddChildToVerticalBox(DetailText)->SetPadding(FMargin(0.f, 1.f, 0.f, 0.f));

	UButton* ChangeButton = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button"));
	FButtonStyle ButtonStyle;
	ButtonStyle.SetNormal(FSlateRoundedBoxBrush(ButtonFill(), 6.f));
	ButtonStyle.SetHovered(FSlateRoundedBoxBrush(ButtonHover(), 6.f));
	ButtonStyle.SetPressed(FSlateRoundedBoxBrush(ButtonFill() * 0.85f, 6.f));
	ButtonStyle.SetNormalPadding(FMargin(16.f, 9.f));
	ButtonStyle.SetPressedPadding(FMargin(16.f, 10.f, 16.f, 8.f));
	ChangeButton->SetStyle(ButtonStyle);
	if (UHorizontalBoxSlot* ButtonSlot = Row->AddChildToHorizontalBox(ChangeButton))
	{
		ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		ButtonSlot->SetVerticalAlignment(VAlign_Center);
		ButtonSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
	}

	UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ButtonLabel"));
	Label->SetColorAndOpacity(FSlateColor(ButtonTextColor()));
	Label->SetText(InButtonText);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(ChangeButton->AddChild(Label)))
	{
		LabelSlot->SetPadding(FMargin(0.f));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	ApplyDefaultFonts(Tree);
}

void UInteractivePointWidget::ApplyDefaultFonts(UWidgetTree* Tree, const UObject* FontObject, FName RegularTypeface, FName BoldTypeface)
{
	if (!Tree)
	{
		return;
	}
	if (!FontObject)
	{
		FontObject = LoadObject<UObject>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	}
	auto Apply = [Tree, FontObject](const TCHAR* Name, FName Typeface, float Size)
	{
		if (UTextBlock* Text = Cast<UTextBlock>(Tree->FindWidget(Name)))
		{
			// A font asset is saved with the widget; the core style font exists only at runtime.
			FSlateFontInfo Font = FontObject ? FSlateFontInfo(FontObject, Size, Typeface) : FCoreStyle::GetDefaultFontStyle(Typeface, Size);
			Text->SetFont(Font);
		}
	};
	Apply(TEXT("Caption"), RegularTypeface, 10.f);
	Apply(TEXT("Detail"), BoldTypeface, 12.f);
	Apply(TEXT("ButtonLabel"), RegularTypeface, 11.f);
}

void UInteractivePointWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Plain C++ class: build the tree here (a Widget Blueprint child brings its own).
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultTree(WidgetTree, CardWidth, CardGap, ButtonText);
		Bubble = Cast<UInteractivePointBubble>(WidgetTree->FindWidget(TEXT("Bubble")));
		Card = Cast<UBorder>(WidgetTree->FindWidget(TEXT("Card")));
		Caption = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Caption")));
		Detail = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Detail")));
		Button = Cast<UButton>(WidgetTree->FindWidget(TEXT("Button")));
		ButtonLabel = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ButtonLabel")));
	}
	if (Button)
	{
		Button->OnClicked.AddUniqueDynamic(this, &UInteractivePointWidget::HandleButtonClicked);
	}
	if (Card)
	{
		Card->SetVisibility(ESlateVisibility::Hidden); // keeps its room: the dot stays on the point
		Card->SetRenderOpacity(0.f);
	}
	SetRenderOpacity(0.f);
	SetVisibility(ESlateVisibility::Collapsed);
	SetInfo(Info);
}

void UInteractivePointWidget::SetPoint(AInteractivePointActor* InPoint)
{
	Point = InPoint;
}

void UInteractivePointWidget::SetInfo(const FInteractivePointInfo& InInfo)
{
	Info = InInfo;
	if (Caption)
	{
		Caption->SetText(Info.Caption);
		Caption->SetVisibility(Info.Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Detail)
	{
		Detail->SetText(Info.Detail);
	}
	if (Bubble)
	{
		Bubble->SetState(Info.State);
	}
	OnInfoChanged(Info);
}

void UInteractivePointWidget::SetPresent(bool bInPresent)
{
	if (bPresent == bInPresent)
	{
		return;
	}
	bPresent = bInPresent;
	if (bPresent)
	{
		SetVisibility(ESlateVisibility::SelfHitTestInvisible); // ticks again (the fade in)
	}
	else
	{
		SetPointHovered(false);
	}
	OnPresenceChanged(bPresent);
}

bool UInteractivePointWidget::IsWithinCameraDistance() const
{
	const AInteractivePointActor* PointActor = Point.Get();
	const APlayerController* PC = GetOwningPlayer();
	if (MaxCameraDistance <= 0.f || !PointActor || !PC || !PC->PlayerCameraManager)
	{
		return true;
	}
	return FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), PointActor->GetActorLocation()) <= FMath::Square(MaxCameraDistance);
}

void UInteractivePointWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace InteractivePointEase;
	Super::NativeTick(MyGeometry, InDeltaTime);

	const bool bShow = bPresent && IsWithinCameraDistance();
	FadeAlpha = Step(FadeAlpha, bShow ? 1.f : 0.f, InDeltaTime, FadeTime);
	SetRenderOpacity(Smooth(FadeAlpha));
	if (!bShow && bPointHovered)
	{
		SetPointHovered(false);
	}
	if (FadeAlpha <= 0.f)
	{
		// Gone: collapsed when not relevant; else invisible but still ticking (the camera may come closer).
		SetVisibility(bPresent ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	else if (GetVisibility() != ESlateVisibility::SelfHitTestInvisible)
	{
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	// The card closes a moment after the mouse leaves.
	if (CloseCountdown >= 0.f)
	{
		CloseCountdown -= InDeltaTime;
		if (CloseCountdown < 0.f && !bMouseOver)
		{
			SetPointHovered(false);
		}
	}
	UpdateCard(InDeltaTime);
}

void UInteractivePointWidget::UpdateCard(float DeltaTime)
{
	using namespace InteractivePointEase;
	if (!Card)
	{
		return;
	}
	const float Target = bPointHovered ? 1.f : 0.f;
	if (CardAlpha == 0.f && Target == 0.f && Card->GetVisibility() == ESlateVisibility::Hidden)
	{
		return; // closed and settled
	}
	CardAlpha = Step(CardAlpha, Target, DeltaTime, CardFadeTime);
	const float Eased = Smooth(CardAlpha);
	Card->SetRenderOpacity(Eased);
	Card->SetRenderTranslation(FVector2D(-(1.f - Eased) * CardSlide, 0.f));
	if (bPointHovered)
	{
		Card->SetVisibility(ESlateVisibility::Visible);
	}
	else
	{
		Card->SetVisibility(CardAlpha > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void UInteractivePointWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bMouseOver = true;
	CloseCountdown = -1.f;
	if (bPresent && FadeAlpha > 0.5f)
	{
		SetPointHovered(true);
	}
}

void UInteractivePointWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bMouseOver = false;
	if (bPointHovered)
	{
		CloseCountdown = CloseDelay;
		if (CloseDelay <= 0.f)
		{
			SetPointHovered(false);
		}
	}
}

void UInteractivePointWidget::SetPointHovered(bool bHovered)
{
	CloseCountdown = -1.f;
	if (bPointHovered == bHovered)
	{
		return;
	}
	bPointHovered = bHovered;
	if (Bubble)
	{
		Bubble->SetHighlighted(bHovered);
	}
	if (Card && bHovered)
	{
		Card->SetVisibility(ESlateVisibility::Visible);
	}
	if (AInteractivePointActor* PointActor = Point.Get())
	{
		PointActor->HandleWidgetHovered(bHovered); // fresh texts, OnPointHovered
	}
	OnHoverChanged(bHovered);
}

void UInteractivePointWidget::TriggerInteract()
{
	AInteractivePointActor* PointActor = Point.Get();
	if (!PointActor)
	{
		return;
	}
	SetPointHovered(false); // the card goes; the quick preview takes over
	PointActor->Interact(GetOwningPlayerPawn());
}

void UInteractivePointWidget::HandleButtonClicked()
{
	TriggerInteract();
}

#undef LOCTEXT_NAMESPACE
