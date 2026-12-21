#include "TechvizPlayerController.h"

#include "Components/WidgetComponent.h"
#include "DynamicCameraAnchorActor.h"
#include "DynamicCameraAnchorComponent.h"
#include "DynamicCameraSubsystem.h"
#include "EngineUtils.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "InputConfig.h"
#include "InputSystemComponent.h"
#include "TechvizAnchorButton.h"

DEFINE_LOG_CATEGORY_STATIC(LogTechvizController, Log, All);

ATechvizPlayerController::ATechvizPlayerController()
{
	InputSystem = CreateDefaultSubobject<UInputSystemComponent>(TEXT("InputSystem"));
	InputConfigs.Add(TSoftObjectPtr<UInputConfig>(FSoftObjectPath(TEXT("/TechvizFramework/Data/Inputs/InputConfig_Interaction.InputConfig_Interaction"))));
	// Drag to look / move / zoom for the dynamic camera (room cameras, map view; first person turns the controller).
	InputConfigs.Add(TSoftObjectPtr<UInputConfig>(FSoftObjectPath(TEXT("/TechvizFramework/Data/Inputs/InputConfig_MovementDynamicCamera.InputConfig_MovementDynamicCamera"))));
	RoomButtonClass = UTechvizAnchorButton::StaticClass();
}

void ATechvizPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}
	if (bDisableTabNavigation && FSlateApplication::IsInitialized())
	{
		PreviousNavigationConfig = FSlateApplication::Get().GetNavigationConfig();
		TSharedRef<FNavigationConfig> Config = MakeShared<FNavigationConfig>();
		Config->bTabNavigation = false;
		FSlateApplication::Get().SetNavigationConfig(Config);
	}
	ApplyInputConfigs();
	SetCursorMode(false);
	SetRoomButtonsVisible(false); // only the map view shows them
}

void ATechvizPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PreviousNavigationConfig.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetNavigationConfig(PreviousNavigationConfig.ToSharedRef());
		PreviousNavigationConfig.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ATechvizPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (HasActorBegunPlay() && IsLocalController())
	{
		ApplyInputConfigs();
		if (!bMapView)
		{
			ActivatePawnCamera();
		}
	}
}

void ATechvizPlayerController::ApplyInputConfigs()
{
	// The input responses get the pawn when they are created: wait for it.
	if (bInputConfigsApplied || !InputSystem || !GetPawn())
	{
		return;
	}
	bInputConfigsApplied = true;
	for (const TSoftObjectPtr<UInputConfig>& Soft : InputConfigs)
	{
		if (UInputConfig* Config = Soft.LoadSynchronous())
		{
			InputSystem->AddedInputConfig(Config);
			UE_LOG(LogTechvizController, Log, TEXT("Input config %s added."), *Config->GetName());
			AppliedInputConfigs.Add(Config);
		}
		else if (!Soft.IsNull())
		{
			UE_LOG(LogTechvizController, Warning, TEXT("Input config %s not found."), *Soft.ToString());
		}
	}
	ActivatePawnCamera();
}

// =====================================================================================================================
// Cursor
// =====================================================================================================================

void ATechvizPlayerController::SetCursorMode(bool bShowCursor)
{
	bCursorMode = bShowCursor;
	if (bDragToLook)
	{
		// Same input mode in both states: Game and UI captures the mouse only while a button is held, and the viewport
		// turns mouse moves into look input only while it has the capture, so the camera turns only when dragging.
		ApplyDragToLookInputMode();
		OnCursorModeChanged.Broadcast(bShowCursor);
		return;
	}
	SetShowMouseCursor(bShowCursor);
	if (bShowCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		if (!bIgnoringLook)
		{
			SetIgnoreLookInput(true);
			bIgnoringLook = true;
		}
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		if (bIgnoringLook)
		{
			ResetIgnoreLookInput();
			bIgnoringLook = false;
		}
	}
	OnCursorModeChanged.Broadcast(bShowCursor);
}

void ATechvizPlayerController::ApplyDragToLookInputMode()
{
	SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	if (bIgnoringLook)
	{
		ResetIgnoreLookInput();
		bIgnoringLook = false;
	}
}

// =====================================================================================================================
// Camera / map view
// =====================================================================================================================

bool ATechvizPlayerController::ActivatePawnCamera()
{
	UDynamicCameraSubsystem* Cameras = UDynamicCameraSubsystem::Get(this);
	UDynamicCameraAnchorComponent* Anchor = GetPawn() ? GetPawn()->FindComponentByClass<UDynamicCameraAnchorComponent>() : nullptr;
	if (!Cameras || !Anchor)
	{
		return false;
	}
	return Cameras->GetActiveAnchor() == Anchor || Cameras->SwitchToAnchor(Anchor);
}

ADynamicCameraAnchorActor* ATechvizPlayerController::FindTopDownAnchor() const
{
	for (TActorIterator<ADynamicCameraAnchorActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TopDownAnchorTag))
		{
			return *It;
		}
	}
	return nullptr;
}

TArray<ADynamicCameraAnchorActor*> ATechvizPlayerController::GetRoomAnchors() const
{
	TArray<ADynamicCameraAnchorActor*> Anchors;
	for (TActorIterator<ADynamicCameraAnchorActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(TopDownAnchorTag) && It->CameraAnchor && It->CameraAnchor->GetCameraData())
		{
			Anchors.Add(*It);
		}
	}
	Anchors.Sort([this](const ADynamicCameraAnchorActor& A, const ADynamicCameraAnchorActor& B)
	{
		return GetRoomLabel(&A).ToString() < GetRoomLabel(&B).ToString();
	});
	return Anchors;
}

FText ATechvizPlayerController::GetRoomLabel_Implementation(const ADynamicCameraAnchorActor* Anchor) const
{
	if (!Anchor)
	{
		return FText::GetEmpty();
	}
	FString Name = Anchor->CameraAnchor ? Anchor->CameraAnchor->AnchorName.ToString() : FString();
	if (Name.IsEmpty())
	{
#if WITH_EDITOR
		Name = Anchor->GetActorLabel();
#else
		Name = Anchor->GetName();
#endif
	}
	Name.RemoveFromStart(TEXT("CAM_"));
	return FText::FromString(Name.Replace(TEXT("_"), TEXT(" ")));
}

void ATechvizPlayerController::ToggleMapView()
{
	if (bMapView)
	{
		ExitMapView();
	}
	else
	{
		EnterMapView();
	}
}

bool ATechvizPlayerController::EnterMapView()
{
	if (bMapView)
	{
		return true;
	}
	UDynamicCameraSubsystem* Cameras = UDynamicCameraSubsystem::Get(this);
	ADynamicCameraAnchorActor* TopDown = FindTopDownAnchor();
	if (!Cameras || !TopDown || !TopDown->CameraAnchor || !Cameras->SwitchToAnchor(TopDown->CameraAnchor))
	{
		UE_LOG(LogTechvizController, Warning, TEXT("Map view: no camera anchor tagged '%s' (with Camera Data) in the level."), *TopDownAnchorTag.ToString());
		return false;
	}
	bMapView = true;
	bCursorModeBeforeMap = bCursorMode;
	SetIgnoreMoveInput(true);
	SetCursorMode(true);
	SetRoomButtonsVisible(true);
	OnMapViewChanged.Broadcast(true);
	return true;
}

void ATechvizPlayerController::ExitMapView()
{
	if (!bMapView)
	{
		return;
	}
	bMapView = false;
	SetRoomButtonsVisible(false);
	ResetIgnoreMoveInput();
	ActivatePawnCamera();
	SetCursorMode(bCursorModeBeforeMap);
	OnRoomAnchorChanged.Broadcast(nullptr);
	OnMapViewChanged.Broadcast(false);
}

bool ATechvizPlayerController::SwitchToRoomAnchor(UDynamicCameraAnchorComponent* Anchor)
{
	UDynamicCameraSubsystem* Cameras = UDynamicCameraSubsystem::Get(this);
	if (!Cameras || !Anchor || (!bMapView && !EnterMapView()))
	{
		return false;
	}
	if (!Cameras->SwitchToAnchor(Anchor))
	{
		return false;
	}
	OnRoomAnchorChanged.Broadcast(Anchor);
	return true;
}

UWidgetComponent* ATechvizPlayerController::EnsureRoomButton(ADynamicCameraAnchorActor* Anchor)
{
	if (TObjectPtr<UWidgetComponent>* Found = RoomButtons.Find(Anchor))
	{
		return *Found;
	}
	// Reuse the anchor's own widget component (InterativeCameraAnchor has one), else add one.
	UWidgetComponent* Component = Anchor->FindComponentByClass<UWidgetComponent>();
	if (!Component)
	{
		Component = NewObject<UWidgetComponent>(Anchor, TEXT("RoomButton"));
		Component->SetupAttachment(Anchor->GetRootComponent());
		Component->RegisterComponent();
	}
	Component->SetWidgetSpace(EWidgetSpace::Screen);
	Component->SetDrawAtDesiredSize(true);
	Component->SetPivot(FVector2D(0.5f, 0.5f));
	if (UTechvizAnchorButton* Button = CreateWidget<UTechvizAnchorButton>(this, RoomButtonClass ? *RoomButtonClass : UTechvizAnchorButton::StaticClass()))
	{
		Button->Setup(this, Anchor->CameraAnchor, GetRoomLabel(Anchor));
		Component->SetWidget(Button);
	}
	RoomButtons.Add(Anchor, Component);
	return Component;
}

void ATechvizPlayerController::SetRoomButtonsVisible(bool bVisible)
{
	for (ADynamicCameraAnchorActor* Anchor : GetRoomAnchors())
	{
		if (UWidgetComponent* Component = EnsureRoomButton(Anchor))
		{
			Component->SetVisibility(bVisible);
			Component->SetHiddenInGame(!bVisible);
		}
	}
}
