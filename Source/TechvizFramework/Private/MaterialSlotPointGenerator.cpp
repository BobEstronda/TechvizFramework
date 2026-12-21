// Fill out your copyright notice in the Description page of Project Settings.


#include "MaterialSlotPointGenerator.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshResources.h"
#include "DynamicCameraAnchorActor.h"
#include "DynamicCameraAnchorComponent.h"
#include "DynamicCameraData.h"
#include "InteractivePointActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogMaterialSlotGenerator, Log, All);

namespace MaterialSlotPointGenerator
{
	void DestroyGeneratedActor(AActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return;
		}

#if WITH_EDITOR
		UWorld* World = Actor->GetWorld();
		if (World && !World->IsGameWorld())
		{
			World->EditorDestroyActor(Actor, true);
			return;
		}
#endif

		Actor->Destroy();
	}
}

// Sets default values
AMaterialSlotPointGenerator::AMaterialSlotPointGenerator()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>("Root"));

	InteractivePointClass = AInteractivePointActor::StaticClass();
	CameraAnchorClass = ADynamicCameraAnchorActor::StaticClass();
}

// Called when the game starts or when spawned
void AMaterialSlotPointGenerator::BeginPlay()
{
	Super::BeginPlay();

	RelinkMissingMeshes();

	// One dynamic instance per slot (reuses the one already on the mesh section). Slots whose mesh is gone are skipped.
	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& SlotEntry : Group.Slots)
		{
			GetOrCreateDynamicMaterial(SlotEntry);
		}
	}
}

//// Called every frame
//void AMaterialSlotPointGenerator::Tick(float DeltaTime)
//{
//	Super::Tick(DeltaTime);
//
//}

void AMaterialSlotPointGenerator::GeneratePoints()
{
	RefreshSlots();

	// Cameras first, so the points can be linked to them. "Don't Generate" keeps the existing actors.
	if (CameraMode != EMaterialSlotGenerationMode::None)
	{
		SpawnCameras(CameraMode);
	}

	if (InteractivePointMode != EMaterialSlotGenerationMode::None)
	{
		SpawnInteractivePoints(InteractivePointMode);
	}
	else
	{
		LinkPointsToCameras();
	}

	OnGeneratedGroups();

	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& SlotEntry : Group.Slots)
		{
			SlotEntry.ResolveMesh();
			SlotEntry.MaterialInstanceDynamic = SlotEntry.MeshComponent->CreateDynamicMaterialInstance(SlotEntry.MaterialIndex, SlotEntry.MeshComponent->GetMaterial(SlotEntry.MaterialIndex));
		}
	}
}

void AMaterialSlotPointGenerator::OnGeneratedGroups_Implementation()
{
}

//void AMaterialSlotPointGenerator::GenerateInteractivePoints()
//{
//	if (InteractivePointMode == EMaterialSlotGenerationMode::None)
//	{
//		UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("%s: InteractivePointMode is 'Don't Generate'."), *GetName());
//		return;
//	}
//
//	RefreshSlots();
//	SpawnInteractivePoints(InteractivePointMode);
//}
//
//void AMaterialSlotPointGenerator::GenerateCameras()
//{
//	if (CameraMode == EMaterialSlotGenerationMode::None)
//	{
//		UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("%s: CameraMode is 'Don't Generate'."), *GetName());
//		return;
//	}
//
//	RefreshSlots();
//	SpawnCameras(CameraMode);
//	LinkPointsToCameras();
//}

void AMaterialSlotPointGenerator::ClearGeneratedPoints()
{
	ClearInteractivePoints();
	ClearCameras();

	for (FMaterialSlotGroup& Group : Groups)
	{
		Group.Slots.Reset();
	}

	GroupFaces.Reset();
}

void AMaterialSlotPointGenerator::ClearInteractivePoints()
{
	Modify();

	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& Entry : Group.Slots)
		{
			MaterialSlotPointGenerator::DestroyGeneratedActor(Entry.InteractivePoint);
			Entry.InteractivePoint = nullptr;
		}

		MaterialSlotPointGenerator::DestroyGeneratedActor(Group.InteractivePoint);
		Group.InteractivePoint = nullptr;
	}
}

void AMaterialSlotPointGenerator::ClearCameras()
{
	Modify();

	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& Entry : Group.Slots)
		{
			MaterialSlotPointGenerator::DestroyGeneratedActor(Entry.CameraAnchor);
			Entry.CameraAnchor = nullptr;
		}

		MaterialSlotPointGenerator::DestroyGeneratedActor(Group.CameraAnchor);
		Group.CameraAnchor = nullptr;
	}

	// Removes the links of the points to the destroyed cameras.
	LinkPointsToCameras();
}

void AMaterialSlotPointGenerator::RefreshSlots()
{
	if (!GetWorld())
	{
		return;
	}

	Modify();

	// Material options and actors of slots/groups that still exist are kept; the rest is destroyed at the end.
	TArray<FMaterialSlotGroup> PreviousGroups = MoveTemp(Groups);
	Groups.Reset();
	GroupFaces.Reset();

	int32 NumSlots = 0;
	int32 NumSkipped = 0;

	for (AActor* Target : TargetActors)
	{
		if (!IsValid(Target))
		{
			continue;
		}

		TArray<UStaticMeshComponent*> MeshComponents;
		Target->GetComponents(MeshComponents);

		for (UStaticMeshComponent* MeshComponent : MeshComponents)
		{
			// Instances share the same slots: one point per instance is not what we want here.
			if (!IsValid(MeshComponent) || !MeshComponent->GetStaticMesh() || MeshComponent->IsA<UInstancedStaticMeshComponent>())
			{
				continue;
			}

			const TArray<FStaticMaterial>& StaticMaterials = MeshComponent->GetStaticMesh()->GetStaticMaterials();
			for (int32 MaterialIndex = 0; MaterialIndex < StaticMaterials.Num(); ++MaterialIndex)
			{
				const FName SlotName = StaticMaterials[MaterialIndex].MaterialSlotName;
				const FName GroupName = GetGroupNameFromSlot(SlotName);
				if (GroupName.IsNone())
				{
					continue;
				}

				FSlotFace Face;
				if (!ComputeSlotFace(MeshComponent, MaterialIndex, Face))
				{
					UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("Slot '%s' of '%s' has no readable geometry, skipped."), *SlotName.ToString(), *MeshComponent->GetPathName());
					++NumSkipped;
					continue;
				}

				FMaterialSlotGroup* PreviousGroup = PreviousGroups.FindByPredicate([GroupName](const FMaterialSlotGroup& Group) { return Group.GroupName == GroupName; });

				int32 GroupIndex = Groups.IndexOfByPredicate([GroupName](const FMaterialSlotGroup& Group) { return Group.GroupName == GroupName; });
				if (GroupIndex == INDEX_NONE)
				{
					GroupIndex = Groups.AddDefaulted();
					GroupFaces.AddDefaulted();

					FMaterialSlotGroup& NewGroup = Groups[GroupIndex];
					NewGroup.GroupName = GroupName;

					if (PreviousGroup)
					{
						//NewGroup.MaterialOptions = PreviousGroup->MaterialOptions;
						NewGroup.InteractivePoint = PreviousGroup->InteractivePoint;
						NewGroup.CameraAnchor = PreviousGroup->CameraAnchor;
						PreviousGroup->InteractivePoint = nullptr;
						PreviousGroup->CameraAnchor = nullptr;
					}
				}

				FMaterialSlotEntry& Entry = Groups[GroupIndex].Slots.AddDefaulted_GetRef();
				Entry.Owner = Target;
				Entry.MeshComponent = MeshComponent;
				Entry.MaterialIndex = MaterialIndex;
				Entry.SlotName = SlotName;

				if (PreviousGroup)
				{
					FMaterialSlotEntry* PreviousEntry = PreviousGroup->Slots.FindByPredicate([MeshComponent, MaterialIndex](const FMaterialSlotEntry& Candidate)
						{
							return Candidate.MeshComponent == MeshComponent && Candidate.MaterialIndex == MaterialIndex;
						});

					if (PreviousEntry)
					{
						Entry.Vid = PreviousEntry->Vid;
						Entry.SurfaceType = PreviousEntry->SurfaceType;
						Entry.InteractivePoint = PreviousEntry->InteractivePoint;
						Entry.CameraAnchor = PreviousEntry->CameraAnchor;
						PreviousEntry->InteractivePoint = nullptr;
						PreviousEntry->CameraAnchor = nullptr;
					}
				}

				GroupFaces[GroupIndex].Add(Face);
				++NumSlots;
			}
		}
	}

	// Actors whose slot/group no longer exists.
	for (FMaterialSlotGroup& PreviousGroup : PreviousGroups)
	{
		for (FMaterialSlotEntry& PreviousEntry : PreviousGroup.Slots)
		{
			MaterialSlotPointGenerator::DestroyGeneratedActor(PreviousEntry.InteractivePoint);
			MaterialSlotPointGenerator::DestroyGeneratedActor(PreviousEntry.CameraAnchor);
		}

		MaterialSlotPointGenerator::DestroyGeneratedActor(PreviousGroup.InteractivePoint);
		MaterialSlotPointGenerator::DestroyGeneratedActor(PreviousGroup.CameraAnchor);
	}

	UE_LOG(LogMaterialSlotGenerator, Log, TEXT("%s: %d slots in %d groups found, %d skipped."), *GetName(), NumSlots, Groups.Num(), NumSkipped);
}

void AMaterialSlotPointGenerator::SpawnInteractivePoints(EMaterialSlotGenerationMode Mode)
{
	// Points of the other mode would be left behind: clear every point first.
	ClearInteractivePoints();

	int32 NumPoints = 0;

	for (int32 GroupIndex = 0; GroupIndex < Groups.Num(); ++GroupIndex)
	{
		FMaterialSlotGroup& Group = Groups[GroupIndex];

		if (Mode == EMaterialSlotGenerationMode::PerGroup)
		{
			const int32 RepresentativeSlot = GetRepresentativeSlot(GroupIndex);
			if (RepresentativeSlot == INDEX_NONE)
			{
				continue;
			}

			const FMaterialSlotEntry& Representative = Group.Slots[RepresentativeSlot];

			AInteractivePointActor* Point = SpawnInteractivePoint(Group.GroupName, Group.GroupName.ToString(), GroupFaces[GroupIndex][RepresentativeSlot]);
			if (Point)
			{
				Point->InitGroup(this, Group.GroupName, Representative.MeshComponent, Representative.MaterialIndex, nullptr);
				++NumPoints;
			}

			Group.InteractivePoint = Point;
		}
		else if (Mode == EMaterialSlotGenerationMode::PerSlot)
		{
			for (int32 SlotIndex = 0; SlotIndex < Group.Slots.Num() && GroupFaces[GroupIndex].IsValidIndex(SlotIndex); ++SlotIndex)
			{
				FMaterialSlotEntry& Entry = Group.Slots[SlotIndex];

				AInteractivePointActor* Point = SpawnInteractivePoint(Group.GroupName, Entry.SlotName.ToString(), GroupFaces[GroupIndex][SlotIndex]);
				if (Point)
				{
					Point->InitSlot(this, Entry.MeshComponent, Entry.MaterialIndex, Entry.SlotName, Group.GroupName, nullptr);
					++NumPoints;
				}

				Entry.InteractivePoint = Point;
			}
		}
	}

	LinkPointsToCameras();

	UE_LOG(LogMaterialSlotGenerator, Log, TEXT("%s: %d interactive points generated."), *GetName(), NumPoints);
}

void AMaterialSlotPointGenerator::SpawnCameras(EMaterialSlotGenerationMode Mode)
{
	// Cameras of the other mode would be left behind: clear every camera first.
	ClearCameras();

	int32 NumCameras = 0;

	for (int32 GroupIndex = 0; GroupIndex < Groups.Num(); ++GroupIndex)
	{
		FMaterialSlotGroup& Group = Groups[GroupIndex];

		if (Mode == EMaterialSlotGenerationMode::PerGroup)
		{
			const int32 RepresentativeSlot = GetRepresentativeSlot(GroupIndex);
			if (RepresentativeSlot == INDEX_NONE)
			{
				continue;
			}

			Group.CameraAnchor = SpawnCameraAnchor(Group.GroupName, Group.GroupName.ToString(), GroupFaces[GroupIndex][RepresentativeSlot]);
			NumCameras += Group.CameraAnchor ? 1 : 0;
		}
		else if (Mode == EMaterialSlotGenerationMode::PerSlot)
		{
			for (int32 SlotIndex = 0; SlotIndex < Group.Slots.Num() && GroupFaces[GroupIndex].IsValidIndex(SlotIndex); ++SlotIndex)
			{
				FMaterialSlotEntry& Entry = Group.Slots[SlotIndex];
				Entry.CameraAnchor = SpawnCameraAnchor(Group.GroupName, Entry.SlotName.ToString(), GroupFaces[GroupIndex][SlotIndex]);
				NumCameras += Entry.CameraAnchor ? 1 : 0;
			}
		}
	}

	UE_LOG(LogMaterialSlotGenerator, Log, TEXT("%s: %d cameras generated."), *GetName(), NumCameras);
}

void AMaterialSlotPointGenerator::LinkPointsToCameras()
{
	for (int32 GroupIndex = 0; GroupIndex < Groups.Num(); ++GroupIndex)
	{
		const FMaterialSlotGroup& Group = Groups[GroupIndex];

		// Camera of the slot, or the camera of the group when cameras are Per Group.
		auto GetSlotCamera = [&Group](int32 SlotIndex) -> ADynamicCameraAnchorActor*
			{
				if (Group.Slots.IsValidIndex(SlotIndex) && IsValid(Group.Slots[SlotIndex].CameraAnchor))
				{
					return Group.Slots[SlotIndex].CameraAnchor;
				}
				return IsValid(Group.CameraAnchor) ? Group.CameraAnchor.Get() : nullptr;
			};

		for (int32 SlotIndex = 0; SlotIndex < Group.Slots.Num(); ++SlotIndex)
		{
			if (AInteractivePointActor* Point = Group.Slots[SlotIndex].InteractivePoint; IsValid(Point))
			{
				Point->Modify();
				Point->CameraAnchor = GetSlotCamera(SlotIndex);
			}
		}

		if (AInteractivePointActor* Point = Group.InteractivePoint; IsValid(Point))
		{
			// Group camera first; with cameras Per Slot, the camera of the slot the point was placed on.
			Point->Modify();
			Point->CameraAnchor = IsValid(Group.CameraAnchor) ? Group.CameraAnchor.Get() : GetSlotCamera(GetRepresentativeSlot(GroupIndex));
		}
	}
}

int32 AMaterialSlotPointGenerator::GetRepresentativeSlot(int32 GroupIndex) const
{
	if (!GroupFaces.IsValidIndex(GroupIndex) || GroupFaces[GroupIndex].IsEmpty())
	{
		return INDEX_NONE;
	}

	const TArray<FSlotFace>& Faces = GroupFaces[GroupIndex];

	int32 BestSlot = 0;
	for (int32 SlotIndex = 1; SlotIndex < Faces.Num(); ++SlotIndex)
	{
		if (Faces[SlotIndex].Area > Faces[BestSlot].Area)
		{
			BestSlot = SlotIndex;
		}
	}

	return BestSlot;
}

void AMaterialSlotPointGenerator::SetGroupMaterial(FName GroupName, UMaterialInterface* NewMaterial)
{
	const FMaterialSlotGroup* Group = FindGroup(GroupName);
	if (!Group)
	{
		UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("%s: group '%s' not found."), *GetName(), *GroupName.ToString());
		return;
	}

	for (const FMaterialSlotEntry& Entry : Group->Slots)
	{
		SetSlotMaterial(Entry.MeshComponent, Entry.MaterialIndex, NewMaterial);
	}
}

void AMaterialSlotPointGenerator::SetSlotMaterial(UStaticMeshComponent* MeshComponent, int32 MaterialIndex, UMaterialInterface* NewMaterial)
{
	if (!IsValid(MeshComponent) || MaterialIndex < 0 || MaterialIndex >= MeshComponent->GetNumMaterials())
	{
		return;
	}

#if WITH_EDITOR
	const UWorld* World = MeshComponent->GetWorld();
	if (!World || !World->IsGameWorld())
	{
		MeshComponent->Modify();
	}
#endif

	MeshComponent->SetMaterial(MaterialIndex, NewMaterial);
}

// =====================================================================================================================
// Dynamic material instance parameters
// =====================================================================================================================

UMaterialInstanceDynamic* AMaterialSlotPointGenerator::GetOrCreateDynamicMaterial(FMaterialSlotEntry& Entry)
{
	Entry.ResolveMesh();
	UStaticMeshComponent* Mesh = Entry.MeshComponent;
	if (!IsValid(Mesh) || Entry.MaterialIndex < 0 || Entry.MaterialIndex >= Mesh->GetNumMaterials())
	{
		return nullptr;
	}
	// Another slot of the same mesh section may already have made it.
	if (Entry.MaterialInstanceDynamic && Mesh->GetMaterial(Entry.MaterialIndex) == Entry.MaterialInstanceDynamic)
	{
		return Entry.MaterialInstanceDynamic;
	}
	if (UMaterialInstanceDynamic* Existing = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Entry.MaterialIndex)))
	{
		Entry.MaterialInstanceDynamic = Existing;
		return Existing;
	}
	Entry.MaterialInstanceDynamic = Mesh->CreateDynamicMaterialInstance(Entry.MaterialIndex, Mesh->GetMaterial(Entry.MaterialIndex));
	return Entry.MaterialInstanceDynamic;
}

int32 AMaterialSlotPointGenerator::RelinkMissingMeshes()
{
	UWorld* World = GetWorld();
	TArray<FMaterialSlotEntry*> Missing;
	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& Entry : Group.Slots)
		{
			Entry.ResolveMesh();
			if (!IsValid(Entry.MeshComponent) && !Entry.SlotName.IsNone())
			{
				Missing.Add(&Entry);
			}
		}
	}
	if (Missing.IsEmpty() || !World)
	{
		return 0;
	}

	// Material slot name -> mesh section, over the static meshes of the loaded levels (first one wins).
	TMap<FName, TPair<UStaticMeshComponent*, int32>> Sections;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->IsA<UInstancedStaticMeshComponent>() || !Mesh->GetStaticMesh())
			{
				continue;
			}
			const TArray<FStaticMaterial>& Materials = Mesh->GetStaticMesh()->GetStaticMaterials();
			for (int32 Index = 0; Index < Materials.Num(); ++Index)
			{
				if (!Materials[Index].MaterialSlotName.IsNone() && !Sections.Contains(Materials[Index].MaterialSlotName))
				{
					Sections.Add(Materials[Index].MaterialSlotName, { Mesh, Index });
				}
			}
		}
	}

	int32 Linked = 0;
	for (FMaterialSlotEntry* Entry : Missing)
	{
		if (const TPair<UStaticMeshComponent*, int32>* Section = Sections.Find(Entry->SlotName))
		{
			Entry->Owner = Section->Key->GetOwner();
			Entry->MeshComponent = Section->Key;
			Entry->MaterialIndex = Section->Value;
			Entry->MaterialInstanceDynamic = nullptr;
			++Linked;
		}
	}
	UE_LOG(LogMaterialSlotGenerator, Log, TEXT("%s: %d slots without mesh, %d linked again by material slot name."), *GetName(), Missing.Num(), Linked);
	return Linked;
}

namespace MaterialSlotPointGenerator
{
	void ApplyParams(UMaterialInstanceDynamic* Dynamic, const FMaterialSurfaceParams& Params, FName BaseColor, FName Normal, FName ORM)
	{
		const TPair<FName, UTexture*> Main[] = { { BaseColor, Params.BaseColor }, { Normal, Params.Normal }, { ORM, Params.ORM } };
		for (const TPair<FName, UTexture*>& Texture : Main)
		{
			if (Texture.Value && !Texture.Key.IsNone())
			{
				Dynamic->SetTextureParameterValue(Texture.Key, Texture.Value);
			}
		}
		for (const TPair<FName, TObjectPtr<UTexture>>& Texture : Params.Textures)
		{
			if (Texture.Value)
			{
				Dynamic->SetTextureParameterValue(Texture.Key, Texture.Value);
			}
		}
		for (const TPair<FName, float>& Scalar : Params.Scalars)
		{
			Dynamic->SetScalarParameterValue(Scalar.Key, Scalar.Value);
		}
		for (const TPair<FName, FLinearColor>& Vector : Params.Vectors)
		{
			Dynamic->SetVectorParameterValue(Vector.Key, Vector.Value);
		}
	}
}

bool AMaterialSlotPointGenerator::ApplyParamsToSlot(FName GroupName, int32 SlotIndex, const FMaterialSurfaceParams& Params)
{
	FMaterialSlotGroup* Group = FindGroup(GroupName);
	if (!Group || !Group->Slots.IsValidIndex(SlotIndex))
	{
		return false;
	}
	UMaterialInstanceDynamic* Dynamic = GetOrCreateDynamicMaterial(Group->Slots[SlotIndex]);
	if (!Dynamic)
	{
		return false;
	}
	MaterialSlotPointGenerator::ApplyParams(Dynamic, Params, BaseColorParameter, NormalParameter, ORMParameter);
	return true;
}

int32 AMaterialSlotPointGenerator::ApplyParamsToVid(const FGuid& Vid, const FMaterialSurfaceParams& Params)
{
	int32 Count = 0;
	for (FMaterialSlotEntry* Entry : FindSlotsByVid(Vid))
	{
		if (UMaterialInstanceDynamic* Dynamic = GetOrCreateDynamicMaterial(*Entry))
		{
			MaterialSlotPointGenerator::ApplyParams(Dynamic, Params, BaseColorParameter, NormalParameter, ORMParameter);
			++Count;
		}
	}
	return Count;
}

int32 AMaterialSlotPointGenerator::ApplyParamsToGroup(FName GroupName, const FMaterialSurfaceParams& Params, FName SurfaceType)
{
	FMaterialSlotGroup* Group = FindGroup(GroupName);
	if (!Group)
	{
		UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("%s: group '%s' not found."), *GetName(), *GroupName.ToString());
		return 0;
	}
	int32 Count = 0;
	for (FMaterialSlotEntry& Entry : Group->Slots)
	{
		if (!SurfaceType.IsNone() && Entry.SurfaceType != SurfaceType)
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Dynamic = GetOrCreateDynamicMaterial(Entry))
		{
			MaterialSlotPointGenerator::ApplyParams(Dynamic, Params, BaseColorParameter, NormalParameter, ORMParameter);
			++Count;
		}
	}
	return Count;
}

int32 AMaterialSlotPointGenerator::ResetVid(const FGuid& Vid)
{
	int32 Count = 0;
	for (FMaterialSlotEntry* Entry : FindSlotsByVid(Vid))
	{
		if (UMaterialInstanceDynamic* Dynamic = GetOrCreateDynamicMaterial(*Entry))
		{
			Dynamic->ClearParameterValues();
			++Count;
		}
	}
	return Count;
}

TArray<FMaterialSlotEntry*> AMaterialSlotPointGenerator::FindSlotsByVid(const FGuid& Vid)
{
	TArray<FMaterialSlotEntry*> Found;
	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& Entry : Group.Slots)
		{
			if (Entry.Vid == Vid)
			{
				Found.Add(&Entry);
			}
		}
	}
	return Found;
}

FMaterialSlotEntry* AMaterialSlotPointGenerator::FindSlot(const UPrimitiveComponent* Component, int32 MaterialIndex, FName* OutGroupName)
{
	for (FMaterialSlotGroup& Group : Groups)
	{
		for (FMaterialSlotEntry& Entry : Group.Slots)
		{
			if (Entry.MeshComponent == Component && Entry.MaterialIndex == MaterialIndex)
			{
				if (OutGroupName)
				{
					*OutGroupName = Group.GroupName;
				}
				return &Entry;
			}
		}
	}
	return nullptr;
}

void AMaterialSlotPointGenerator::OnPointInteracted_Implementation(AInteractivePointActor* Point, AActor* InteractingActor)
{
	OnPointInteractedEvent.Broadcast(Point, InteractingActor);
}

FInteractivePointInfo AMaterialSlotPointGenerator::GetPointInfo_Implementation(const AInteractivePointActor* Point, const AActor* Viewer) const
{
	FInteractivePointInfo Info;
	if (!Point)
	{
		return Info;
	}
	Info.Caption = FText::FromName(Point->SlotName.IsNone() ? Point->GroupName : Point->SlotName);
	if (const UMaterialInterface* Material = Point->GetSlotMaterial())
	{
		Info.Detail = FText::FromString(Material->GetName());
	}
	return Info;
}

void AMaterialSlotPointGenerator::RefreshPointsInfo()
{
	for (const FMaterialSlotGroup& Group : Groups)
	{
		if (IsValid(Group.InteractivePoint))
		{
			Group.InteractivePoint->RefreshInfo();
		}
		for (const FMaterialSlotEntry& Entry : Group.Slots)
		{
			if (IsValid(Entry.InteractivePoint))
			{
				Entry.InteractivePoint->RefreshInfo();
			}
		}
	}
}

FName AMaterialSlotPointGenerator::GetGroupNameFromSlot(FName SlotName) const
{
	if (SlotName.IsNone() || ExcludedSlotNames.Contains(SlotName))
	{
		return NAME_None;
	}

	const FString SlotString = SlotName.ToString();

	// The earliest delimiter wins.
	int32 GroupLength = INDEX_NONE;
	for (const FString& Delimiter : GroupDelimiters)
	{
		if (Delimiter.IsEmpty())
		{
			continue;
		}

		const int32 Index = SlotString.Find(Delimiter, ESearchCase::IgnoreCase);
		if (Index > 0 && (GroupLength == INDEX_NONE || Index < GroupLength))
		{
			GroupLength = Index;
		}
	}

	if (GroupLength != INDEX_NONE)
	{
		return FName(*SlotString.Left(GroupLength));
	}

	return bIgnoreSlotsWithoutDelimiter ? NAME_None : SlotName;
}

FMaterialSlotGroup* AMaterialSlotPointGenerator::FindGroup(FName GroupName)
{
	return Groups.FindByPredicate([GroupName](const FMaterialSlotGroup& Group) { return Group.GroupName == GroupName; });
}

const FMaterialSlotGroup* AMaterialSlotPointGenerator::FindGroup(FName GroupName) const
{
	return Groups.FindByPredicate([GroupName](const FMaterialSlotGroup& Group) { return Group.GroupName == GroupName; });
}

bool AMaterialSlotPointGenerator::ComputeSlotFace(const UStaticMeshComponent* MeshComponent, int32 MaterialIndex, FSlotFace& OutFace) const
{
	const UStaticMesh* Mesh = MeshComponent ? MeshComponent->GetStaticMesh() : nullptr;
	if (!Mesh || !Mesh->GetRenderData() || Mesh->GetRenderData()->LODResources.IsEmpty())
	{
		return false;
	}

#if !WITH_EDITOR
	// Cooked builds discard the CPU copy of the buffers unless the mesh asks to keep it.
	if (!Mesh->bAllowCPUAccess)
	{
		return false;
	}
#endif

	const FStaticMeshLODResources& LOD = Mesh->GetRenderData()->LODResources[0];
	const FPositionVertexBuffer& Positions = LOD.VertexBuffers.PositionVertexBuffer;
	const FStaticMeshVertexBuffer& VertexData = LOD.VertexBuffers.StaticMeshVertexBuffer;
	const FIndexArrayView Indices = LOD.IndexBuffer.GetArrayView();

	if (Indices.Num() == 0 || Positions.GetNumVertices() == 0)
	{
		return false;
	}

	const FTransform& ComponentTransform = MeshComponent->GetComponentTransform();
	const double CosTolerance = FMath::Cos(FMath::DegreesToRadians(FaceNormalToleranceDegrees));

	// Coplanar regions of the slot. The biggest one is "the face" the actors will look at.
	struct FFaceBucket
	{
		FVector ReferenceNormal = FVector::ZeroVector;
		FVector PlanePoint = FVector::ZeroVector;
		FVector NormalSum = FVector::ZeroVector;
		FVector CentroidSum = FVector::ZeroVector;
		double Area = 0.0;
		FBox Box = FBox(ForceInit);
	};

	TArray<FFaceBucket> Buckets;

	for (const FStaticMeshSection& Section : LOD.Sections)
	{
		if (Section.MaterialIndex != MaterialIndex)
		{
			continue;
		}

		for (uint32 Triangle = 0; Triangle < Section.NumTriangles; ++Triangle)
		{
			const uint32 Base = Section.FirstIndex + Triangle * 3;
			if (Base + 2 >= static_cast<uint32>(Indices.Num()))
			{
				break;
			}

			const uint32 I0 = Indices[static_cast<int32>(Base)];
			const uint32 I1 = Indices[static_cast<int32>(Base + 1)];
			const uint32 I2 = Indices[static_cast<int32>(Base + 2)];

			const FVector A = ComponentTransform.TransformPosition(FVector(Positions.VertexPosition(I0)));
			const FVector B = ComponentTransform.TransformPosition(FVector(Positions.VertexPosition(I1)));
			const FVector C = ComponentTransform.TransformPosition(FVector(Positions.VertexPosition(I2)));

			FVector Normal = FVector::CrossProduct(B - A, C - A);
			const double DoubleArea = Normal.Size();
			if (DoubleArea <= UE_KINDA_SMALL_NUMBER)
			{
				continue;
			}
			Normal /= DoubleArea;

			// Orient by the authored vertex normals: independent of winding order and negative scale.
			const FVector3f VertexNormalSum = FVector3f(VertexData.VertexTangentZ(I0)) + FVector3f(VertexData.VertexTangentZ(I1)) + FVector3f(VertexData.VertexTangentZ(I2));
			const FVector VertexNormal = ComponentTransform.TransformVectorNoScale(FVector(VertexNormalSum));
			if (FVector::DotProduct(Normal, VertexNormal) < 0.0)
			{
				Normal = -Normal;
			}

			const double Area = DoubleArea * 0.5;
			const FVector Centroid = (A + B + C) / 3.0;

			FFaceBucket* Bucket = Buckets.FindByPredicate([&](const FFaceBucket& Candidate)
				{
					return FVector::DotProduct(Candidate.ReferenceNormal, Normal) >= CosTolerance
						&& FMath::Abs(FVector::DotProduct(Candidate.ReferenceNormal, Centroid - Candidate.PlanePoint)) <= FacePlaneTolerance;
				});

			if (!Bucket)
			{
				Bucket = &Buckets.AddDefaulted_GetRef();
				Bucket->ReferenceNormal = Normal;
				Bucket->PlanePoint = Centroid;
			}

			Bucket->NormalSum += Normal * Area;
			Bucket->CentroidSum += Centroid * Area;
			Bucket->Area += Area;
			Bucket->Box += A;
			Bucket->Box += B;
			Bucket->Box += C;
		}
	}

	const FFaceBucket* Best = nullptr;
	for (const FFaceBucket& Bucket : Buckets)
	{
		if (!Best || Bucket.Area > Best->Area)
		{
			Best = &Bucket;
		}
	}

	if (!Best || Best->Area <= 0.0)
	{
		return false;
	}

	OutFace.Center = Best->CentroidSum / Best->Area;
	OutFace.Normal = Best->NormalSum.GetSafeNormal(UE_SMALL_NUMBER, Best->ReferenceNormal);
	OutFace.Radius = Best->Box.GetExtent().Size();
	OutFace.Area = Best->Area;

	return true;
}

float AMaterialSlotPointGenerator::ComputeCameraDistance(const FSlotFace& Face) const
{
	float Distance = CameraDistance;

	if (bAutoCameraDistance)
	{
		const float FieldOfView = CameraData ? CameraData->FieldOfView : 90.f;
		const float HalfFovTan = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FieldOfView, 5.f, 170.f) * 0.5f));
		Distance = Face.Radius * FramingMargin / HalfFovTan;
	}

	Distance = FMath::Clamp(Distance, MinCameraDistance, FMath::Max(MinCameraDistance, MaxCameraDistance));

	if (bClampCameraWithTrace)
	{
		if (const UWorld* World = GetWorld())
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MaterialSlotCameraTrace), true, this);

			const FVector Start = Face.Center + Face.Normal * 2.f;
			const FVector End = Face.Center + Face.Normal * Distance;

			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
			{
				Distance = FMath::Max(2.f + Hit.Distance - CameraWallPadding, 10.f);
			}
		}
	}

	return Distance;
}

FActorSpawnParameters AMaterialSlotPointGenerator::MakeSpawnParameters() const
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.OverrideLevel = GetLevel();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags |= RF_Transactional;
	return SpawnParams;
}

void AMaterialSlotPointGenerator::PlaceInGroupFolder(AActor* Actor, FName GroupName, const FString& Label) const
{
#if WITH_EDITOR
	if (Actor)
	{
		Actor->SetActorLabel(Label);
		Actor->SetFolderPath(FName(*FString::Printf(TEXT("%s/%s"), *GetActorLabel(), *GroupName.ToString())));
	}
#endif
}

ADynamicCameraAnchorActor* AMaterialSlotPointGenerator::SpawnCameraAnchor(FName GroupName, const FString& Label, const FSlotFace& Face)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// In front of the face, looking at it.
	const FVector CameraLocation = Face.Center + Face.Normal * ComputeCameraDistance(Face);
	const FRotator CameraRotation = (-Face.Normal).Rotation();

	UClass* AnchorClass = CameraAnchorClass ? CameraAnchorClass.Get() : ADynamicCameraAnchorActor::StaticClass();
	ADynamicCameraAnchorActor* Anchor = World->SpawnActor<ADynamicCameraAnchorActor>(AnchorClass, CameraLocation, CameraRotation, MakeSpawnParameters());
	if (!Anchor)
	{
		return nullptr;
	}

	if (Anchor->CameraAnchor)
	{
		// Works whether the anchor component is the root or not.
		Anchor->CameraAnchor->SetWorldLocationAndRotation(CameraLocation, CameraRotation);
		Anchor->CameraAnchor->CameraData = CameraData;
		Anchor->CameraAnchor->AnchorName = FText::FromString(Label);
	}

	PlaceInGroupFolder(Anchor, GroupName, FString::Printf(TEXT("CAM_%s"), *Label));
	return Anchor;
}

AInteractivePointActor* AMaterialSlotPointGenerator::SpawnInteractivePoint(FName GroupName, const FString& Label, const FSlotFace& Face)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// Just off the surface, facing out of it.
	const FVector PointLocation = Face.Center + Face.Normal * PointSurfaceOffset;
	const FRotator PointRotation = Face.Normal.Rotation();

	UClass* PointClass = InteractivePointClass ? InteractivePointClass.Get() : AInteractivePointActor::StaticClass();
	AInteractivePointActor* Point = World->SpawnActor<AInteractivePointActor>(PointClass, PointLocation, PointRotation, MakeSpawnParameters());

	PlaceInGroupFolder(Point, GroupName, FString::Printf(TEXT("IP_%s"), *Label));
	return Point;
}

//bool AMaterialSlotPointGenerator::IsValidVid(const FString& InVid)
//{
//	if (InVid.Len() < 1 || InVid.Len() > 128)
//	{
//		return false;
//	}
//
//	for (const TCHAR Char : InVid)
//	{
//		if (!FChar::IsAlnum(Char) || Char > 127)
//		{
//			if (Char != TEXT('.') && Char != TEXT('_') && Char != TEXT(':') && Char != TEXT('-'))
//			{
//				return false;
//			}
//		}
//	}
//	return true;
//}

//void AMaterialSlotPointGenerator::AutoFillVids()
//{
//	Modify();
//
//	TSet<FString> Used;
//	for (const FMaterialSlotGroup& Group : Groups)
//	{
//		for (const FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (!Entry.Vid.IsEmpty())
//			{
//				Used.Add(Entry.Vid);
//			}
//		}
//	}
//
//	int32 NumFilled = 0;
//	for (FMaterialSlotGroup& Group : Groups)
//	{
//		for (FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (!Entry.Vid.IsEmpty())
//			{
//				continue;
//			}
//
//			// Slot name with the characters a Vid can't have replaced by '_'.
//			FString Base = Entry.SlotName.ToString();
//			for (TCHAR& Char : Base)
//			{
//				const bool bAllowed = (FChar::IsAlnum(Char) && Char <= 127) || Char == TEXT('.') || Char == TEXT('_') || Char == TEXT(':') || Char == TEXT('-');
//				if (!bAllowed)
//				{
//					Char = TEXT('_');
//				}
//			}
//			Base = Base.Left(120);
//			if (Base.IsEmpty())
//			{
//				Base = TEXT("Slot");
//			}
//
//			FString Candidate = Base;
//			for (int32 Suffix = 2; Used.Contains(Candidate); ++Suffix)
//			{
//				Candidate = FString::Printf(TEXT("%s_%d"), *Base, Suffix);
//			}
//
//			Entry.Vid = Candidate;
//			Used.Add(Candidate);
//			++NumFilled;
//		}
//	}
//
//	UE_LOG(LogMaterialSlotGenerator, Log, TEXT("%s: %d Vids filled."), *GetName(), NumFilled);
//	ValidateVids();
//}

//void AMaterialSlotPointGenerator::ValidateVids() const
//{
//	TMap<FString, int32> Count;
//	int32 NumEmpty = 0;
//	int32 NumInvalid = 0;
//
//	for (const FMaterialSlotGroup& Group : Groups)
//	{
//		for (const FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (Entry.Vid.IsEmpty())
//			{
//				++NumEmpty;
//				continue;
//			}
//			if (!IsValidVid(Entry.Vid))
//			{
//				++NumInvalid;
//				UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("%s: invalid Vid '%s' on slot '%s'."), *GetName(), *Entry.Vid, *Entry.SlotName.ToString());
//			}
//			Count.FindOrAdd(Entry.Vid)++;
//		}
//	}
//
//	int32 NumDuplicated = 0;
//	for (const TPair<FString, int32>& Pair : Count)
//	{
//		if (Pair.Value > 1)
//		{
//			++NumDuplicated;
//			UE_LOG(LogMaterialSlotGenerator, Warning, TEXT("%s: Vid '%s' is used by %d slots."), *GetName(), *Pair.Key, Pair.Value);
//		}
//	}
//
//	UE_LOG(LogMaterialSlotGenerator, Log, TEXT("%s: Vids -> %d set, %d empty, %d invalid, %d duplicated."), *GetName(), Count.Num(), NumEmpty, NumInvalid, NumDuplicated);
//}

//bool AMaterialSlotPointGenerator::FindSlotByVid(const FString& InVid, FMaterialSlotEntry& OutEntry, FName& OutGroupName) const
//{
//	if (InVid.IsEmpty())
//	{
//		return false;
//	}
//
//	for (const FMaterialSlotGroup& Group : Groups)
//	{
//		for (const FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (Entry.Vid.Equals(InVid, ESearchCase::CaseSensitive))
//			{
//				OutEntry = Entry;
//				OutGroupName = Group.GroupName;
//				return true;
//			}
//		}
//	}
//	return false;
//}

//FString AMaterialSlotPointGenerator::GetVidForSlot(const UStaticMeshComponent* MeshComponent, int32 MaterialIndex) const
//{
//	for (const FMaterialSlotGroup& Group : Groups)
//	{
//		for (const FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (Entry.MeshComponent == MeshComponent && Entry.MaterialIndex == MaterialIndex)
//			{
//				return Entry.Vid;
//			}
//		}
//	}
//	return FString();
//}

//TArray<FString> AMaterialSlotPointGenerator::GetAllVids() const
//{
//	TArray<FString> Vids;
//	for (const FMaterialSlotGroup& Group : Groups)
//	{
//		for (const FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (!Entry.Vid.IsEmpty())
//			{
//				Vids.AddUnique(Entry.Vid);
//			}
//		}
//	}
//	return Vids;
//}

//bool AMaterialSlotPointGenerator::SetVidMaterial(const FString& InVid, UMaterialInterface* NewMaterial)
//{
//	bool bFound = false;
//	for (const FMaterialSlotGroup& Group : Groups)
//	{
//		for (const FMaterialSlotEntry& Entry : Group.Slots)
//		{
//			if (!InVid.IsEmpty() && Entry.Vid.Equals(InVid, ESearchCase::CaseSensitive))
//			{
//				SetSlotMaterial(Entry.MeshComponent, Entry.MaterialIndex, NewMaterial);
//				bFound = true;
//			}
//		}
//	}
//	return bFound;
//}
