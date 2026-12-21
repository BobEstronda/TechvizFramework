// Fill out your copyright notice in the Description page of Project Settings.


#include "InteractivePointActor.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "InteractableComponent.h"
#include "InteractivePointWidget.h"
#include "ListenInputEventComponent.h"
#include "MaterialSlotPointGenerator.h"

DEFINE_LOG_CATEGORY_STATIC(LogInteractivePoint, Log, All);

// Sets default values
AInteractivePointActor::AInteractivePointActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	// Root with real bounds: the interaction subsystem uses the root bounds for overlap tests.
	InteractionSphere = CreateDefaultSubobject<USphereComponent>("InteractionSphere");
	InteractionSphere->InitSphereRadius(30.f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InteractionSphere->SetCanEverAffectNavigation(false);
	InteractionSphere->SetHiddenInGame(false);
	SetRootComponent(InteractionSphere);

	Interactable = CreateDefaultSubobject<UInteractableComponent>("Interactable");

	// Dot + card, drawn over the viewport where the point is (the dot is the middle of the widget).
	Widget = CreateDefaultSubobject<UWidgetComponent>("Widget");
	Widget->SetupAttachment(InteractionSphere);
	Widget->SetWidgetSpace(EWidgetSpace::Screen);
	Widget->SetDrawAtDesiredSize(true);
	Widget->SetPivot(FVector2D(0.5f, 0.5f));
	Widget->SetWidgetClass(UInteractivePointWidget::StaticClass());
	Widget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Widget->SetGenerateOverlapEvents(false);
	Widget->SetCanEverAffectNavigation(false);

	//ListenInputEvent = CreateDefaultSubobject<UListenInputEventComponent>("ListenInputEvent");
}

void AInteractivePointActor::PostLoad()
{
	Super::PostLoad();

	// Points saved while "Widget" was a Blueprint component: their saved component lands on the C++ "Widget" (same
	// name) and brings "created by the construction script" with it, so the construction script would destroy it.
	// Make it the C++ component again, on this point's own sphere.
	UWidgetComponent* Native = Cast<UWidgetComponent>(StaticFindObjectFast(UWidgetComponent::StaticClass(), this, TEXT("Widget")));
	if (!Native || HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		return;
	}
	if (Native->CreationMethod != EComponentCreationMethod::Native)
	{
		UE_LOG(LogInteractivePoint, Log, TEXT("%s: Widget saved as a Blueprint component, back to C++."), *GetName());
		Native->CreationMethod = EComponentCreationMethod::Native;
		BlueprintCreatedComponents.Remove(Native);
	}
	Widget = Native;
	if (InteractionSphere && Native->GetAttachParent() != InteractionSphere)
	{
		Native->SetupAttachment(InteractionSphere);
	}
}

// Called when the game starts or when spawned
//void AInteractivePointActor::BeginPlay()
//{
//	Super::BeginPlay();
//
//}
//
//// Called every frame
//void AInteractivePointActor::Tick(float DeltaTime)
//{
//	Super::Tick(DeltaTime);
//
//}

void AInteractivePointActor::InitSlot(AMaterialSlotPointGenerator* InGenerator, UStaticMeshComponent* InMeshComponent, int32 InMaterialIndex, FName InSlotName, FName InGroupName, ADynamicCameraAnchorActor* InCameraAnchor)
{
	Generator = InGenerator;
	TargetMeshComponent = InMeshComponent;
	MaterialIndex = InMaterialIndex;
	SlotName = InSlotName;
	GroupName = InGroupName;
	CameraAnchor = InCameraAnchor;
	//CurrentOptionIndex = INDEX_NONE;

	if (Interactable)
	{
		Interactable->InteractionText = FText::FromName(SlotName);
	}
}

void AInteractivePointActor::InitGroup(AMaterialSlotPointGenerator* InGenerator, FName InGroupName, UStaticMeshComponent* InRepresentativeMesh, int32 InRepresentativeMaterialIndex, ADynamicCameraAnchorActor* InCameraAnchor)
{
	InitSlot(InGenerator, InRepresentativeMesh, InRepresentativeMaterialIndex, NAME_None, InGroupName, InCameraAnchor);
	ApplyMode = EInteractivePointApplyMode::Group;

	if (Interactable)
	{
		Interactable->InteractionText = FText::FromName(GroupName);
	}
}

void AInteractivePointActor::SetSlotMaterial(UMaterialInterface* NewMaterial)
{
	AMaterialSlotPointGenerator::SetSlotMaterial(TargetMeshComponent, MaterialIndex, NewMaterial);
}

void AInteractivePointActor::SetGroupMaterial(UMaterialInterface* NewMaterial)
{
	if (!IsValid(Generator))
	{
		UE_LOG(LogInteractivePoint, Warning, TEXT("%s: no generator, applying only to its own slot."), *GetName());
		SetSlotMaterial(NewMaterial);
		return;
	}

	Generator->SetGroupMaterial(GroupName, NewMaterial);
}

//void AInteractivePointActor::ApplyMaterial(UMaterialInterface* NewMaterial)
//{
//	if (ApplyMode == EInteractivePointApplyMode::Group)
//	{
//		SetGroupMaterial(NewMaterial);
//	}
//	else
//	{
//		SetSlotMaterial(NewMaterial);
//	}
//}

//void AInteractivePointActor::ApplyMaterialOption(int32 OptionIndex)
//{
//	const TArray<UMaterialInterface*> Options = GetAvailableMaterialOptions();
//	if (!Options.IsValidIndex(OptionIndex))
//	{
//		UE_LOG(LogInteractivePoint, Warning, TEXT("%s: invalid material option %d (%d options)."), *GetName(), OptionIndex, Options.Num());
//		return;
//	}
//
//	CurrentOptionIndex = OptionIndex;
//	ApplyMaterial(Options[OptionIndex]);
//}

//void AInteractivePointActor::NextMaterialOption()
//{
//	const int32 Num = GetAvailableMaterialOptions().Num();
//	if (Num == 0) return;
//
//	ApplyMaterialOption((CurrentOptionIndex + 1 + Num) % Num);
//}
//
//void AInteractivePointActor::PreviousMaterialOption()
//{
//	const int32 Num = GetAvailableMaterialOptions().Num();
//	if (Num == 0) return;
//
//	const int32 Current = CurrentOptionIndex == INDEX_NONE ? 0 : CurrentOptionIndex;
//	ApplyMaterialOption((Current - 1 + Num) % Num);
//}

UMaterialInterface* AInteractivePointActor::GetSlotMaterial() const
{
	return IsValid(TargetMeshComponent) ? TargetMeshComponent->GetMaterial(MaterialIndex) : nullptr;
}

TArray<UMaterialInterface*> AInteractivePointActor::GetAvailableMaterialOptions() const
{
	TArray<UMaterialInterface*> Options;

	const TArray<TObjectPtr<UMaterialInterface>>* Source = &MaterialOptions;
	//if (MaterialOptions.IsEmpty() && IsValid(Generator))
	//{
	//	if (const FMaterialSlotGroup* Group = Generator->FindGroup(GroupName))
	//	{
	//		Source = &Group->MaterialOptions;
	//	}
	//}

	for (UMaterialInterface* Material : *Source)
	{
		if (Material)
		{
			Options.Add(Material);
		}
	}

	return Options;
}

void AInteractivePointActor::BeginPlay()
{
	Super::BeginPlay();
	if (Interactable)
	{
		Interactable->OnInteraction.AddUniqueDynamic(this, &AInteractivePointActor::HandleInteraction);
		Interactable->OnInteractionStateChanged.AddUniqueDynamic(this, &AInteractivePointActor::HandleRelevanceChanged);
	}
	if (Widget && !Widget->GetUserWidgetObject())
	{
		Widget->InitWidget();
	}
	if (UInteractivePointWidget* PointWidget = GetPointWidget())
	{
		PointWidget->SetPoint(this);
	}
	else if (Widget && Widget->GetWidgetClass())
	{
		UE_LOG(LogInteractivePoint, Warning, TEXT("%s: widget class %s is not a UInteractivePointWidget (no dot / Trocar)."), *GetName(), *GetNameSafe(Widget->GetWidgetClass()));
	}
	HandleRelevanceChanged(Interactable && Interactable->IsRelevant());
}

void AInteractivePointActor::HandleRelevanceChanged(bool bIsRelevant)
{
	if (bIsRelevant)
	{
		RefreshInfo();
	}
	if (UInteractivePointWidget* PointWidget = GetPointWidget())
	{
		PointWidget->SetPresent(bIsRelevant);
	}
}

UInteractivePointWidget* AInteractivePointActor::GetPointWidget() const
{
	return Widget ? Cast<UInteractivePointWidget>(Widget->GetUserWidgetObject()) : nullptr;
}

void AInteractivePointActor::RefreshInfo()
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Viewer = PC ? PC->GetPawn() : nullptr;

	if (IsValid(Generator))
	{
		Info = Generator->GetPointInfo(this, Viewer);
	}
	else
	{
		Info.Caption = FText::FromName(SlotName.IsNone() ? GroupName : SlotName);
	}
	if (UInteractivePointWidget* PointWidget = GetPointWidget())
	{
		PointWidget->SetInfo(Info);
	}
}

void AInteractivePointActor::HandleWidgetHovered(bool bHovered)
{
	if (bHovered)
	{
		RefreshInfo(); // a point of a whole room depends on where the player looks
	}
	OnPointHovered.Broadcast(this, bHovered);
}

bool AInteractivePointActor::Interact(AActor* InteractingActor)
{
	if (!Interactable || !Interactable->bCanInteract)
	{
		return false;
	}
	Interactable->OnInteract(InteractingActor); // -> OnInteraction -> HandleInteraction
	return true;
}

void AInteractivePointActor::HandleInteraction(AActor* InteractingActor)
{
	OnPointInteracted.Broadcast(this, InteractingActor);
	if (IsValid(Generator))
	{
		Generator->OnPointInteracted(this, InteractingActor);
	}
	else
	{
		UE_LOG(LogInteractivePoint, Warning, TEXT("%s: interacted, but it has no generator."), *GetName());
	}
}
