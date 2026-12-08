#include "Missions/DPMissionActors.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMathLibrary.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"
#include "Misc/OutputDeviceNull.h"
#include "Components/SceneComponent.h"
#include "HAL/IConsoleManager.h"
#include "AIController.h"
#include "Animation/AnimationAsset.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"

namespace
{
	bool IsPlayer(const AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn && Pawn->IsPlayerControlled();
	}
}

// ---- Objective trigger ------------------------------------------------------------

ADPObjectiveTrigger::ADPObjectiveTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(200.f, 200.f, 150.f));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->ShapeColor = FColor(255, 200, 40);
	RootComponent = Box;
	SetActorHiddenInGame(true);
}

void ADPObjectiveTrigger::BeginPlay()
{
	Super::BeginPlay();
	Box->OnComponentBeginOverlap.AddDynamic(this, &ADPObjectiveTrigger::HandleOverlap);
}

void ADPObjectiveTrigger::HandleOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (IsPlayer(OtherActor))
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ReportObjectiveEvent(EDPObjectiveType::ReachArea, ObjectiveTag, 1);
		}
	}
}

// ---- Story NPC ----------------------------------------------------------------------

ADPStoryNPC::ADPStoryNPC()
{
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = AAIController::StaticClass();
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = 300.f;
}

void ADPStoryNPC::BeginPlay()
{
	Super::BeginPlay();
	if (IdleAnimation && !GetMesh()->GetAnimClass())
	{
		CurrentLoop = IdleAnimation;
		GetMesh()->PlayAnimation(IdleAnimation, true);
	}
	if (OnlyDuringMissions.Num() > 0)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->OnMissionStarted.AddDynamic(this, &ADPStoryNPC::RefreshVisibility);
			Missions->OnMissionCompleted.AddDynamic(this, &ADPStoryNPC::RefreshVisibility);
		}
		RefreshVisibility();
	}
}

void ADPStoryNPC::PlayLoop(UAnimationAsset* Anim)
{
	if (Anim && Anim != CurrentLoop && !GetMesh()->GetAnimClass())
	{
		CurrentLoop = Anim;
		GetMesh()->PlayAnimation(Anim, true);
	}
}

void ADPStoryNPC::ApplyCompanionDefaults(EDPCompanion InCompanion)
{
	struct FDefaults { const TCHAR* Mesh; const TCHAR* Idle; const TCHAR* Walk; const TCHAR* Run; float Scale; float Z; };
	static const FDefaults Sam = { TEXT("/Game/Characters/Sam/Basic/SamManson.SamManson"), TEXT("/Game/Characters/Sam/Basic/Animations/Neutral_Idle.Neutral_Idle"),
		TEXT("/Game/Characters/Sam/Basic/Animations/Walking.Walking"), TEXT("/Game/Characters/Sam/Basic/Animations/Slow_Run.Slow_Run"), 0.012f, -84.31f };
	static const FDefaults Tucker = { TEXT("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1.TuckerFoley1"), TEXT("/Game/Characters/Tucker/TuckerFoley/Animations/Idle.Idle"),
		TEXT("/Game/Characters/Tucker/TuckerFoley/Animations/Walking_While_Texting.Walking_While_Texting"), TEXT("/Game/Characters/Tucker/TuckerFoley/Animations/Run_Forward.Run_Forward"), 0.012f, -82.69f };
	const FDefaults* D = InCompanion == EDPCompanion::Sam ? &Sam : InCompanion == EDPCompanion::Tucker ? &Tucker : nullptr;
	Companion = InCompanion;
	if (!D)
	{
		return;
	}
	if (USkeletalMesh* NewMesh = LoadObject<USkeletalMesh>(nullptr, D->Mesh))
	{
		GetMesh()->SetSkeletalMeshAsset(NewMesh);
	}
	GetMesh()->SetRelativeScale3D(FVector(D->Scale));
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, D->Z));
	IdleAnimation = LoadObject<UAnimationAsset>(nullptr, D->Idle);
	WalkAnimation = LoadObject<UAnimationAsset>(nullptr, D->Walk);
	RunAnimation = LoadObject<UAnimationAsset>(nullptr, D->Run);
	CurrentLoop = nullptr;
	PlayLoop(IdleAnimation);
}

void ADPStoryNPC::SetFollowPlayer(bool bFollow, float SideOffset)
{
	bFollowing = bFollow;
	FollowSide = SideOffset;
	bNavFailed = false;
	RepathTimer = 0.f;
	if (bFollow && !GetController())
	{
		SpawnDefaultController();
	}
	if (!bFollow)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->StopMovement();
		}
		CurrentLoop = nullptr;
		PlayLoop(IdleAnimation);
	}
	SetActorTickEnabled(bFollow);
}

void ADPStoryNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bFollowing)
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || IsHidden())
	{
		return;
	}
	const FVector Me = GetActorLocation();
	const FVector P = Player->GetActorLocation();
	const FVector Goal = P - Player->GetActorForwardVector() * 170.f + Player->GetActorRightVector() * FollowSide;   // a step behind Danny
	const float ToPlayer = FVector::Dist2D(Me, P);
	AAIController* AI = Cast<AAIController>(GetController());

	if (ToPlayer > 3500.f)
	{
		// fell far behind (or the player flew off): catch up behind them
		TeleportTo(FVector(Goal.X, Goal.Y, P.Z), Player->GetActorRotation(), false, true);
		if (AI) { AI->StopMovement(); }
	}
	else if (FVector::Dist2D(Me, Goal) > 70.f)
	{
		// keep pace with Danny, and hurry when out of position
		const float ToGoal = FVector::Dist2D(Me, Goal);
		const float PlayerSpeed = Player->GetVelocity().Size2D();
		GetCharacterMovement()->MaxWalkSpeed = ToGoal > 450.f ? 650.f : FMath::Clamp(PlayerSpeed * 1.15f + ToGoal * 0.6f, 200.f, 650.f);
		RepathTimer -= DeltaSeconds;
		if (AI && !bNavFailed && RepathTimer <= 0.f)
		{
			RepathTimer = 0.3f;
			RepathTimer = 0.15f;
			bNavFailed = AI->MoveToLocation(Goal, 30.f, false, true, true, true) == EPathFollowingRequestResult::Failed;
		}
		if (bNavFailed)
		{
			AddMovementInput((Goal - Me).GetSafeNormal2D());
			RepathTimer -= DeltaSeconds;
			if (RepathTimer < -2.f) { bNavFailed = false; RepathTimer = 0.f; }   // try the navmesh again now and then
		}
	}
	else if (AI)
	{
		AI->StopMovement();
	}

	const float Speed = GetVelocity().Size2D();
	PlayLoop(Speed > 420.f && RunAnimation ? RunAnimation.Get() : (Speed > 25.f && WalkAnimation ? WalkAnimation.Get() : IdleAnimation.Get()));
}

void ADPStoryNPC::RefreshVisibility(UDPMissionData*)
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const bool bShow = Active && OnlyDuringMissions.Contains(Active->MissionId);
	SetActorHiddenInGame(!bShow);
	SetActorEnableCollision(bShow);
}

// ---- Ghost wave ---------------------------------------------------------------------

ADPGhostWave::ADPGhostWave()
{
	PrimaryActorTick.bCanEverTick = false;
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(800.f, 800.f, 300.f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->ShapeColor = FColor(255, 80, 80);
	RootComponent = Area;
}

void ADPGhostWave::BeginPlay()
{
	Super::BeginPlay();
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPGhostWave::HandleObjectiveChanged);
		HandleObjectiveChanged(Missions->GetObjectiveIndex());
	}
}

void ADPGhostWave::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPGhostWave::HandleObjectiveChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPGhostWave::HandleObjectiveChanged(int32)
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!bSpawned && Missions && Missions->IsCurrentObjective(EDPObjectiveType::DefeatGhosts, WaveTag))
	{
		SpawnWave();
	}
}

void ADPGhostWave::SpawnWave()
{
	UWorld* World = GetWorld();
	if (!World || !GhostClass || bSpawned)
	{
		return;
	}
	bSpawned = true;
	for (int32 i = 0, Attempts = 0; i < GhostCount && Attempts < GhostCount * 4; ++Attempts)
	{
		const FVector Point = UKismetMathLibrary::RandomPointInBoundingBox(Area->GetComponentLocation(), Area->GetScaledBoxExtent());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		if (APawn* Ghost = World->SpawnActor<APawn>(GhostClass, Point, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params))
		{
			if (!Ghost->GetController())
			{
				Ghost->SpawnDefaultController();
			}
			Ghost->OnDestroyed.AddDynamic(this, &ADPGhostWave::HandleGhostDestroyed);
			Alive.Add(Ghost);
			++i;
		}
	}
}

void ADPGhostWave::HandleGhostDestroyed(AActor* DestroyedActor)
{
	Alive.RemoveAll([DestroyedActor](const TWeakObjectPtr<APawn>& G) { return !G.IsValid() || G.Get() == DestroyedActor; });
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::DefeatGhosts, WaveTag, 1);
		if (Alive.Num() == 0)
		{
			Missions->ReportWaveCleared(WaveTag);
		}
	}
}

// ---- Mission starter ----------------------------------------------------------------

ADPMissionStarter::ADPMissionStarter()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(200.f, 200.f, 150.f));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->ShapeColor = FColor(120, 160, 255);
	RootComponent = Box;
	SetActorHiddenInGame(true);
}

void ADPMissionStarter::BeginPlay()
{
	Super::BeginPlay();
	if (bStartOnBeginPlay)
	{
		GetWorldTimerManager().SetTimerForNextTick([this]() { TryStart(); });
	}
	else
	{
		Box->OnComponentBeginOverlap.AddDynamic(this, &ADPMissionStarter::HandleOverlap);
	}
}

static TAutoConsoleVariable<FString> CVarDPTestMission(
	TEXT("DP.TestMission"), TEXT(""),
	TEXT("Asset path of a mission the first mission starter should start instead (testing), e.g. /Game/Missions/Act1/DA_M5_EmbersConcert."),
	ECVF_Default);

bool ADPMissionStarter::TryStart()
{
	const FString TestPath = CVarDPTestMission.GetValueOnGameThread();
	if (!TestPath.IsEmpty())
	{
		UDPMissionSubsystem* TestMissions = UDPMissionSubsystem::Get(this);
		UDPMissionData* TestMission = LoadObject<UDPMissionData>(nullptr, *TestPath);
		if (TestMissions && TestMission && !TestMissions->IsMissionActive())
		{
			return TestMissions->StartMission(TestMission);
		}
		return false;
	}
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Mission || !Missions || !Progress || Missions->IsMissionActive())
	{
		return false;
	}
	if (Progress->IsMissionComplete(Mission->MissionId))
	{
		return false;
	}
	if (!RequiresMission.IsNone() && !Progress->IsMissionComplete(RequiresMission))
	{
		return false;
	}
	return Missions->StartMission(Mission);
}

void ADPMissionStarter::HandleOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (IsPlayer(OtherActor))
	{
		TryStart();
	}
}

// ---- ADPInteractPoint ----------------------------------------------------------------------------------------

ADPInteractPoint::ADPInteractPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(30.f, 30.f, 30.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->ShapeColor = FColor(60, 220, 120);
	RootComponent = Box;
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->bOnlyDuringObjective = true;
}

// ---- ADPStoryFlagRelay ---------------------------------------------------------------------------------------

ADPStoryFlagRelay::ADPStoryFlagRelay()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPStoryFlagRelay::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(CheckTimer, this, &ADPStoryFlagRelay::Check, 0.25f, true, 0.5f);
}

void ADPStoryFlagRelay::Check()
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Progress || StoryFlag.IsNone() || !Progress->HasStoryFlag(StoryFlag))
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(CheckTimer);
	for (AActor* Target : Targets)
	{
		if (IsValid(Target) && !FunctionName.IsNone())
		{
			FOutputDeviceNull Ar;
			Target->CallFunctionByNameWithArguments(*FunctionName.ToString(), Ar, nullptr, true);
		}
	}
}
