#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TechvizPlayerController.generated.h"

class UInputSystemComponent;
class UInputConfig;
class ADynamicCameraAnchorActor;
class UDynamicCameraAnchorComponent;
class UTechvizAnchorButton;
class UWidgetComponent;
class FNavigationConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTechvizViewModeChanged, bool, bEnabled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTechvizAnchorChanged, UDynamicCameraAnchorComponent*, Anchor);

/**
 * Player controller of the Techviz walkthrough.
 *
 * Input goes through the InputSystem plugin: InputConfigs are added to the InputSystem component once the pawn exists
 * (default: InputConfig_Interaction = F interact, Tab cursor; InputConfig_MovementDynamicCamera = drag to look, move, zoom).
 *
 * Drag to look (bDragToLook, default): cursor always visible, the camera turns while a mouse button is dragged.
 * Without it, cursor mode (Tab): shows the mouse, UI buttons become clickable and the look input stops; Tab again goes back.
 *
 * Map view (ToggleMapView, the map button of the UI):
 *   first person -> the anchor tagged TopDownAnchorTag (a top-down camera of the level); the room anchors show a
 *   button each (RoomButtonClass) that moves the camera to them. Toggling again goes back to the pawn's
 *   first-person anchor. While in the map view the pawn does not move and F does nothing.
 */
UCLASS()
class TECHVIZFRAMEWORK_API ATechvizPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATechvizPlayerController();

	// --- Cursor ---

	UFUNCTION(BlueprintCallable, Category = "Techviz|Cursor")
	void SetCursorMode(bool bShowCursor);

	UFUNCTION(BlueprintCallable, Category = "Techviz|Cursor")
	void ToggleCursorMode() { SetCursorMode(!bCursorMode); }

	UFUNCTION(BlueprintPure, Category = "Techviz|Cursor")
	bool IsCursorMode() const { return bCursorMode; }

	UFUNCTION(BlueprintPure, Category = "Techviz|Interaction")
	bool CanKeyInteract() const { return bKeyInteract; }

	// --- Map view ---

	UFUNCTION(BlueprintCallable, Category = "Techviz|Map")
	void ToggleMapView();

	UFUNCTION(BlueprintCallable, Category = "Techviz|Map")
	bool EnterMapView();

	UFUNCTION(BlueprintCallable, Category = "Techviz|Map")
	void ExitMapView();

	UFUNCTION(BlueprintPure, Category = "Techviz|Map")
	bool IsInMapView() const { return bMapView; }

	// Moves the camera to a room anchor (enters the map view first when needed).
	UFUNCTION(BlueprintCallable, Category = "Techviz|Map")
	bool SwitchToRoomAnchor(UDynamicCameraAnchorComponent* Anchor);

	// Anchor actors of the level besides the top-down one, sorted by label.
	UFUNCTION(BlueprintPure, Category = "Techviz|Map")
	TArray<ADynamicCameraAnchorActor*> GetRoomAnchors() const;

	UFUNCTION(BlueprintPure, Category = "Techviz|Map")
	ADynamicCameraAnchorActor* FindTopDownAnchor() const;

	// Text of a room button: the anchor name without the generator prefix ("CAM_Suite" -> "Suite").
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Techviz|Map")
	FText GetRoomLabel(const ADynamicCameraAnchorActor* Anchor) const;

	// Goes back to the first-person anchor of the pawn.
	UFUNCTION(BlueprintCallable, Category = "Techviz|Camera")
	bool ActivatePawnCamera();

	UPROPERTY(BlueprintAssignable, Category = "Techviz|Cursor")
	FTechvizViewModeChanged OnCursorModeChanged;

	UPROPERTY(BlueprintAssignable, Category = "Techviz|Map")
	FTechvizViewModeChanged OnMapViewChanged;

	// A room anchor became the active camera (null when the map view closes).
	UPROPERTY(BlueprintAssignable, Category = "Techviz|Map")
	FTechvizAnchorChanged OnRoomAnchorChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Techviz|Input")
	TObjectPtr<UInputSystemComponent> InputSystem;

	// Added to InputSystem when the pawn exists.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Techviz|Input")
	TArray<TSoftObjectPtr<UInputConfig>> InputConfigs;

	// Actor tag of the top-down anchor of the level.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Techviz|Map")
	FName TopDownAnchorTag = TEXT("TopDown");

	// Button shown over each room anchor in the map view.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Techviz|Map")
	TSubclassOf<UTechvizAnchorButton> RoomButtonClass;

	// Drag to look (web walkthrough): the cursor is always visible and the UI is always clickable; the camera turns only
	// while a mouse button is held over the scene (UInputResponse_DragLook on IA_Look decides that). Cursor mode then only tracks who asked for the cursor (map view, quick
	// preview); Tab changes nothing visible. Off: the old first-person mode (hidden cursor, look on every mouse move,
	// Tab shows the cursor and stops the look).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Techviz|Cursor")
	bool bDragToLook = true;

	// F interacts with the best interactable in sight (UInputResponse_Interact). Off: the interactive points are used by
	// clicking their widget (AInteractivePointActor::bClickToInteract) and F does nothing.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Techviz|Interaction")
	bool bKeyInteract = false;

	// Tab toggles the cursor: Slate's Tab focus navigation would swallow it once a button has focus.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Techviz|Cursor")
	bool bDisableTabNavigation = true;

private:
	void ApplyInputConfigs();
	void ApplyDragToLookInputMode();
	void SetRoomButtonsVisible(bool bVisible);
	UWidgetComponent* EnsureRoomButton(ADynamicCameraAnchorActor* Anchor);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputConfig>> AppliedInputConfigs;

	UPROPERTY(Transient)
	TMap<TObjectPtr<ADynamicCameraAnchorActor>, TObjectPtr<UWidgetComponent>> RoomButtons;

	TSharedPtr<FNavigationConfig> PreviousNavigationConfig;
	bool bInputConfigsApplied = false;
	bool bCursorMode = false;
	bool bCursorModeBeforeMap = false;
	bool bMapView = false;
	bool bIgnoringLook = false;
};
