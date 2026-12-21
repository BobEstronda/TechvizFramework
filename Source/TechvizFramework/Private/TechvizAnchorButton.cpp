#include "TechvizAnchorButton.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "DynamicCameraAnchorComponent.h"
#include "Styling/SlateTypes.h"
#include "TechvizPlayerController.h"

void UTechvizAnchorButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Plain C++ class: build the tree here (a Blueprint subclass brings its own).
	if (!Button && WidgetTree && !WidgetTree->RootWidget)
	{
		Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button"));
		Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Label"));

		const FLinearColor Fill(0.04f, 0.05f, 0.06f, 0.82f);
		const FLinearColor Hover(0.42f, 0.48f, 0.23f, 0.95f); // olive of the Figma kit
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, 16.f, FLinearColor(1.f, 1.f, 1.f, 0.85f), 1.5f));
		Style.SetHovered(FSlateRoundedBoxBrush(Hover, 16.f, FLinearColor::White, 1.5f));
		Style.SetPressed(FSlateRoundedBoxBrush(Hover * 0.8f, 16.f, FLinearColor::White, 1.5f));
		Style.SetNormalPadding(FMargin(14.f, 6.f));
		Style.SetPressedPadding(FMargin(14.f, 7.f, 14.f, 5.f));
		Button->SetStyle(Style);

		FSlateFontInfo Font = Label->GetFont();
		Font.Size = 13;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));

		if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Button->AddChild(Label)))
		{
			LabelSlot->SetPadding(FMargin(0.f));
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}
		WidgetTree->RootWidget = Button;
	}
	if (Button)
	{
		Button->SetClickMethod(EButtonClickMethod::MouseDown);
		Button->OnClicked.AddUniqueDynamic(this, &UTechvizAnchorButton::HandleClicked);
	}
}

void UTechvizAnchorButton::Setup(ATechvizPlayerController* InController, UDynamicCameraAnchorComponent* InAnchor, const FText& InLabel)
{
	Controller = InController;
	Anchor = InAnchor;
	if (Label)
	{
		Label->SetText(InLabel);
	}
	SetToolTipText(InLabel);
}

void UTechvizAnchorButton::HandleClicked()
{
	if (ATechvizPlayerController* PC = Controller.Get())
	{
		PC->SwitchToRoomAnchor(Anchor.Get());
	}
}
