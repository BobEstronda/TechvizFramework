#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TechvizCharacter.generated.h"

class UCameraComponent;
class UDynamicCameraAnchorComponent;
class UPlayerInteractionComponent;

/**
 * First-person walker (FPS style).
 *
 *  - Camera: eye of the pawn. It follows the control rotation and is what the interaction system aims with
 *    (UPlayerInteractionComponent uses the first camera of the pawn).
 *  - DynamicCameraAnchor: what the player sees in first person. ATechvizPlayerController activates it on possess and
 *    whenever it leaves the map view (UDynamicCameraSubsystem owns the view target).
 *  - PlayerInteraction: picks the best interactable in front of the camera; F calls TryInteract (UInputResponse_Interact).
 */
UCLASS()
class TECHVIZFRAMEWORK_API ATechvizCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ATechvizCharacter(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "Techviz|Character")
	UCameraComponent* GetCamera() const { return Camera; }

	UFUNCTION(BlueprintPure, Category = "Techviz|Character")
	UDynamicCameraAnchorComponent* GetDynamicCameraAnchor() const { return DynamicCameraAnchor; }

	UFUNCTION(BlueprintPure, Category = "Techviz|Character")
	UPlayerInteractionComponent* GetPlayerInteraction() const { return PlayerInteraction; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Techviz|Character")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Techviz|Character")
	TObjectPtr<UDynamicCameraAnchorComponent> DynamicCameraAnchor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Techviz|Character")
	TObjectPtr<UPlayerInteractionComponent> PlayerInteraction;
};
