#include "World/DPBusStop.h"
#include "Core/DPProgressSubsystem.h"

#include "DannyPhantom.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Companions/DPCompanionComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionActors.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

ADPBusStop::ADPBusStop()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SignPole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignPole"));
	SignPole->SetupAttachment(Root);
	SignPole->SetStaticMesh(CylinderMesh.Object);
	SignPole->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	SignPole->SetRelativeScale3D(FVector(0.08f, 0.08f, 2.6f));

	SignPlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignPlate"));
	SignPlate->SetupAttachment(Root);
	SignPlate->SetStaticMesh(CubeMesh.Object);
	SignPlate->SetRelativeLocation(FVector(0.f, 0.f, 240.f));
	SignPlate->SetRelativeScale3D(FVector(0.7f, 0.06f, 0.55f));
	SignPlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SignText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SignText"));
	SignText->SetupAttachment(Root);
	SignText->SetRelativeLocation(FVector(0.f, -4.f, 240.f));
	SignText->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	SignText->SetText(FText::FromString(TEXT("BUS<br>STOP")));
	SignText->SetHorizontalAlignment(EHTA_Center);
	SignText->SetVerticalAlignment(EVRTA_TextCenter);
	SignText->SetWorldSize(22.f);
	SignText->SetTextRenderColor(FColor(20, 20, 20));

	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("BusStop");
	Interactable->PromptText = NSLOCTEXT("DP", "BusPrompt", "Wait for the bus");
	Interactable->InteractRadius = 300.f;

	BusRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BusRoot"));
	BusRoot->SetupAttachment(Root);
	BusRoot->SetRelativeLocation(BusStopOffset);

	BusBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BusBody"));
	BusBody->SetupAttachment(BusRoot);
	BusBody->SetStaticMesh(CubeMesh.Object);
	BusBody->SetRelativeLocation(FVector(0.f, 0.f, 185.f));
	BusBody->SetRelativeScale3D(FVector(10.f, 2.5f, 2.8f));

	BusWindows = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BusWindows"));
	BusWindows->SetupAttachment(BusRoot);
	BusWindows->SetStaticMesh(CubeMesh.Object);
	BusWindows->SetRelativeLocation(FVector(0.f, 0.f, 245.f));
	BusWindows->SetRelativeScale3D(FVector(9.3f, 2.54f, 0.8f));

	BusWheelsFront = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BusWheelsFront"));
	BusWheelsFront->SetupAttachment(BusRoot);
	BusWheelsFront->SetStaticMesh(CylinderMesh.Object);
	BusWheelsFront->SetRelativeLocation(FVector(320.f, 0.f, 48.f));
	BusWheelsFront->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
	BusWheelsFront->SetRelativeScale3D(FVector(0.95f, 0.95f, 2.62f));

	BusWheelsRear = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BusWheelsRear"));
	BusWheelsRear->SetupAttachment(BusRoot);
	BusWheelsRear->SetStaticMesh(CylinderMesh.Object);
	BusWheelsRear->SetRelativeLocation(FVector(-320.f, 0.f, 48.f));
	BusWheelsRear->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
	BusWheelsRear->SetRelativeScale3D(FVector(0.95f, 0.95f, 2.62f));

	for (UStaticMeshComponent* Part : { BusBody.Get(), BusWindows.Get(), BusWheelsFront.Get(), BusWheelsRear.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetRelativeLocation(FVector(-650.f, 700.f, 230.f));
	Camera->SetRelativeRotation(FRotator(-6.f, -52.f, 0.f));
}

void ADPBusStop::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPBusStop::HandleInteracted);
	BusRoot->SetRelativeLocation(BusStopOffset - FVector(DriveDistance, 0.f, 0.f));
	BusRoot->SetHiddenInGame(true, true);
	if (ExitZone)
	{
		// the bus replaces walking into the zone
		ExitZone->SetActorEnableCollision(false);
		ExitZone->SetActorHiddenInGame(true);
	}
}

void ADPBusStop::HandleInteracted(AActor* Interactor)
{
	if (Phase != 0)
	{
		return;
	}
	// people are scared of ghosts (for now): no ride for Danny Phantom
	{
		const FBoolProperty* Ghost = Interactor ? FindFProperty<FBoolProperty>(Interactor->GetClass(), TEXT("GoneGhost?")) : nullptr;
		const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		const bool bWelcome = GhostsWelcomeFlag.IsNone() || (Progress && Progress->HasStoryFlag(GhostsWelcomeFlag));
		if (Ghost && Ghost->GetPropertyValue_InContainer(Interactor) && !bWelcome)
		{
			if (UGameInstance* GI = GetGameInstance())
			{
				UDPDialogueSubsystem* Dialogue = GI->GetSubsystem<UDPDialogueSubsystem>();
				if (Dialogue && !NoGhostsDialogue.IsNone() && !Dialogue->IsPlaying())
				{
					Dialogue->PlayDialogue(NoGhostsDialogue);
				}
			}
			return;
		}
	}
	if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		FDPObjective Objective;
		if (Missions->IsMissionActive() && Missions->GetCurrentObjective(Objective))
		{
			const bool bWantsBus = Objective.Type == EDPObjectiveType::Interact && Objective.TargetTag == Interactable->InteractTag;
			// Is the thing the mission wants in this map at all? If it is somewhere else, the bus is how to get there.
			bool bTargetIsHere = true;
			if (Objective.Type == EDPObjectiveType::ReachArea || Objective.Type == EDPObjectiveType::Interact || Objective.Type == EDPObjectiveType::DefeatGhosts)
			{
				bTargetIsHere = false;
				for (TActorIterator<AActor> It(GetWorld()); It && !bTargetIsHere; ++It)
				{
					if (const ADPObjectiveTrigger* Trigger = Cast<ADPObjectiveTrigger>(*It)) { bTargetIsHere = Trigger->ObjectiveTag == Objective.TargetTag; }
					else if (const ADPGhostWave* Wave = Cast<ADPGhostWave>(*It)) { bTargetIsHere = Wave->WaveTag == Objective.TargetTag; }
					else
					{
						TInlineComponentArray<UDPInteractableComponent*> Parts(*It);
						for (const UDPInteractableComponent* Part : Parts)
						{
							if (Part->InteractTag == Objective.TargetTag) { bTargetIsHere = true; }
						}
					}
				}
			}
			if (!bWantsBus && Objective.Type != EDPObjectiveType::ReachMap && bTargetIsHere)
			{
				// the mission still needs the player in this map
				if (!NotYetDialogue.IsNone())
				{
					if (UGameInstance* GI = GetGameInstance())
					{
						if (UDPDialogueSubsystem* Dialogue = GI->GetSubsystem<UDPDialogueSubsystem>())
						{
							Dialogue->PlayDialogue(NotYetDialogue);
						}
					}
				}
				return;
			}
		}
	}
	CallBus(Interactor);
}

void ADPBusStop::CallBus(AActor* Interactor)
{
	if (Phase != 0)
	{
		return;
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC)
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->DisableInput(PC);
			Rider = Pawn;
		}
		PC->SetViewTargetWithBlend(this, 0.75f);
	}
	Interactable->Deactivate();
	BusRoot->SetRelativeLocation(BusStopOffset - FVector(DriveDistance, 0.f, 0.f));
	BusRoot->SetHiddenInGame(false, true);
	Phase = 1;
	PhaseTime = 0.f;
	bFadeStarted = false;
	SetActorTickEnabled(true);
	UE_LOG(LogDannyPhantom, Log, TEXT("Bus stop: bus called at %s"), *GetName());
}

void ADPBusStop::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PhaseTime += DeltaSeconds;
	const FVector Drive(DriveDistance, 0.f, 0.f);
	if (Phase == 1)
	{
		const float A = FMath::Clamp(PhaseTime / ArriveSeconds, 0.f, 1.f);
		const float Eased = 1.f - FMath::Square(1.f - A);   // slows into the stop
		BusRoot->SetRelativeLocation(BusStopOffset - Drive * (1.f - Eased));
		if (A >= 1.f)
		{
			HideRiders();
			Phase = 2;
			PhaseTime = 0.f;
		}
	}
	else if (Phase == 2)
	{
		if (PhaseTime >= BoardSeconds)
		{
			Phase = 3;
			PhaseTime = 0.f;
		}
	}
	else if (Phase == 3)
	{
		const float A = FMath::Clamp(PhaseTime / LeaveSeconds, 0.f, 1.f);
		BusRoot->SetRelativeLocation(BusStopOffset + Drive * FMath::Square(A));   // pulls away
		if (!bFadeStarted && PhaseTime >= LeaveSeconds - FadeSeconds)
		{
			bFadeStarted = true;
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				if (PC->PlayerCameraManager)
				{
					PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, true, true);
				}
			}
		}
		if (A >= 1.f)
		{
			Phase = 4;
			SetActorTickEnabled(false);
			Travel();
		}
	}
}

void ADPBusStop::HideRiders()
{
	UWorld* World = GetWorld();
	if (APawn* Pawn = Rider.Get())
	{
		Pawn->SetActorHiddenInGame(true);
		Pawn->SetActorEnableCollision(false);
	}
	if (!World)
	{
		return;
	}
	// friends walking with Danny get on too
	for (TActorIterator<ADPStoryNPC> It(World); It; ++It)
	{
		if (It->IsFollowingPlayer())
		{
			It->SetActorHiddenInGame(true);
		}
	}
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		if (*It != Rider.Get() && It->FindComponentByClass<UDPCompanionComponent>()
			&& FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) < FMath::Square(1500.f))
		{
			It->SetActorHiddenInGame(true);
		}
	}
}

void ADPBusStop::Travel()
{
	FName Level = LevelName;
	UGameInstance* GI = GetGameInstance();
	if (AActor* Zone = ExitZone.Get())
	{
		if (const FNameProperty* NameProp = FindFProperty<FNameProperty>(Zone->GetClass(), TEXT("LevelName")))
		{
			const FName Value = NameProp->GetPropertyValue_InContainer(Zone);
			if (!Value.IsNone())
			{
				Level = Value;
			}
		}
		else if (const FStrProperty* StrProp = FindFProperty<FStrProperty>(Zone->GetClass(), TEXT("LevelName")))
		{
			const FString Value = StrProp->GetPropertyValue_InContainer(Zone);
			if (!Value.IsEmpty())
			{
				Level = FName(*Value);
			}
		}
		// same as the zone does: tell the game instance where the player arrives in the next map
		const FProperty* Src = Zone->GetClass()->FindPropertyByName(TEXT("Location"));
		const FProperty* Dst = GI ? GI->GetClass()->FindPropertyByName(TEXT("Location")) : nullptr;
		if (Src && Dst && Src->SameType(Dst))
		{
			Dst->CopyCompleteValue(Dst->ContainerPtrToValuePtr<void>(GI), Src->ContainerPtrToValuePtr<void>(Zone));
		}
		else
		{
			UE_LOG(LogDannyPhantom, Warning, TEXT("Bus stop: could not copy the arrival Location from %s"), *Zone->GetName());
		}
	}
	else if (GI && !ArrivalLocation.IsEmpty())
	{
		if (FProperty* Dst = GI->GetClass()->FindPropertyByName(TEXT("Location")))
		{
			Dst->ImportText_Direct(*ArrivalLocation, Dst->ContainerPtrToValuePtr<void>(GI), GI, PPF_None);
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Bus stop: opening %s"), *Level.ToString());
	if (!Level.IsNone())
	{
		UGameplayStatics::OpenLevel(this, Level);
	}
}
