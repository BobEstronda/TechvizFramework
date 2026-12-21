// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MaterialSlotPointGenerator.h"
#include "InteractivePointActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UInteractableComponent;
class UWidgetComponent;
class UInteractivePointWidget;
class UListenInputEventComponent;
class AInteractivePointActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FInteractivePointHovered, AInteractivePointActor*, Point, bool, bHovered);
class ADynamicCameraAnchorActor;
class AMaterialSlotPointGenerator;

UENUM(BlueprintType)
enum class EInteractivePointApplyMode : uint8
{
	Slot  UMETA(DisplayName = "Only This Slot"),
	Group UMETA(DisplayName = "Whole Group")
};

/**
 * Interactive point bound to ONE material slot of a mesh in the level (spawned by AMaterialSlotPointGenerator).
 * Changes the material of its own slot, or of every slot of its group (e.g. all "Suite" slots).
 *
 * Widget (screen space, UInteractivePointWidget by default): the dot shows while the point is relevant (the player is
 * near and looks at it); the mouse over it opens the card (texts from AMaterialSlotPointGenerator::GetPointInfo) and
 * its "Trocar" button calls Interact.
 */
UCLASS()
class TECHVIZFRAMEWORK_API AInteractivePointActor : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AInteractivePointActor();

	virtual void PostLoad() override;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleInteraction(AActor* InteractingActor);

	UFUNCTION()
	void HandleRelevanceChanged(bool bIsRelevant);

public:
	// Called every frame
	//virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	TObjectPtr<UInteractableComponent> Interactable;

	// Dot + card of the point (screen space). Its Widget Class may be a Blueprint subclass of UInteractivePointWidget.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	TObjectPtr<UWidgetComponent> Widget;

	// Interacts with this point as the player does (Interactable->OnInteract -> OnPointInteracted and the generator).
	// False when the Interactable cannot interact.
	UFUNCTION(BlueprintCallable, Category = "Interactive Point")
	bool Interact(AActor* InteractingActor);

	UFUNCTION(BlueprintPure, Category = "Interactive Point")
	UWidgetComponent* GetPointWidgetComponent() const { return Widget; }

	UFUNCTION(BlueprintPure, Category = "Interactive Point")
	UInteractivePointWidget* GetPointWidget() const;

	// What the widget shows now (state and texts).
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Interactive Point")
	FInteractivePointInfo Info;

	// Asks the generator for the texts and state again (AMaterialSlotPointGenerator::GetPointInfo) and updates the widget.
	UFUNCTION(BlueprintCallable, Category = "Interactive Point")
	void RefreshInfo();

	// The mouse entered / left the widget (UInteractivePointWidget).
	void HandleWidgetHovered(bool bHovered);

	// The mouse is over the point's widget (the card is open). E.g. light the surface up.
	UPROPERTY(BlueprintAssignable, Category = "Interactive Point")
	FInteractivePointHovered OnPointHovered;

	// The player interacted with this point ("Trocar" of its widget). The generator is told too (AMaterialSlotPointGenerator::OnPointInteracted).
	UPROPERTY(BlueprintAssignable, Category = "Interactive Point")
	FMaterialSlotPointInteracted OnPointInteracted;

	//UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point")
	//TObjectPtr<UListenInputEventComponent> ListenInputEvent;

	// --- Slot binding (filled by the generator) ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point|Slot")
	TObjectPtr<AMaterialSlotPointGenerator> Generator;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point|Slot")
	TObjectPtr<UStaticMeshComponent> TargetMeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point|Slot")
	int32 MaterialIndex = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point|Slot")
	FName SlotName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point|Slot")
	FName GroupName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactive Point|Slot")
	TObjectPtr<ADynamicCameraAnchorActor> CameraAnchor;

	// --- Material options ---

	// Used by ApplyMaterial / ApplyMaterialOption / Next / Previous.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Material")
	EInteractivePointApplyMode ApplyMode = EInteractivePointApplyMode::Slot;

	// Materials of this point. Empty = uses the MaterialOptions of its group (set in the generator).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point|Material")
	TArray<TObjectPtr<UMaterialInterface>> MaterialOptions;

	//UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Interactive Point|Material")
	//int32 CurrentOptionIndex = INDEX_NONE;

	void InitSlot(AMaterialSlotPointGenerator* InGenerator, UStaticMeshComponent* InMeshComponent, int32 InMaterialIndex, FName InSlotName, FName InGroupName, ADynamicCameraAnchorActor* InCameraAnchor);

	// Point that represents a whole group: ApplyMode = Group. The representative slot is the one it was placed on (used by GetSlotMaterial).
	void InitGroup(AMaterialSlotPointGenerator* InGenerator, FName InGroupName, UStaticMeshComponent* InRepresentativeMesh, int32 InRepresentativeMaterialIndex, ADynamicCameraAnchorActor* InCameraAnchor);

	// Changes only the slot this point was created for.
	UFUNCTION(BlueprintCallable, Category = "Interactive Point|Material")
	void SetSlotMaterial(UMaterialInterface* NewMaterial);

	// Changes every slot of this point's group.
	UFUNCTION(BlueprintCallable, Category = "Interactive Point|Material")
	void SetGroupMaterial(UMaterialInterface* NewMaterial);

	// Slot or Group, according to ApplyMode.
	//UFUNCTION(BlueprintCallable, Category = "Interactive Point|Material")
	//void ApplyMaterial(UMaterialInterface* NewMaterial);

	//UFUNCTION(BlueprintCallable, Category = "Interactive Point|Material")
	//void ApplyMaterialOption(int32 OptionIndex);
	//
	//UFUNCTION(BlueprintCallable, CallInEditor, Category = "Interactive Point|Material")
	//void NextMaterialOption();
	//
	//UFUNCTION(BlueprintCallable, CallInEditor, Category = "Interactive Point|Material")
	//void PreviousMaterialOption();

	UFUNCTION(BlueprintPure, Category = "Interactive Point|Material")
	UMaterialInterface* GetSlotMaterial() const;

	UFUNCTION(BlueprintPure, Category = "Interactive Point|Material")
	TArray<UMaterialInterface*> GetAvailableMaterialOptions() const;
};
