#include "Missions/DPMissionActors.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPPowerLibrary.h"
#include "Core/DPProgressSubsystem.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "DannyPhantom.h"
#include "EngineUtils.h"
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
#include "NavigationSystem.h"
#include "World/DPIndoorFlightComponent.h"
#include "Reputation/RepSubsystem.h"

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
	Interactable->bNotAsGhost = true;       // story people do not chat with the ghost boy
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
	Tags.AddUnique(URepSubsystem::PersonTag);       // they see what Danny does and remember it, like the townspeople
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
	if (!GoneAfterStoryFlag.IsNone())
	{
		const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		if (Progress && Progress->HasStoryFlag(GoneAfterStoryFlag))
		{
			BeGone();
		}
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

void ADPStoryNPC::ShowWalking(bool bWalking)
{
	PlayLoop(bWalking && WalkAnimation ? WalkAnimation.Get() : IdleAnimation.Get());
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
	if (bLeaving)
	{
		TickLeave(DeltaSeconds);
		return;
	}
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
	const float ToPlayer = FVector::Dist2D(Me, P);
	AAIController* AI = Cast<AAIController>(GetController());
	// They keep their distance and gather round him: the spot to stand is on a ring around Danny, on whichever side
	// they are already on, shifted a little so two friends do not pick the same spot.
	const float Ring = 300.f, StartMoving = 520.f;
	FVector Away = FVector(Me.X - P.X, Me.Y - P.Y, 0.f).GetSafeNormal();
	if (Away.IsNearlyZero()) { Away = -Player->GetActorForwardVector(); }
	const FVector Side(-Away.Y, Away.X, 0.f);
	const FVector Goal = P + Away * Ring + Side * FMath::Clamp(FollowSide, -1.f, 1.f) * 90.f;

	const ACharacter* PlayerChar = Cast<ACharacter>(Player);
	const UCharacterMovementComponent* PlayerMove = PlayerChar ? PlayerChar->GetCharacterMovement() : nullptr;
	const bool bPlayerOnGround = !PlayerMove || PlayerMove->IsMovingOnGround();

	if (ToPlayer > 3500.f && bPlayerOnGround)
	{
		// fell far behind: catch up, on the ground beside him (never while he is in the air, or they would fall)
		FVector Spot = P - Player->GetActorForwardVector() * Ring + Player->GetActorRightVector() * FollowSide;
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPFollower), false, this);
		Query.AddIgnoredActor(Player);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 300.f), Spot - FVector(0.f, 0.f, 2000.f), ECC_WorldStatic, Query))
		{
			Spot.Z = Ground.ImpactPoint.Z + GetSimpleCollisionHalfHeight() + 5.f;
		}
		else
		{
			Spot.Z = P.Z;
		}
		TeleportTo(Spot, Player->GetActorRotation(), false, true);
		if (AI) { AI->StopMovement(); }
		bWalkingToPlayer = false;
	}
	else
	{
		// start walking once he is well away, stop once back on the ring
		if (ToPlayer > StartMoving) { bWalkingToPlayer = true; }
		else if (ToPlayer < Ring + 40.f) { bWalkingToPlayer = false; }
		if (bWalkingToPlayer)
		{
			const float ToGoal = FVector::Dist2D(Me, Goal);
			const float PlayerSpeed = Player->GetVelocity().Size2D();
			// on foot they keep a calmer pace; while he flies they may run flat out to keep up
			const float Top = bPlayerOnGround ? FMath::Max(480.f, PlayerSpeed * 1.02f) : FMath::Max(650.f, PlayerSpeed);      // they run flat out when he sprints
			GetCharacterMovement()->MaxWalkSpeed = ToGoal > 900.f ? Top : FMath::Clamp(PlayerSpeed * (bPlayerOnGround ? 0.95f : 1.05f) + ToGoal * (bPlayerOnGround ? 0.25f : 0.35f), 180.f, Top);
			RepathTimer -= DeltaSeconds;
			if (AI && !bNavFailed && RepathTimer <= 0.f)
			{
				RepathTimer = 0.25f;
				bNavFailed = AI->MoveToLocation(Goal, 40.f, false, true, true, true) == EPathFollowingRequestResult::Failed;
			}
			if (bNavFailed)
			{
				AddMovementInput((Goal - Me).GetSafeNormal2D());
				RepathTimer -= DeltaSeconds;
				if (RepathTimer < -2.f) { bNavFailed = false; RepathTimer = 0.f; }   // try the navmesh again now and then
			}
		}
		else
		{
			if (AI) { AI->StopMovement(); }
			// standing with him: turn to face him
			if (GetVelocity().Size2D() < 15.f && ToPlayer > 60.f)
			{
				const FRotator Face(0.f, (P - Me).Rotation().Yaw, 0.f);
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, 4.f));
			}
		}
	}

	const float Speed = GetVelocity().Size2D();
	PlayLoop(Speed > 420.f && RunAnimation ? RunAnimation.Get() : (Speed > 25.f && WalkAnimation ? WalkAnimation.Get() : IdleAnimation.Get()));
}

void ADPStoryNPC::Leave()
{
	if (bLeaving || bGone || IsHidden())
	{
		return;
	}
	AActor* Door = nullptr;
	if (!LeaveToTag.IsNone())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(LeaveToTag))
			{
				Door = *It;
				break;
			}
		}
	}
	if (!Door)
	{
		BeGone();
		return;
	}
	LeaveGoal = Door->GetActorLocation();
	LeaveTime = 0.f;
	bFollowing = false;
	bLeaving = true;
	bNavFailed = false;
	RepathTimer = 0.f;
	if (!GetController())
	{
		SpawnDefaultController();
	}
	Interactable->Deactivate();
	GetCharacterMovement()->MaxWalkSpeed = 180.f;
	SetActorTickEnabled(true);
}

void ADPStoryNPC::RunAway(FName DoorTag)
{
	if (bLeaving || bGone || IsHidden())
	{
		return;
	}
	LeaveToTag = DoorTag;
	Leave();
	if (bLeaving)
	{
		bRunning = true;
		GetCharacterMovement()->MaxWalkSpeed = 520.f;
	}
}

void ADPStoryNPC::StartWalkOff()
{
	bWalkingOff = true;
	bLeaving = true;
	bFollowing = false;
	bNavFailed = false;
	LeaveTime = 0.f;
	RepathTimer = 0.f;
	LeaveGoal = GetActorLocation() + GetActorForwardVector() * 2500.f;
	if (!GetController()) { SpawnDefaultController(); }
	Interactable->Deactivate();
	GetCharacterMovement()->MaxWalkSpeed = 200.f;
	SetActorTickEnabled(true);
}

void ADPStoryNPC::TickLeave(float DeltaSeconds)
{
	LeaveTime += DeltaSeconds;
	const FVector Me = GetActorLocation();
	if (bWalkingOff)
	{
		// head for the next marker; vanish once Danny is not looking (or after a long while)
		if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			if (const AActor* Marker = Missions->ResolveWaypointActor(GetWorld())) { LeaveGoal = Marker->GetActorLocation(); }
		}
		if ((LeaveTime > 8.f && !WasRecentlyRendered(0.3f)) || LeaveTime > 45.f)
		{
			bWalkingOff = false;
			BeGone();
			return;
		}
		if (FVector::Dist2D(Me, LeaveGoal) < 150.f)
		{
			if (AAIController* StopAI = Cast<AAIController>(GetController())) { StopAI->StopMovement(); }
			PlayLoop(IdleAnimation.Get());
			return;
		}
	}
	if (!bWalkingOff && (FVector::Dist2D(Me, LeaveGoal) < 90.f || LeaveTime > 30.f))
	{
		if (bStayWhereTheyGo)
		{
			if (LeaveTime > 30.f) { SetActorLocation(FVector(LeaveGoal.X, LeaveGoal.Y, Me.Z)); }
			bLeaving = false;
			bRunning = false;
			if (AAIController* StopAI = Cast<AAIController>(GetController())) { StopAI->StopMovement(); }
			PlayLoop(IdleAnimation.Get());
			return;
		}
		BeGone();
		return;
	}
	AAIController* AI = Cast<AAIController>(GetController());
	// stuck against something: back onto the walkable area and ask for a fresh path; out of sight, just slip away
	if (FVector::Dist2D(Me, StuckCheckPos) > 40.f) { StuckCheckPos = Me; StuckTime = 0.f; }
	else { StuckTime += DeltaSeconds; }
	if (StuckTime > 2.5f)
	{
		StuckTime = 0.f;
		++StuckTries;
		if (!bStayWhereTheyGo && (!WasRecentlyRendered(0.5f) || StuckTries >= 4))
		{
			UE_LOG(LogDannyPhantom, Log, TEXT("%s was stuck leaving: slipped away"), *GetName());
			BeGone();
			return;
		}
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			FNavLocation OnNav;
			if (Nav->ProjectPointToNavigation(Me, OnNav, FVector(250.f, 250.f, 300.f)))
			{
				SetActorLocation(OnNav.Location + FVector(0.f, 0.f, GetSimpleCollisionHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		bNavFailed = false;
		RepathTimer = 0.f;
		UE_LOG(LogDannyPhantom, Log, TEXT("%s was stuck leaving: trying a fresh path (%d)"), *GetName(), StuckTries);
	}
	RepathTimer -= DeltaSeconds;
	if (AI && !bNavFailed && RepathTimer <= 0.f)
	{
		RepathTimer = 0.5f;
		bNavFailed = AI->MoveToLocation(LeaveGoal, 40.f, false, true, true, true) == EPathFollowingRequestResult::Failed;
	}
	if (bNavFailed)
	{
		// no path found: walk straight at the door instead
		AddMovementInput((LeaveGoal - Me).GetSafeNormal2D());
	}
	const float Speed = GetVelocity().Size2D();
	UAnimationAsset* Moving = bRunning && RunAnimation ? RunAnimation.Get() : WalkAnimation.Get();
	PlayLoop(Speed > 25.f && Moving ? Moving : IdleAnimation.Get());
}

void ADPStoryNPC::BeGone()
{
	bLeaving = false;
	bGone = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
}

void ADPStoryNPC::RefreshVisibility(UDPMissionData*)
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const bool bShow = !bGone && Active && OnlyDuringMissions.Contains(Active->MissionId);
	if (!bShow && bWalkOffAtMissionEnd && !bGone && !IsHidden() && HasActorBegunPlay())
	{
		if (!bWalkingOff) { StartWalkOff(); }
		return;       // they walk away first; StartWalkOff hides them once Danny is not looking
	}
	SetActorHiddenInGame(!bShow);
	SetActorEnableCollision(bShow);
	if (AmbientSound)
	{
		if (!AmbientAudio)
		{
			AmbientAudio = NewObject<UAudioComponent>(this, TEXT("AmbientAudio"));
			AmbientAudio->SetupAttachment(GetRootComponent());
			AmbientAudio->bAutoActivate = false;
			AmbientAudio->bOverrideAttenuation = true;
			AmbientAudio->AttenuationOverrides.bAttenuate = true;
			AmbientAudio->AttenuationOverrides.bSpatialize = false;
			AmbientAudio->AttenuationOverrides.FalloffDistance = AmbientSoundDistance;
			AmbientAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(250.f, 0.f, 0.f);
			AmbientAudio->SetSound(AmbientSound);
			AmbientAudio->RegisterComponent();
		}
		if (bShow && !AmbientAudio->IsPlaying()) { AmbientAudio->Play(); }
		else if (!bShow && AmbientAudio->IsPlaying()) { AmbientAudio->Stop(); }
	}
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
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (APawn* Ghost = World->SpawnActor<APawn>(GhostClass, Point, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params))
		{
			if (!Ghost->GetController())
			{
				Ghost->SpawnDefaultController();
			}
			if (bIndoorFlight || bOutdoorSkirmish)
			{
				UDPIndoorFlightComponent* Flight = NewObject<UDPIndoorFlightComponent>(Ghost, TEXT("IndoorFlight"));
				if (bOutdoorSkirmish)
				{
					Flight->UseOutdoorSettings();
				}
				Flight->LeashCentre = GetActorLocation();
				Flight->LeashRadius = LeashRadius;
				if (bBoss) { Flight->bFleeWhenWeak = false; }
				Flight->RegisterComponent();
			}
			if (!FMath::IsNearlyEqual(GhostScale, 1.f))
			{
				Ghost->SetActorScale3D(FVector(GhostScale));
			}
			if (bBoss)
			{
				Ghost->Tags.AddUnique(TEXT("Boss"));
			}
			if (!FMath::IsNearlyEqual(HealthScale, 1.f))
			{
				// the ghost's own Blueprint sets its health as it begins play; raise it a moment later
				TWeakObjectPtr<APawn> WeakGhost = Ghost;
				const float Scale = HealthScale;
				FTimerHandle Handle;
				World->GetTimerManager().SetTimer(Handle, [WeakGhost, Scale]()
				{
					double Health = 0.0, After = 0.0, Unused = 0.0;
					if (WeakGhost.IsValid() && UDPPowerLibrary::CallStat(WeakGhost.Get(), TEXT("Stat Check"), TEXT("NewEnumerator0"), 0.0, Health) && Health > 0.0)
					{
						UDPPowerLibrary::CallStat(WeakGhost.Get(), TEXT("Set Stat Value"), TEXT("NewEnumerator0"), Health * Scale, Unused);
						UDPPowerLibrary::CallStat(WeakGhost.Get(), TEXT("Stat Check"), TEXT("NewEnumerator0"), 0.0, After);
						UE_LOG(LogDannyPhantom, Log, TEXT("Wave ghost health %.0f -> %.0f (asked for x%.1f)"), Health, After, Scale);
					}
				}, 0.3f, false);
			}
			Ghost->OnDestroyed.AddDynamic(this, &ADPGhostWave::HandleGhostDestroyed);
			Alive.Add(Ghost);
			++i;
		}
	}
}

void ADPGhostWave::HandleGhostDestroyed(AActor* DestroyedActor)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!IsValid(Player) || Player->IsActorBeingDestroyed())
	{
		return;       // Danny just died and his Blueprint cleared the ghosts away: nobody was beaten
	}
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
	Prop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Prop"));
	Prop->SetupAttachment(Box);
	Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADPInteractPoint::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPInteractPoint::HandleUsed);
	if (FollowActor)
	{
		FTimerHandle Follow;
		GetWorldTimerManager().SetTimer(Follow, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (FollowActor) { SetActorLocation(FollowActor->GetActorLocation() + FVector(0.f, 0.f, 10.f)); }
		}), 0.5f, true, 0.1f);
	}
	if (OnlyDuringMissions.Num() > 0)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->OnMissionStarted.AddDynamic(this, &ADPInteractPoint::RefreshVisibility);
			Missions->OnMissionCompleted.AddDynamic(this, &ADPInteractPoint::RefreshVisibility);
		}
		RefreshVisibility();
	}
}

void ADPInteractPoint::RefreshVisibility(UDPMissionData*)
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const bool bShow = OnlyDuringMissions.Num() == 0 || (Active && OnlyDuringMissions.Contains(Active->MissionId));
	SetActorHiddenInGame(!bShow);     // a hidden spot cannot be used either
	Prop->SetVisibility(bShow && !(bUsed && bHidePropWhenUsed), true);
}

void ADPInteractPoint::HandleUsed(AActor*)
{
	bUsed = true;
	if (bHidePropWhenUsed)
	{
		Prop->SetVisibility(false, true);
	}
}

// ---- ADPGhostFormWatcher -------------------------------------------------------------------------------------

ADPGhostFormWatcher::ADPGhostFormWatcher()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPGhostFormWatcher::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!World || !Player)
	{
		return;
	}

	// people already running: hide them when they reach the door (or after a while, if they got stuck)
	AActor* Door = nullptr;
	for (TActorIterator<AActor> It(World); It && !DoorTag.IsNone(); ++It)
	{
		if (It->ActorHasTag(DoorTag))
		{
			Door = *It;
			break;
		}
	}
	for (int32 i = Runners.Num() - 1; i >= 0; --i)
	{
		ACharacter* Who = Runners[i].Who.Get();
		Runners[i].Time += DeltaSeconds;
		if (!Who || !Door || FVector::Dist2D(Who->GetActorLocation(), Door->GetActorLocation()) < 110.f || Runners[i].Time > 25.f)
		{
			if (Who)
			{
				Who->SetActorHiddenInGame(true);
				Who->SetActorEnableCollision(false);
				Who->Tags.AddUnique(TEXT("DP_RanAway"));
				FRunner Gone = Runners[i];
				Gone.Time = 0.f;
				Away.Add(Gone);
			}
			Runners.RemoveAt(i);
		}
		else if (AAIController* AI = Cast<AAIController>(Who->GetController()))
		{
			AI->MoveToLocation(Door->GetActorLocation(), 40.f, false, true, true, true);
		}
	}

	// is Danny in his ghost form? (his Blueprint's "GoneGhost?" variable)
	const FBoolProperty* Ghost = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?"));
	const bool bGhostNow = Ghost && Ghost->GetPropertyValue_InContainer(Player) && !Player->IsHidden();
	// those who ran out come home again once the ghost has gone
	for (int32 i = Away.Num() - 1; i >= 0 && ReturnAfterSeconds > 0.f; --i)
	{
		ACharacter* Who = Away[i].Who.Get();
		Away[i].Time += DeltaSeconds;
		if (!Who) { Away.RemoveAt(i); continue; }
		const bool bFar = FVector::Dist(Player->GetActorLocation(), Away[i].Home) > SightDistance * 1.5f;
		if (Away[i].Time >= ReturnAfterSeconds && (!bGhostNow || bFar))
		{
			Who->SetActorLocation(Away[i].Home, false, nullptr, ETeleportType::TeleportPhysics);
			Who->SetActorHiddenInGame(false);
			Who->SetActorEnableCollision(true);
			Who->Tags.Remove(TEXT("DP_RanAway"));
			if (Away[i].WalkSpeed > 0.f) { Who->GetCharacterMovement()->MaxWalkSpeed = Away[i].WalkSpeed; }
			Started.Remove(Who);
			UE_LOG(LogDannyPhantom, Log, TEXT("%s came back home"), *Who->GetName());
			Away.RemoveAt(i);
		}
	}
	if (!Ghost || !Ghost->GetPropertyValue_InContainer(Player) || Player->IsHidden())
	{
		return;
	}
	if (!StopAfterStoryFlag.IsNone())
	{
		const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		if (Progress && Progress->HasStoryFlag(StopAfterStoryFlag))
		{
			return;
		}
	}
	if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		if (Missions->IsCutscenePlaying())
		{
			return;
		}
	}
	const FVector PlayerEyes = Player->GetActorLocation() + FVector(0.f, 0.f, 50.f);
	for (AActor* Target : Targets)
	{
		if (!IsValid(Target) || Target->IsHidden() || Started.Contains(Target))
		{
			continue;
		}
		const FVector Eyes = Target->GetActorLocation() + FVector(0.f, 0.f, 50.f);
		if (FVector::DistSquared(Eyes, PlayerEyes) > FMath::Square(SightDistance))
		{
			continue;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DPGhostSight), false, Target);
		Params.AddIgnoredActor(Player);
		if (World->LineTraceTestByChannel(Eyes, PlayerEyes, ECC_Visibility, Params))
		{
			continue;   // something is in the way: they have not seen him
		}
		Started.Add(Target);
		UE_LOG(LogDannyPhantom, Log, TEXT("%s saw the ghost boy and is running away"), *Target->GetName());
		if (ADPStoryNPC* NPC = Cast<ADPStoryNPC>(Target))
		{
			NPC->RunAway(DoorTag);
		}
		else if (ACharacter* Character = Cast<ACharacter>(Target))
		{
			if (!Character->GetController())
			{
				Character->SpawnDefaultController();
			}
			FRunner Runner;
			Runner.WalkSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
			Runner.Home = Character->GetActorLocation();
			Character->GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
			Runner.Who = Character;
			Runners.Add(Runner);
		}
	}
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
	if (bHideUntilFlag)
	{
		for (AActor* Target : Targets)
		{
			if (!IsValid(Target))
			{
				continue;
			}
			for (UActorComponent* Component : Target->GetComponents())
			{
				USceneComponent* Scene = Cast<USceneComponent>(Component);
				if (Scene && TriggerComponents.Contains(Scene->GetFName()))
				{
					Scene->SetVisibility(false, true);
					if (UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Scene))
					{
						Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					}
				}
			}
		}
	}
	GetWorldTimerManager().SetTimer(CheckTimer, this, &ADPStoryFlagRelay::Check, 0.25f, true, 0.5f);
}

void ADPStoryFlagRelay::Check()
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Progress || StoryFlag.IsNone() || !Progress->HasStoryFlag(StoryFlag))
	{
		bCheckedOnce = true;   // the flag was not set when the level loaded, so it is being set during play
		return;
	}
	GetWorldTimerManager().ClearTimer(CheckTimer);
	if (Delay > 0.f && bCheckedOnce)
	{
		GetWorldTimerManager().SetTimer(CheckTimer, this, &ADPStoryFlagRelay::Fire, Delay, false);
	}
	else
	{
		Fire();
	}
}

void ADPStoryFlagRelay::Fire()
{
	for (AActor* Target : Targets)
	{
		if (!IsValid(Target))
		{
			continue;
		}
		if (!FunctionName.IsNone())
		{
			FOutputDeviceNull Ar;
			Target->CallFunctionByNameWithArguments(*FunctionName.ToString(), Ar, nullptr, true);
		}
		for (UActorComponent* Component : Target->GetComponents())
		{
			if (USceneComponent* Hide = Component ? Cast<USceneComponent>(Component) : nullptr; Hide && HideComponents.Contains(Hide->GetFName()))
			{
				Hide->SetVisibility(false, true);
				continue;
			}
			if (!Component || !TriggerComponents.Contains(Component->GetFName()))
			{
				continue;
			}
			if (Component->FindFunction(TEXT("PlaySequence")))
			{
				FOutputDeviceNull Ar;
				Component->CallFunctionByNameWithArguments(TEXT("PlaySequence"), Ar, nullptr, true);
			}
			else if (UAudioComponent* Audio = Cast<UAudioComponent>(Component))
			{
				Audio->Play();
			}
			else if (USceneComponent* Scene = Cast<USceneComponent>(Component))
			{
				Scene->SetVisibility(true, true);
				if (UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Scene))
				{
					Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);   // a hidden building part was also made walk-through
				}
			}
		}
	}
}

// ---- ADPDefeatWatcher ----------------------------------------------------------------------------------------

ADPDefeatWatcher::ADPDefeatWatcher()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPDefeatWatcher::BeginPlay()
{
	Super::BeginPlay();
	if (Target)
	{
		if (bBoss) { Target->Tags.AddUnique(TEXT("Boss")); }
		Target->OnDestroyed.AddDynamic(this, &ADPDefeatWatcher::HandleTargetDestroyed);
	}
}

void ADPDefeatWatcher::HandleTargetDestroyed(AActor*)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;       // the level is closing, nobody was beaten
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Watched enemy is gone: reporting %s"), *ReportTag.ToString());
		Missions->ReportObjectiveEvent(EDPObjectiveType::DefeatGhosts, ReportTag, 1);
		Missions->ReportWaveCleared(ReportTag);
	}
}
