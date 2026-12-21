#include "TechvizCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "DynamicCameraAnchorComponent.h"
#include "DynamicCameraData.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PlayerInteractionComponent.h"
#include "UObject/ConstructorHelpers.h"

ATechvizCharacter::ATechvizCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	BaseEyeHeight = 64.f;

	// FPS: the body turns with the mouse, never with the movement direction.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = 350.f;
	Movement->bOrientRotationToMovement = false;
	Movement->BrakingDecelerationWalking = 2000.f;
	Movement->GetNavAgentPropertiesRef().bCanCrouch = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	Camera->bUsePawnControlRotation = true;

	DynamicCameraAnchor = CreateDefaultSubobject<UDynamicCameraAnchorComponent>(TEXT("DynamicCameraAnchor"));
	DynamicCameraAnchor->SetupAttachment(Camera);
	DynamicCameraAnchor->AnchorName = NSLOCTEXT("TechvizCharacter", "FirstPerson", "Primeira pessoa");
	static ConstructorHelpers::FObjectFinder<UDynamicCameraData> FirstPerson(TEXT("/DynamicCameraSystem/Data/DCD_FirstPerson.DCD_FirstPerson"));
	if (FirstPerson.Succeeded())
	{
		DynamicCameraAnchor->CameraData = FirstPerson.Object;
	}

	PlayerInteraction = CreateDefaultSubobject<UPlayerInteractionComponent>(TEXT("PlayerInteraction"));
}
