#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "MaterialSlotPointGenerator.h"
#include "InteractivePointWidget.generated.h"

class AInteractivePointActor;
class SInteractivePointBubble;
class UBorder;
class UButton;
class UTextBlock;
class UWidgetTree;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInteractivePointBubbleEvent);

/**
 * The dot of an interactive point (Figma "Bolinhas: estados e reação ao cursor"), painted in Slate with antialiased
 * edges (no textures, sharp at any size):
 *   disc + a dark translucent ring around it (the "shadow"), then
 *   A definir - four white dashes that turn slowly, a little apart from the disc;
 *   Escolhida - a full ring in RingColor;
 *   Em prévia - a full white ring;
 * hovered: the dot grows (HoverScale) and the dashes close into a white ring.
 * Sizes are fractions of the disc radius, so the whole dot scales with Diameter. Usable in the UMG designer (Techviz).
 * Works like a button: the left mouse button (or a touch) on the round area presses it (the dot shrinks a little,
 * PressedScale) and releasing it over the dot clicks it (OnPressed / OnReleased / OnClicked).
 */
UCLASS(meta = (DisplayName = "Interactive Point Dot"))
class TECHVIZFRAMEWORK_API UInteractivePointBubble : public UWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Interactive Point|Dot")
	void SetState(EInteractivePointState InState);

	UFUNCTION(BlueprintPure, Category = "Interactive Point|Dot")
	EInteractivePointState GetState() const { return State; }

	UFUNCTION(BlueprintCallable, Category = "Interactive Point|Dot")
	void SetHighlighted(bool bInHighlighted);

	UFUNCTION(BlueprintPure, Category = "Interactive Point|Dot")
	bool IsHighlighted() const { return bHighlighted; }

	// True while the dot is held down.
	UFUNCTION(BlueprintPure, Category = "Interactive Point|Dot")
	bool IsPressed() const;

	// Pressed and released over the dot.
	UPROPERTY(BlueprintAssignable, Category = "Interactive Point|Dot|Event")
	FOnInteractivePointBubbleEvent OnClicked;

	// The left mouse button / a touch went down on the dot.
	UPROPERTY(BlueprintAssignable, Category = "Interactive Point|Dot|Event")
	FOnInteractivePointBubbleEvent OnPressed;

	// The press ended (over the dot or not; OnClicked follows only over it).
	UPROPERTY(BlueprintAssignable, Category = "Interactive Point|Dot|Event")
	FOnInteractivePointBubbleEvent OnReleased;

	// Applies the style properties changed at runtime (Blueprint "Set" nodes).
	UFUNCTION(BlueprintCallable, Category = "Interactive Point|Dot")
	void RefreshStyle() { SynchronizeProperties(); }

	// Disc diameter at rest (slate units). The widget keeps the hovered size, so the layout never moves.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "4"))
	float Diameter = 30.f;

	// Disc diameter hovered = Diameter * HoverScale.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "1"))
	float HoverScale = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot")
	FLinearColor DiscColor = FLinearColor(FColor(0xDD, 0xD5, 0xCA)); // sRGB #DDD5CA

	// Dark translucent ring right around the disc.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot")
	FLinearColor ShadowColor = FLinearColor(FColor(0x2B, 0x24, 0x1C, 0x8C));

	// Dashes (A definir), the hovered ring and the preview ring.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot")
	FLinearColor MarkColor = FLinearColor::White;

	// Ring of a chosen surface (secondary color of the Figma kit).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot")
	FLinearColor RingColor = FLinearColor(FColor(0xD3, 0xC0, 0x93)); // sRGB #D3C093

	// Thin line outside the outer ring and soft drop shadow, so the dot reads on light surfaces.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot")
	FLinearColor EdgeColor = FLinearColor(FColor(0x1E, 0x19, 0x14, 0x80));

	// Width of the dark ring, fraction of the disc radius.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0", ClampMax = "1"))
	float ShadowWidth = 0.2f;

	// Width of the dashes / outer ring, fraction of the disc radius.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0.02", ClampMax = "1"))
	float MarkWidth = 0.2f;

	// Space between the dark ring and the A definir dashes, fraction of the disc radius (hovered it closes).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0", ClampMax = "1"))
	float DashGap = 0.16f;

	// Degrees each of the four dashes covers (90 = a full ring).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "5", ClampMax = "90"))
	float DashSpan = 40.f;

	// Degrees per second the dashes turn.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot")
	float DashSpeed = 12.f;

	// Seconds of the hover grow / shrink (eased).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0"))
	float HoverTime = 0.28f;

	// Seconds of the change between states (dashes <-> ring, colors).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0"))
	float StateTime = 0.35f;

	// Disc size while pressed, relative to its current size.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float PressedScale = 0.9f;

	// Seconds of the press shrink / release (eased).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Dot", meta = (ClampMin = "0"))
	float PressTime = 0.08f;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void HandleClicked();
	void HandlePressed();
	void HandleReleased();

	TSharedPtr<SInteractivePointBubble> Bubble;

	UPROPERTY(EditAnywhere, Category = "Interactive Point|Dot", meta = (AllowPrivateAccess = "true", DisplayName = "Preview State"))
	EInteractivePointState State = EInteractivePointState::Undefined;

	UPROPERTY(EditAnywhere, Category = "Interactive Point|Dot", meta = (AllowPrivateAccess = "true", DisplayName = "Preview Hovered"))
	bool bHighlighted = false;
};

/**
 * Widget of an AInteractivePointActor (its "Widget" component, screen space):
 *
 *   [ dot ]  [ Caption          | Trocar > ]
 *            [ Detail (bold)    |          ]
 *
 * The dot shows while the point is relevant (the player is near and looks at it) and the camera is within
 * MaxCameraDistance. The mouse over the dot grows it and opens the card; "Trocar" interacts (TriggerInteract). The card
 * keeps its room when hidden and an empty space of the same width sits left of the dot, so the dot stays on the point
 * (pivot 0.5, 0.5).
 *
 * Plain C++ class: builds its own tree. A Widget Blueprint child (e.g. WBP_InteractivePoint, made by
 * Rocco.Setup.PointWidget with this tree already in the designer) may restyle everything: widgets named Bubble, Card,
 * Caption, Detail, Button and ButtonLabel are bound; the Blueprint events below react to the point.
 */
UCLASS(Blueprintable)
class TECHVIZFRAMEWORK_API UInteractivePointWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetPoint(AInteractivePointActor* InPoint);

	UFUNCTION(BlueprintPure, Category = "Interactive Point")
	AInteractivePointActor* GetPoint() const { return Point.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Interactive Point")
	void SetInfo(const FInteractivePointInfo& InInfo);

	UFUNCTION(BlueprintPure, Category = "Interactive Point")
	const FInteractivePointInfo& GetInfo() const { return Info; }

	// Shown while the point is relevant (fades in and out).
	UFUNCTION(BlueprintCallable, Category = "Interactive Point")
	void SetPresent(bool bInPresent);

	UFUNCTION(BlueprintPure, Category = "Interactive Point")
	bool IsPresent() const { return bPresent; }

	UFUNCTION(BlueprintPure, Category = "Interactive Point")
	bool IsPointHovered() const { return bPointHovered; }

	// What "Trocar" does: interacts with the point as the owning player. Call it from a custom button.
	UFUNCTION(BlueprintCallable, Category = "Interactive Point")
	void TriggerInteract();

	// Builds the default tree (dot + card) into Tree. Used at runtime by the C++ class and by the editor setup to fill the
	// designer of a Widget Blueprint child.
	static void BuildDefaultTree(UWidgetTree* Tree, float InCardWidth, float InCardGap, const FText& InButtonText);

	// Sets the fonts of Caption, Detail and ButtonLabel in Tree from a font asset (a UFont), so they are saved with a
	// Widget Blueprint. FontObject null: the engine Roboto (typefaces Regular and Bold).
	static void ApplyDefaultFonts(UWidgetTree* Tree, const UObject* FontObject = nullptr, FName RegularTypeface = TEXT("Regular"), FName BoldTypeface = TEXT("Bold"));

	// Width of the card; the same empty width sits left of the dot.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	float CardWidth = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	float CardGap = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	FText ButtonText = NSLOCTEXT("InteractivePoint", "Change", "Trocar  ›");

	// Beyond this distance from the camera the dot fades out, even if the point is relevant (0 = no limit).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point", meta = (ClampMin = "0", Units = "cm"))
	float MaxCameraDistance = 700.f;

	// Seconds of the fade in / out of the whole widget (eased).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point", meta = (ClampMin = "0"))
	float FadeTime = 0.3f;

	// Seconds of the card fade (eased).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point", meta = (ClampMin = "0"))
	float CardFadeTime = 0.2f;

	// The card slides in from this many slate units to the left.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point")
	float CardSlide = 8.f;

	// The card waits this long after the mouse leaves before closing (no flicker on the way to the button).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point", meta = (ClampMin = "0"))
	float CloseDelay = 0.15f;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

	// The texts / state of the point changed (after the bound Caption / Detail / Bubble got them).
	UFUNCTION(BlueprintImplementableEvent, Category = "Interactive Point")
	void OnInfoChanged(const FInteractivePointInfo& NewInfo);

	// The mouse entered / left the widget (the card opens / closes).
	UFUNCTION(BlueprintImplementableEvent, Category = "Interactive Point")
	void OnHoverChanged(bool bHovered);

	// The point became relevant / stopped being relevant.
	UFUNCTION(BlueprintImplementableEvent, Category = "Interactive Point")
	void OnPresenceChanged(bool bIsPresent);

	UPROPERTY(BlueprintReadOnly, Category = "Interactive Point", meta = (BindWidgetOptional))
	TObjectPtr<UInteractivePointBubble> Bubble;

	// Card + the gap left of it (transparent, keeps the hover while the mouse goes from the dot to the button).
	UPROPERTY(BlueprintReadOnly, Category = "Interactive Point", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Card;

	UPROPERTY(BlueprintReadOnly, Category = "Interactive Point", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Caption;

	UPROPERTY(BlueprintReadOnly, Category = "Interactive Point", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Interactive Point", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Button;

	UPROPERTY(BlueprintReadOnly, Category = "Interactive Point", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ButtonLabel;

private:
	void SetPointHovered(bool bHovered);
	bool IsWithinCameraDistance() const;
	void UpdateCard(float DeltaTime);

	UFUNCTION()
	void HandleButtonClicked();

	TWeakObjectPtr<AInteractivePointActor> Point;
	FInteractivePointInfo Info;
	float FadeAlpha = 0.f;    // linear 0..1, eased when applied
	float CardAlpha = 0.f;    // linear 0..1, eased when applied
	float CloseCountdown = -1.f;
	bool bPresent = false;
	bool bPointHovered = false;
	bool bMouseOver = false;
};
