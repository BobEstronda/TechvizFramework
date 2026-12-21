// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Misc/Guid.h"
#include "MaterialSlotPointGenerator.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UDynamicCameraData;
class ADynamicCameraAnchorActor;
class AInteractivePointActor;
class UMaterialInstanceDynamic;
class UTexture;
class UPrimitiveComponent;

UENUM(BlueprintType)
enum class EMaterialSlotGenerationMode : uint8
{
	// Skipped by GeneratePoints (existing actors are kept).
	None     UMETA(DisplayName = "Don't Generate"),
	// One actor per material slot.
	PerSlot  UMETA(DisplayName = "Per Material Slot"),
	// One actor per group (placed on the biggest face of the group).
	PerGroup UMETA(DisplayName = "Per Group")
};


// One material slot of one mesh component, and the actors generated for it.
USTRUCT(BlueprintType)
struct TECHVIZFRAMEWORK_API FMaterialSlotEntry
{
	GENERATED_BODY()

	FMaterialSlotEntry() : Vid(FGuid::NewGuid())
	{
	}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	TObjectPtr<AActor> Owner;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	TObjectPtr<UMaterialInstanceDynamic> MaterialInstanceDynamic;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	int32 MaterialIndex = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	FName SlotName;

	// External id of this surface (e.g. the Rocco platform VID). Letters, digits and . _ : - (max 128). Kept when regenerating.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material Slot", meta = (IgnoreForMemberInitializationTest))
	FGuid Vid;

	// Kind of surface (e.g. "piso", "parede"). Empty = decided by the game from the actor and slot names. Kept when regenerating.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Slot")
	FName SurfaceType;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	TObjectPtr<AInteractivePointActor> InteractivePoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot")
	TObjectPtr<ADynamicCameraAnchorActor> CameraAnchor;

	void ResolveMesh() 
	{
		if (!MeshComponent)
		{
			if (Owner)
			{
				MeshComponent = Owner->FindComponentByClass<UStaticMeshComponent>();
			}
		}
	}
};

// What to change on the dynamic material instance of a slot. Empty textures / maps leave the parameter as it is.
USTRUCT(BlueprintType)
struct TECHVIZFRAMEWORK_API FMaterialSurfaceParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Surface")
	TObjectPtr<UTexture> BaseColor = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Surface")
	TObjectPtr<UTexture> Normal = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Surface")
	TObjectPtr<UTexture> ORM = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Surface")
	TMap<FName, float> Scalars;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Surface")
	TMap<FName, FLinearColor> Vectors;

	// Other texture parameters by name.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Surface")
	TMap<FName, TObjectPtr<UTexture>> Textures;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMaterialSlotPointInteracted, AInteractivePointActor*, Point, AActor*, InteractingActor);

// What the widget of an interactive point shows (Figma "Bolinhas: estados").
UENUM(BlueprintType)
enum class EInteractivePointState : uint8
{
	Undefined UMETA(DisplayName = "A definir"),  // four dashes turning slowly
	Chosen    UMETA(DisplayName = "Escolhida"),  // full ring, secondary color
	Preview   UMETA(DisplayName = "Em prévia")   // its quick preview is open (after the click)
};

USTRUCT(BlueprintType)
struct TECHVIZFRAMEWORK_API FInteractivePointInfo
{
	GENERATED_BODY()

	// Small line of the card, e.g. "Bancada da ilha".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point")
	FText Caption;

	// Main line of the card, e.g. "Terrazzo areia · padrão".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point")
	FText Detail;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactive Point")
	EInteractivePointState State = EInteractivePointState::Undefined;
};

// Slots that share the same name prefix (e.g. "Suite", "Bathroom_Suite").
USTRUCT(BlueprintType)
struct TECHVIZFRAMEWORK_API FMaterialSlotGroup
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot Group")
	FName GroupName;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Material Slot Group")
	FString RoomId;

	// Default options for every interactive point of this group (kept when regenerating).
	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Slot Group")
	//TArray<TObjectPtr<UMaterialInterface>> MaterialOptions;

	// Editable only so each entry's Vid can be set; the other fields are read-only and the size is fixed.
	UPROPERTY(EditAnywhere, BlueprintReadOnly/*, EditFixedSize*/, Category = "Material Slot Group")
	TArray<FMaterialSlotEntry> Slots;

	// Only set when interactive points are generated Per Group.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot Group")
	TObjectPtr<AInteractivePointActor> InteractivePoint;

	// Only set when cameras are generated Per Group.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Slot Group")
	TObjectPtr<ADynamicCameraAnchorActor> CameraAnchor;
};


/**
 * Editor tool: reads every material slot of the target meshes, groups the slots by name
 * (the text before a delimiter, e.g. "Bathroom_Suite_2DM_2_85x2_3" -> "Bathroom_Suite")
 * and spawns, per slot, one ADynamicCameraAnchorActor and one AInteractivePointActor facing the slot's surface.
 *
 * The geometry is read from the render data (LOD 0): always available in editor; in cooked builds it requires "Allow CPU Access" on the mesh.
 */
UCLASS()
class TECHVIZFRAMEWORK_API AMaterialSlotPointGenerator : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AMaterialSlotPointGenerator();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	//virtual void Tick(float DeltaTime) override;

	// Actors whose static mesh components will be processed (a single mesh or a whole group).
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Generator|Source")
	TArray<TObjectPtr<AActor>> TargetActors;

	// How interactive points are generated (independent from the cameras).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Source")
	EMaterialSlotGenerationMode InteractivePointMode = EMaterialSlotGenerationMode::PerSlot;

	// How camera anchors are generated (independent from the interactive points).
	// A point uses the camera of its slot, or the camera of its group when cameras are Per Group.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Source")
	EMaterialSlotGenerationMode CameraMode = EMaterialSlotGenerationMode::PerSlot;

	// Group name = text before the first delimiter found in the slot name (case insensitive).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Grouping")
	TArray<FString> GroupDelimiters /*= { TEXT("_2DM") }*/;

	// Slots without any delimiter are ignored. If false, the full slot name becomes the group.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Grouping")
	bool bIgnoreSlotsWithoutDelimiter = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Grouping")
	TArray<FName> ExcludedSlotNames /*= {TEXT("BaseMaterial")}*/ ;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Spawn")
	TSubclassOf<AInteractivePointActor> InteractivePointClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Spawn")
	TSubclassOf<ADynamicCameraAnchorActor> CameraAnchorClass;

	// Assigned to every spawned camera anchor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Spawn")
	TObjectPtr<UDynamicCameraData> CameraData;

	// Distance of the interactive point from the slot's surface (along the face normal).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0"))
	float PointSurfaceOffset = 20.f;

	// Computes the camera distance so the whole face fits in the FOV (CameraData FOV, or 90).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement")
	bool bAutoCameraDistance = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0", EditCondition = "!bAutoCameraDistance"))
	float CameraDistance = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0"))
	float MinCameraDistance = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0"))
	float MaxCameraDistance = 800.f;

	// Extra margin around the face when bAutoCameraDistance is on (1 = face touches the frame).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "1", EditCondition = "bAutoCameraDistance"))
	float FramingMargin = 1.2f;

	// Traces from the face to the camera and pulls the camera in front of any wall in between.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement")
	bool bClampCameraWithTrace = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0", EditCondition = "bClampCameraWithTrace"))
	float CameraWallPadding = 20.f;

	// Triangles whose normals differ less than this angle (and lie on the same plane) form one face. The biggest face of the slot is used.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0", ClampMax = "90"))
	float FaceNormalToleranceDegrees = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator|Placement", meta = (ClampMin = "0"))
	float FacePlaneTolerance = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Result")
	TArray<FMaterialSlotGroup> Groups;

	// Generates interactive points and cameras, each according to its own mode.
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator")
	void GeneratePoints();

	UFUNCTION(BlueprintNativeEvent, Category = "Generator|Result")
	void OnGeneratedGroups();

	// Regenerates only the interactive points, according to InteractivePointMode. Cameras are kept.
	//UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator")
	//void GenerateInteractivePoints();

	// Regenerates only the camera anchors, according to CameraMode. Points are kept and relinked to the new cameras.
	//UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator")
	//void GenerateCameras();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator")
	void ClearGeneratedPoints();

	//UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator")
	void ClearInteractivePoints();

	//UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator")
	void ClearCameras();

	// --- Dynamic material instance parameters (runtime) ---

	// Texture parameter names used by FMaterialSurfaceParams (MM_Environment: Albedo / Normal / ORM).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Material")
	FName BaseColorParameter = TEXT("Albedo");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Material")
	FName NormalParameter = TEXT("Normal");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Material")
	FName ORMParameter = TEXT("ORM");

	// One slot (its dynamic material instance). False if the slot does not exist.
	UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	bool ApplyParamsToSlot(FName GroupName, int32 SlotIndex, const FMaterialSurfaceParams& Params);

	// Every slot with this Vid. Returns how many slots changed.
	UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	int32 ApplyParamsToVid(const FGuid& Vid, const FMaterialSurfaceParams& Params);

	// A whole group/room. SurfaceType filters the slots (e.g. only "parede"); None = every slot. Returns how many changed.
	UFUNCTION(BlueprintCallable, Category = "Generator|Material", meta = (AdvancedDisplay = "SurfaceType"))
	int32 ApplyParamsToGroup(FName GroupName, const FMaterialSurfaceParams& Params, FName SurfaceType = NAME_None);

	// Back to the slot's original look (clears the dynamic instance overrides).
	UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	int32 ResetVid(const FGuid& Vid);

	// The slot's dynamic material instance, created on demand.
	UMaterialInstanceDynamic* GetOrCreateDynamicMaterial(FMaterialSlotEntry& Entry);

	// Slots whose mesh is gone (the level was rebuilt after the points were generated) are linked again to the static
	// mesh of the level that has a material slot with the same name. Called on BeginPlay; in the editor, save the level
	// afterwards to keep it. Returns how many slots were linked again.
	UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	int32 RelinkMissingMeshes();

	// Slots of a Vid / of the mesh section under a hit.
	TArray<FMaterialSlotEntry*> FindSlotsByVid(const FGuid& Vid);
	FMaterialSlotEntry* FindSlot(const UPrimitiveComponent* Component, int32 MaterialIndex, FName* OutGroupName = nullptr);

	// Called by an interactive point of this generator when the player interacts with it ("Trocar" of its widget).
	UFUNCTION(BlueprintNativeEvent, Category = "Generator|Interaction")
	void OnPointInteracted(AInteractivePointActor* Point, AActor* InteractingActor);

	// Texts and state of a point's widget. Default: the group / slot name, the current material name, "A definir".
	// Viewer: the player pawn (a point of a whole group may depend on where it looks), may be null.
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Generator|Interaction")
	FInteractivePointInfo GetPointInfo(const AInteractivePointActor* Point, const AActor* Viewer) const;

	// Every point of this generator asks GetPointInfo again (call it when a choice changes).
	UFUNCTION(BlueprintCallable, Category = "Generator|Interaction")
	void RefreshPointsInfo();

	UPROPERTY(BlueprintAssignable, Category = "Generator|Interaction")
	FMaterialSlotPointInteracted OnPointInteractedEvent;

	UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	void SetGroupMaterial(FName GroupName, UMaterialInterface* NewMaterial);

	UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	static void SetSlotMaterial(UStaticMeshComponent* MeshComponent, int32 MaterialIndex, UMaterialInterface* NewMaterial);

	UFUNCTION(BlueprintPure, Category = "Generator")
	FName GetGroupNameFromSlot(FName SlotName) const;

	// Fills every empty Vid with the slot name (invalid characters become '_', duplicates get a _2, _3... suffix) and logs invalid/duplicated Vids.
	//UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator|Vid")
	//void AutoFillVids();

	// Logs empty, invalid and duplicated Vids.
	//UFUNCTION(CallInEditor, BlueprintCallable, Category = "Generator|Vid")
	//void ValidateVids() const;

	// Slot with this Vid (case sensitive). False if none.
	//UFUNCTION(BlueprintCallable, Category = "Generator|Vid")
	//bool FindSlotByVid(const FString& InVid, FMaterialSlotEntry& OutEntry, FName& OutGroupName) const;

	// Vid of a slot ("" if the slot is not in Groups or has no Vid).
	//UFUNCTION(BlueprintPure, Category = "Generator|Vid")
	//FString GetVidForSlot(const UStaticMeshComponent* MeshComponent, int32 MaterialIndex) const;

	// Every non-empty Vid of every group.
	//UFUNCTION(BlueprintPure, Category = "Generator|Vid")
	//TArray<FString> GetAllVids() const;

	// ^[A-Za-z0-9._:-]{1,128}$
	//UFUNCTION(BlueprintPure, Category = "Generator|Vid")
	//static bool IsValidVid(const FString& InVid);

	// Applies a material to every slot with this Vid. False if no slot has it.
	//UFUNCTION(BlueprintCallable, Category = "Generator|Material")
	//bool SetVidMaterial(const FString& InVid, UMaterialInterface* NewMaterial);

	FMaterialSlotGroup* FindGroup(FName GroupName);
	const FMaterialSlotGroup* FindGroup(FName GroupName) const;

private:
	struct FSlotFace
	{
		FVector Center = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
		float Radius = 0.f;
		double Area = 0.0;
	};

	// Biggest planar face of the slot in world space. False if the slot has no geometry / no CPU data.
	bool ComputeSlotFace(const UStaticMeshComponent* MeshComponent, int32 MaterialIndex, FSlotFace& OutFace) const;

	float ComputeCameraDistance(const FSlotFace& Face) const;

	// Faces of the last RefreshSlots, parallel to Groups[i].Slots[j].
	TArray<TArray<FSlotFace>> GroupFaces;

	// Rebuilds Groups/Slots from the target meshes. Actors of slots/groups that still exist are kept, the others are destroyed.
	void RefreshSlots();

	void SpawnInteractivePoints(EMaterialSlotGenerationMode Mode);
	void SpawnCameras(EMaterialSlotGenerationMode Mode);

	// Points the existing interactive points to the current cameras.
	void LinkPointsToCameras();

	// Slot with the biggest face of the group: where Per Group actors are placed.
	int32 GetRepresentativeSlot(int32 GroupIndex) const;

	ADynamicCameraAnchorActor* SpawnCameraAnchor(FName GroupName, const FString& Label, const FSlotFace& Face);
	AInteractivePointActor* SpawnInteractivePoint(FName GroupName, const FString& Label, const FSlotFace& Face);

	FActorSpawnParameters MakeSpawnParameters() const;
	void PlaceInGroupFolder(AActor* Actor, FName GroupName, const FString& Label) const;
};
