#include "TechvizInputResponses.h"

#include "DynamicCameraBehavior.h"
#include "DynamicCameraSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InteractableComponent.h"
#include "PlayerInteractionComponent.h"
#include "TechvizPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogTechvizInput, Log, All);

void UInputResponse_Interact::OnStarted_Implementation(const FInputActionValue& Value)
{
	const ATechvizPlayerController* Controller = Cast<ATechvizPlayerController>(m_PlayerController);
	if (Controller && !Controller->CanKeyInteract())
	{
		UE_LOG(LogTechvizInput, Verbose, TEXT("Interact ignored: key interaction off (click the point widgets)."));
		return;
	}
	if (Controller && Controller->IsInMapView())
	{
		UE_LOG(LogTechvizInput, Verbose, TEXT("Interact ignored: map view."));
		return;
	}
	APawn* Pawn = m_PlayerController ? m_PlayerController->GetPawn() : nullptr;
	UPlayerInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UPlayerInteractionComponent>() : nullptr;
	if (!Interaction)
	{
		UE_LOG(LogTechvizInput, Warning, TEXT("Interact: pawn %s has no PlayerInteraction component."), *GetNameSafe(Pawn));
		return;
	}
	const UInteractableComponent* Target = Interaction->GetCurrentBestInteractable();
	UE_LOG(LogTechvizInput, Log, TEXT("Interact: %s."), Target ? *GetNameSafe(Target->GetOwner()) : TEXT("nothing in sight"));
	Interaction->TryInteract();
}

UInputResponse_DragLook::UInputResponse_DragLook()
{
	DragKeys = { EKeys::LeftMouseButton, EKeys::RightMouseButton };
}

bool UInputResponse_DragLook::IsDragging() const
{
	if (!m_PlayerController)
	{
		return false;
	}
	if (bAlwaysLook)
	{
		return true;
	}
	for (const FKey& Key : DragKeys)
	{
		if (m_PlayerController->IsInputKeyDown(Key))
		{
			return true;
		}
	}
	return false;
}

void UInputResponse_DragLook::OnTriggered_Implementation(const FInputActionValue& Value)
{
	if (!IsDragging() || m_PlayerController->IsLookInputIgnored())
	{
		return;
	}
	ApplyLook(Value.Get<FVector2D>() * LookScale);
}

void UInputResponse_DragLook::ApplyLook(const FVector2D& Delta)
{
	m_PlayerController->AddYawInput(Delta.X);
	m_PlayerController->AddPitchInput(Delta.Y);
}

void UInputResponse_DragLookDynamicCamera::ApplyLook(const FVector2D& Delta)
{
	// Cameras that follow the controller rotation (first person) turn with the controller; the others (room cameras,
	// top down) take the delta themselves.
	const UDynamicCameraSubsystem* Cameras = UDynamicCameraSubsystem::Get(m_PlayerController);
	UDynamicCameraBehavior* Behavior = Cameras ? Cameras->GetActiveBehavior() : nullptr;
	if (Behavior && !Behavior->UsesControlRotation())
	{
		Behavior->AddLookInput(Delta);
	}
	else
	{
		// First person: zoomed in, the controller turns less for the same drag.
		Super::ApplyLook(Behavior ? Delta * Behavior->GetLookScale() : Delta);
	}
}

void UInputResponse_ZoomDynamicCamera::OnTriggered_Implementation(const FInputActionValue& Value)
{
	const float Delta = Value.Get<float>() * ZoomScale * (bInvert ? -1.f : 1.f);
	if (FMath::IsNearlyZero(Delta))
	{
		return;
	}
	if (UDynamicCameraSubsystem* Cameras = UDynamicCameraSubsystem::Get(m_PlayerController))
	{
		Cameras->AddZoomInput(Delta);
	}
}

void UInputResponse_ToggleCursor::OnStarted_Implementation(const FInputActionValue& Value)
{
	if (ATechvizPlayerController* Controller = Cast<ATechvizPlayerController>(m_PlayerController))
	{
		Controller->ToggleCursorMode();
		UE_LOG(LogTechvizInput, Log, TEXT("Cursor mode %s."), Controller->IsCursorMode() ? TEXT("on") : TEXT("off"));
	}
}
