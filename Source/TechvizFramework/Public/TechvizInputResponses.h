#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "InputResponse.h"
#include "TechvizInputResponses.generated.h"

/**
 * F: interacts with the best interactable of the pawn (UPlayerInteractionComponent::TryInteract). Off in the map view,
 * and unless ATechvizPlayerController::bKeyInteract (default off: the points are clicked).
 */
UCLASS()
class TECHVIZFRAMEWORK_API UInputResponse_Interact : public UInputResponse
{
	GENERATED_BODY()

public:
	virtual void OnStarted_Implementation(const FInputActionValue& Value) override;
};

/**
 * Look (IA_Look, Mouse2D) for the web walkthrough: turns the view only while one of DragKeys is held over the scene
 * (drag to look), scaled by LookScale. A press that starts on a UI button never reaches the player input, so dragging
 * over the UI does not turn the camera. Turns the control rotation (as UInputResponseLook); see
 * UInputResponse_DragLookDynamicCamera for the dynamic camera. Mapped on IA_Look by Rocco.Setup.DragLook.
 * LookScale and DragKeys are tuned in DefaultGame.ini (the dynamic camera variant inherits them):
 *   [/Script/TechvizFramework.InputResponse_DragLook]
 *   LookScale=0.5
 */
UCLASS(Config = Game)
class TECHVIZFRAMEWORK_API UInputResponse_DragLook : public UInputResponse
{
	GENERATED_BODY()

public:
	UInputResponse_DragLook();

	virtual void OnTriggered_Implementation(const FInputActionValue& Value) override;

	// Mouse sensitivity: multiplies the look delta before the camera behavior's own LookSensitivity.
	UPROPERTY(Config, EditDefaultsOnly, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0"))
	float LookScale = 0.5f;

	// Any of them held turns the camera.
	UPROPERTY(Config, EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (EditCondition = "!bAlwaysLook"))
	TArray<FKey> DragKeys;

	// The camera turns with every mouse move, no button needed (first-person style, as UInputResponseLook).
	UPROPERTY(Config, EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	bool bAlwaysLook = false;

	UFUNCTION(BlueprintPure, Category = "Look")
	bool IsDragging() const;

protected:
	// Delta already scaled by LookScale.
	virtual void ApplyLook(const FVector2D& Delta);
};

/** Drag to look for the dynamic camera (UDynamicCameraSubsystem::AddLookInput), as the Blueprint InputResponse_Look. */
UCLASS(Config = Game)
class TECHVIZFRAMEWORK_API UInputResponse_DragLookDynamicCamera : public UInputResponse_DragLook
{
	GENERATED_BODY()

protected:
	virtual void ApplyLook(const FVector2D& Delta) override;
};

/**
 * Zoom (IA_Zoom, Axis1D on the mouse wheel) for the dynamic camera: UDynamicCameraSubsystem::AddZoomInput, scaled by
 * ZoomScale. What a zoom unit does is up to the active behavior (FOV on the room cameras, distance on the map view).
 * Mapped on IA_Zoom of InputConfig_MovementDynamicCamera by Rocco.Setup.Zoom. Tuned in DefaultGame.ini:
 *   [/Script/TechvizFramework.InputResponse_ZoomDynamicCamera]
 *   ZoomScale=1.0
 */
UCLASS(Config = Game)
class TECHVIZFRAMEWORK_API UInputResponse_ZoomDynamicCamera : public UInputResponse
{
	GENERATED_BODY()

public:
	virtual void OnTriggered_Implementation(const FInputActionValue& Value) override;

	// Multiplies each wheel step before the camera behavior's own ZoomSpeed.
	UPROPERTY(Config, EditDefaultsOnly, BlueprintReadWrite, Category = "Zoom", meta = (ClampMin = "0"))
	float ZoomScale = 1.f;

	// Wheel down zooms in instead of out.
	UPROPERTY(Config, EditDefaultsOnly, BlueprintReadWrite, Category = "Zoom")
	bool bInvert = false;
};

/** Tab: shows/hides the mouse cursor so the UI can be clicked (ATechvizPlayerController::ToggleCursorMode). */
UCLASS()
class TECHVIZFRAMEWORK_API UInputResponse_ToggleCursor : public UInputResponse
{
	GENERATED_BODY()

public:
	virtual void OnStarted_Implementation(const FInputActionValue& Value) override;
};
