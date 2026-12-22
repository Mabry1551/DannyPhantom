#include "Bosses/DPSkulkerBoss.h"
#include "Animation/AnimationAsset.h"

#include "Bosses/DPSkulkerArena.h"
#include "Combat/DPCombatSubsystem.h"
#include "Core/DPPowerLibrary.h"
#include "Audio/SndGameSound.h"
#include "Core/DPProgressSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Engine/GameInstance.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarDPSkulkerPhase(TEXT("DP.SkulkerPhase"), 0, TEXT("During the Skulker fight: 1 = The Hunt, 2 = Camouflage, 3 = Overclock, 4 = ready to capture. Change the number to jump."));

namespace
{
	const FLinearColor WarnOrange(1.f, 0.45f, 0.05f);
	const FLinearColor WarnWhite(0.95f, 0.97f, 1.f);
	const FLinearColor WarnYellow(1.f, 0.9f, 0.15f);
	const FLinearColor WarnRed(1.f, 0.1f, 0.1f);

	UStaticMeshComponent* MakeBall(AActor* Owner, FName Name, float Scale, const FLinearColor& Colour, float Strength)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, Name);
		C->SetupAttachment(Owner->GetRootComponent());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash")))
		{
			C->SetMaterial(0, Glow);
			if (UMaterialInstanceDynamic* D = C->CreateAndSetMaterialInstanceDynamic(0))
			{
				D->SetVectorParameterValue(TEXT("Colour"), Colour);
				D->SetScalarParameterValue(TEXT("Strength"), Strength);
			}
		}
		C->SetWorldScale3D(FVector(Scale));
		C->SetVisibility(false);
		C->RegisterComponent();
		return C;
	}
}

ADPSkulkerBoss::ADPSkulkerBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetCharacterMovement()->GravityScale = 0.f;
	GetCharacterMovement()->DefaultLandMovementMode = MOVE_Flying;
	GetCapsuleComponent()->SetNotifyRigidBodyCollision(true);

	Capture = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Capture"));
	Capture->InteractTag = CaptureTag;
	Capture->PromptText = NSLOCTEXT("DP", "CaptureSkulker", "Capture Skulker with the thermos");
	Capture->bOnlyDuringObjective = true;
	Capture->InteractRadius = 450.f;

	static ConstructorHelpers::FClassFinder<AActor> Shot(TEXT("/Game/Powers/EctoBallPlasmius/BP_PlasmiusOrb"));
	if (Shot.Succeeded())
	{
		ShotClass = Shot.Class;
	}
	Tags.Add(TEXT("Enemy"));
}

void ADPSkulkerBoss::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Capture->InteractTag = CaptureTag;
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &ADPSkulkerBoss::HandleBodyHit);
	Shimmer = MakeBall(this, TEXT("Shimmer"), 1.6f, FLinearColor(0.5f, 0.8f, 1.f), 0.06f);
	Dot = MakeBall(this, TEXT("LaserDot"), 0.12f, WarnRed, 6.f);
	SnipeDot = MakeBall(this, TEXT("SnipeDot"), 0.1f, WarnRed, 12.f);
	SnipeDot->SetUsingAbsoluteLocation(true);
	SnipeDot->SetUsingAbsoluteScale(true);
	SnipeLaser = MakeBall(this, TEXT("SnipeLaser"), 1.f, WarnRed, 6.f);
	SnipeLaser->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	SnipeLaser->SetUsingAbsoluteLocation(true);
	SnipeLaser->SetUsingAbsoluteRotation(true);
	SnipeLaser->SetUsingAbsoluteScale(true);
	MakeJets();
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPSkulkerBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.AddDynamic(this, &ADPSkulkerBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.AddDynamic(this, &ADPSkulkerBoss::HandleMissionEvent);
	}
	// his idle, if one has been imported (Characters/Skulker/Animations/A_Skulker_Idle); the shooting loop otherwise
	IdleAnim = LoadObject<UAnimationAsset>(nullptr, TEXT("/Game/Characters/Skulker/Animations/A_Skulker_Idle.A_Skulker_Idle"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	ShootAnim = LoadObject<UAnimationAsset>(nullptr, TEXT("/Game/Characters/Skulker/Animations/A_Skulker_Shoot.A_Skulker_Shoot"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	Phase = EDPSkulkerPhase::Hunt;       // so the first SetPhase applies
	SetPhase(EDPSkulkerPhase::Hidden);
	UpdatePhase();
}

void ADPSkulkerBoss::TickAnimation()
{
	UAnimationAsset* Want = (IdleAnim && GetWorld()->GetTimeSeconds() - LastShotTime > 1.2f) ? IdleAnim.Get() : ShootAnim.Get();
	if (Want && Want != PlayingAnim && !GetMesh()->GetAnimClass())
	{
		PlayingAnim = Want;
		GetMesh()->PlayAnimation(Want, true);
	}
}

void ADPSkulkerBoss::BeginSkirmishExit()
{
	bSkirmishExit = true;
	SkirmishExitTime = 0.f;
	SetActorEnableCollision(false);
	SetCloaked(false);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Away = Player ? (GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	EscapeDir = (Away * 0.6f + FVector::UpVector).GetSafeNormal();
	SetJetFlare(2.2f);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(1.f, 0.5f, 0.05f), 1.0f); }
	UE_LOG(LogDannyPhantom, Log, TEXT("Skulker jets away after the first meeting"));
}

void ADPSkulkerBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RecoverTimer);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPSkulkerBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.RemoveDynamic(this, &ADPSkulkerBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.RemoveDynamic(this, &ADPSkulkerBoss::HandleMissionEvent);
		// The chase can lead far from the yard. If the world unloads him part-way through it, he has got away all the
		// same: clear the chase bar and finish the step, so the mission cannot be left waiting for him.
		if (EndPlayReason == EEndPlayReason::RemovedFromWorld && Phase == EDPSkulkerPhase::Escaping && !bEscapeReported)
		{
			bEscapeReported = true;
			UE_LOG(LogDannyPhantom, Log, TEXT("Skulker was unloaded during the chase: counted as escaped"));
			Missions->SetBossBar(FText::GetEmpty(), 0.f, 0, 0);
			Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
			Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, FightTag, 1);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ADPSkulkerBoss::HandleObjectiveChanged(int32) { UpdatePhase(); }
void ADPSkulkerBoss::HandleMissionEvent(UDPMissionData*) { UpdatePhase(); }

ADPStakeoutVan* ADPSkulkerBoss::FindVan() const
{
	for (TActorIterator<ADPStakeoutVan> It(GetWorld()); It; ++It)
	{
		if (It->IsInPlay()) { return *It; }
	}
	return nullptr;
}

void ADPSkulkerBoss::UpdatePhase()
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions)
	{
		SetPhase(EDPSkulkerPhase::Hidden);
	}
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, SkirmishTag))
	{
		if (Phase != EDPSkulkerPhase::Skirmish)
		{
			Health = 100.f;
			SkirmishLost = 0.f;
			SkirmishTime = 0.f;
			SetPhase(EDPSkulkerPhase::Skirmish);
		}
	}
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, FightTag))
	{
		if (!IsInFight()) { StartFight(); }
	}
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Interact, CaptureTag))
	{
		if (!bRecovered) { SetPhase(EDPSkulkerPhase::Weakened); }
		else if (!IsInFight()) { SetPhase(EDPSkulkerPhase::Overclock); }
	}
	else if (Phase == EDPSkulkerPhase::Skirmish && !bSkirmishExit)
	{
		BeginSkirmishExit();          // the first meeting is over: he flies off rather than blinking out
	}
	else if (!bSkirmishExit)
	{
		SetPhase(EDPSkulkerPhase::Hidden);
	}
}

void ADPSkulkerBoss::StartFight()
{
	Health = 100.f;
	bBaitDone = false;
	bRecovered = false;
	// checkpoint 6: a reload after Jack was freed carries on from there, not from the top
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const bool bFromBait = Progress && Progress->HasStoryFlag(TEXT("M10_JackFreed"));
	for (TActorIterator<ADPFloodLamp> It(GetWorld()); It; ++It) { It->ResetForFight(); }
	for (TActorIterator<ADPGenerator> It(GetWorld()); It; ++It) { It->ResetForFight(); }
	for (TActorIterator<ADPStakeoutVan> It(GetWorld()); It; ++It) { It->ResetForFight(); }
	for (TActorIterator<ADPSnareTrap> It(GetWorld()); It; ++It) { It->Destroy(); }
	if (bFromBait)
	{
		Health = 45.f;
		bBaitDone = true;
		SetPhase(EDPSkulkerPhase::Camouflage);
		return;
	}
	SetPhase(EDPSkulkerPhase::Hunt);
}

void ADPSkulkerBoss::SetPhase(EDPSkulkerPhase NewPhase)
{
	if (NewPhase == Phase)
	{
		return;
	}
	const EDPSkulkerPhase Old = Phase;
	Phase = NewPhase;
	const bool bVisible = Phase != EDPSkulkerPhase::Hidden;
	if (Old == EDPSkulkerPhase::Hidden && bVisible)
	{
		SetActorLocation(Home);
	}
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	SetCloaked(false);
	HideSnipeLaser();
	bSnipeStance = Phase == EDPSkulkerPhase::Skirmish;          // the first meeting opens with the sniper
	SnipeFarTime = 0.f;
	Move = 0;
	MoveStep = 0;
	StunTime = 0.f;
	NextMove = 1.5f;
	GetWorldTimerManager().ClearTimer(RecoverTimer);
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Phase == EDPSkulkerPhase::Weakened)
	{
		if (Missions) { Missions->ShowCallout(NSLOCTEXT("DP", "CaptureSkulkerBig", "CAPTURE SKULKER"), NSLOCTEXT("DP", "CaptureSkulkerHow", "His suit has locked up - use the Fenton Thermos before it restarts")); }
		GetWorldTimerManager().SetTimer(RecoverTimer, this, &ADPSkulkerBoss::Recover, CaptureWindow, false);
	}
	else if (Old == EDPSkulkerPhase::Weakened && Missions)
	{
		Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
	}
	if (Phase == EDPSkulkerPhase::Camouflage)
	{
		if (ADPStakeoutVan* Van = FindVan()) { Van->SetAwake(true); }      // the noise wakes Jack
	}
	if (Phase == EDPSkulkerPhase::Escaping)
	{
		// he breaks off and runs: across town if a route is placed, else a loop round the yard; he always gets away in the end
		EscapeTime = 0.f;
		bEscapeReported = false;
		bChasing = true;
		ChaseTime = 0.f;
		ChaseMeter = 0.f;
		ChaseShot = 2.5f;
		SetCloaked(false);
		BuildChasePoints();
		SetJetFlare(1.2f);
		if (EscapeTrail) { EscapeTrail->Activate(true); }
		if (Missions) { Missions->ShowCallout(NSLOCTEXT("DP", "SkulkerChase", "DON'T LET HIM GET AWAY!"), NSLOCTEXT("DP", "SkulkerChaseHow", "Stay on his tail and keep hitting him")); }
		UDPReputationGlue::Fire(this, TEXT("BossBeaten"), GetActorLocation(), nullptr, TEXT("Boss:Skulker"));      // driven off counts as beaten
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Skulker phase: %s (health %.0f)"), *UEnum::GetValueAsString(Phase), Health);
	OnPhaseChanged(Phase);
}

void ADPSkulkerBoss::SetCloaked(bool bNow)
{
	bCloaked = bNow;
	GetMesh()->SetVisibility(!bNow, true);
	if (Shimmer) { Shimmer->SetVisibility(bNow); }
	if (Dot) { Dot->SetVisibility(bNow); }
	// while cloaked nothing can lock on to him; shots that strike him still count (see HandleBodyHit)
	if (bNow) { Tags.Remove(TEXT("Enemy")); }
	else { Tags.AddUnique(TEXT("Enemy")); }
}

void ADPSkulkerBoss::RevealFor(float Seconds)
{
	CloakBlocked = FMath::Max(CloakBlocked, Seconds);
	if (bCloaked) { SetCloaked(false); }
}

void ADPSkulkerBoss::Stun(float Seconds)
{
	if (!IsInFight() || Phase == EDPSkulkerPhase::Bait)
	{
		return;
	}
	StunTime = FMath::Max(StunTime, Seconds);
	Move = 0;
	MoveStep = 0;
	RevealFor(Seconds + 2.f);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(0.2f, 0.9f, 1.f), Seconds); }
	UE_LOG(LogDannyPhantom, Log, TEXT("Skulker stunned for %.1f s"), Seconds);
}

void ADPSkulkerBoss::ReceiveDPHit()
{
	TakeDamageAmount(DamagePerHit);
}

void ADPSkulkerBoss::HandleBodyHit(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult&)
{
	// cloaked, he has no "Enemy" tag, so Danny's shots do not report their hit themselves: count them here
	if (!bCloaked || !Other)
	{
		return;
	}
	const FString Name = Other->GetClass()->GetName();
	if ((Name.Contains(TEXT("Orb")) || Name.Contains(TEXT("Spike"))) && !Name.Contains(TEXT("Plasmius")))
	{
		TakeDamageAmount(DamagePerHit);
	}
}

void ADPSkulkerBoss::TakeDamageAmount(float Amount)
{
	UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this);
	if (Phase == EDPSkulkerPhase::Escaping)
	{
		if (bChasing)
		{
			ChaseMeter = FMath::Min(1.f, ChaseMeter + 0.12f);
			if (Combat) { Combat->Flash(this, FLinearColor(1.f, 1.f, 1.f), 0.1f); }
		}
		return;
	}
	if (Phase == EDPSkulkerPhase::Hidden || Phase == EDPSkulkerPhase::Weakened)
	{
		return;
	}
	if (Phase == EDPSkulkerPhase::Bait)
	{
		if (Combat) { Combat->Flash(this, FLinearColor(0.6f, 0.6f, 0.6f), 0.1f); }      // he shrugs it off until Jack is free
		return;
	}
	static float BossScale = -1.f;
	if (BossScale < 0.f)
	{
		BossScale = 1.f;
		GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("DamageToBosses"), BossScale, GGameIni);
	}
	Amount *= BossScale * (StunTime > 0.f ? 2.f : 1.f);
	if (Combat) { Combat->Flash(this, FLinearColor::White, 0.12f); }
	if (bCloaked)
	{
		SetCloaked(false);
		CloakBlocked = 5.f;
	}
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Phase == EDPSkulkerPhase::Skirmish)
	{
		SkirmishLost += Amount;
		Health = FMath::Max(Health - Amount, 50.f);
		if (SkirmishLost >= 33.f && Missions)
		{
			UE_LOG(LogDannyPhantom, Log, TEXT("Skulker has seen enough and leaves"));
			Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, SkirmishTag, 1);
		}
		return;
	}
	Health -= Amount;
	CheckHealthSteps();
}

void ADPSkulkerBoss::CheckHealthSteps()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Health <= CapturePoint)
	{
		Health = CapturePoint;
		if (Phase != EDPSkulkerPhase::Escaping) { SetPhase(EDPSkulkerPhase::Escaping); }      // the fight step ends once he is gone
		return;
	}
	if (Health <= 35.f)
	{
		if (Phase != EDPSkulkerPhase::Overclock) { SetPhase(EDPSkulkerPhase::Overclock); }
	}
	else if (Health <= 45.f && !bBaitDone && Phase == EDPSkulkerPhase::Camouflage)
	{
		bBaitDone = true;
		if (ADPStakeoutVan* Van = FindVan())
		{
			Van->CageJack(this, Home);
			if (Missions) { Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, BaitStartedTag, 1); }
			SetPhase(EDPSkulkerPhase::Bait);
		}
	}
	else if (Health <= 65.f && Phase == EDPSkulkerPhase::Hunt)
	{
		SetPhase(EDPSkulkerPhase::Camouflage);
	}
}

void ADPSkulkerBoss::EndBait()
{
	if (Phase != EDPSkulkerPhase::Bait)
	{
		return;
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, BaitEndedTag, 1);
	}
	SetPhase(EDPSkulkerPhase::Camouflage);
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->SetStoryFlag(TEXT("M10_JackFreed"), true);
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->QuickSave();       // checkpoint 6
	}
}

void ADPSkulkerBoss::Recover()
{
	if (Phase != EDPSkulkerPhase::Weakened)
	{
		return;
	}
	Health = 30.f;
	bRecovered = true;
	if (ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FVector Away = Player->GetActorLocation() - GetActorLocation();
		if (Away.Size() < 900.f)
		{
			Player->LaunchCharacter(Away.GetSafeNormal2D() * 1200.f + FVector(0.f, 0.f, 380.f), true, true);
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Skulker's suit restarted: he has to be worn down again"));
	SetPhase(EDPSkulkerPhase::Overclock);
}

bool ADPSkulkerBoss::TryThermosCapture(AActor* Catcher)
{
	if (Phase != EDPSkulkerPhase::Weakened || !Capture->CanInteract(Catcher))
	{
		return false;
	}
	Capture->Interact(Catcher);
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->SetStoryFlag(TEXT("M10_JackFreed"), false);      // the fight is over: a later replay starts from the top
	}
	return true;
}

void ADPSkulkerBoss::HurtPlayer(ACharacter* Player, const TCHAR* DamageEvent)
{
	DPHurtPlayer(Player, DamageEvent);
}

void ADPSkulkerBoss::FireShotAt(const FVector& Target)
{
	if (!ShotClass)
	{
		return;
	}
	const FVector Chest = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.3f);
	const FVector From = Chest + (Target - Chest).GetSafeNormal() * ClearOfBody();      // from in front of him, not inside him
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	LastShotTime = GetWorld()->GetTimeSeconds();
	if (AActor* Shot = GetWorld()->SpawnActor<AActor>(ShotClass, From, (Target - From).Rotation(), Params))
	{
		IgnoreEachOther(Shot);
		Shot->Tags.AddUnique(TEXT("Attack:SkulkerBlaster"));       // which row of the balance table this shot uses
	}
}

void ADPSkulkerBoss::ChooseMove()
{
	const bool bSkirmish = Phase == EDPSkulkerPhase::Skirmish;
	const bool bOver = Phase == EDPSkulkerPhase::Overclock;
	const bool bCamo = Phase == EDPSkulkerPhase::Camouflage;
	if (bSkirmish && bSnipeStance)
	{
		// from a distance: the sniper. The dot starts off to one side and has to find him.
		Move = 6;
		MoveStep = 0;
		MoveTime = 0.f;
		SnipeLock = 0.f;
		bSaidLockSound = false;
		if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			AimPoint = P->GetActorLocation() + FVector(FMath::FRandRange(-350.f, 350.f), FMath::FRandRange(-350.f, 350.f), 120.f);
		}
		UGameSoundLibrary::PlayGameSound(this, TEXT("SkulkerSniperAim"), GetActorLocation(), true);
		UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		if (Progress && Missions && !Progress->HasStoryFlag(TEXT("Tip_SkulkerSniper")))
		{
			Progress->SetStoryFlag(TEXT("Tip_SkulkerSniper"));
			Missions->ShowTip(NSLOCTEXT("DP", "TipSkulkerSniper", "The red dot means Skulker has you in his sights. Keep moving, get behind something, or raise your shield before he fires. Get close and he has to drop the rifle."));
		}
		return;
	}
	// weights: blaster, net, snare, charge, rockets
	int32 W[5] = { 45, 30, 15, 25, 0 };
	if (bSkirmish) { W[0] = 70; W[1] = 30; W[2] = 0; W[3] = 0; }      // up close in the first meeting: mostly the 3-shot burst
	if (bCamo) { W[0] = 30; W[1] = 20; W[2] = 10; W[3] = 20; W[4] = 30; }
	if (bOver) { W[0] = 25; W[1] = 10; W[2] = 18; W[3] = 35; W[4] = 15; }
	int32 Traps = 0;
	for (TActorIterator<ADPSnareTrap> It(GetWorld()); It; ++It) { ++Traps; }
	if (Traps >= 5) { W[2] = 0; }
	int32 Roll = FMath::RandRange(1, W[0] + W[1] + W[2] + W[3] + W[4]);
	Move = 1;
	for (int32 i = 0; i < 5; ++i)
	{
		if (Roll <= W[i]) { Move = i + 1; break; }
		Roll -= W[i];
	}
	MoveStep = 0;
	MoveTime = 0.f;
	ShotTarget = nullptr;
	UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this);
	if (Move == 1)
	{
		ShotsLeft = 3;
		// later in the fight he sometimes goes for a lit lamp, and in the last phase for the generator
		if (bOver && FMath::FRand() < 0.3f)
		{
			for (TActorIterator<ADPGenerator> It(GetWorld()); It; ++It) { if (It->IsInPlay() && It->IsRunning()) { ShotTarget = *It; } }
		}
		if (!ShotTarget.IsValid() && (bCamo || bOver) && FMath::FRand() < 0.3f)
		{
			for (TActorIterator<ADPFloodLamp> It(GetWorld()); It; ++It) { if (It->IsInPlay() && It->IsLit()) { ShotTarget = *It; } }
		}
		if (Combat) { Combat->Flash(this, WarnOrange, 0.5f); }
	}
	else if (Move == 2) { if (Combat) { Combat->Flash(this, WarnWhite, 0.45f); } }
	else if (Move == 4)
	{
		ChargesLeft = bOver ? 3 : 1;
		bChargeHit = false;
		if (Combat) { Combat->Flash(this, WarnYellow, 0.8f); }
	}
	else if (Move == 5) { if (Combat) { Combat->Flash(this, WarnRed, 0.5f); } }
}

void ADPSkulkerBoss::TickMove(float DeltaSeconds, ACharacter* Player)
{
	const bool bOver = Phase == EDPSkulkerPhase::Overclock;
	if (Move == 0)
	{
		NextMove -= DeltaSeconds;
		if (NextMove <= 0.f) { ChooseMove(); }
		return;
	}
	MoveTime += DeltaSeconds;
	bool bDone = false;
	const FVector Loc = GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	if (Move == 1)
	{
		const float Next = 0.5f + (3 - ShotsLeft) * 0.18f;
		if (MoveTime >= Next)
		{
			AActor* Thing = ShotTarget.Get();
			FireShotAt(Thing ? Thing->GetActorLocation() + FVector(0.f, 0.f, 120.f) : PlayerLoc);
			if (--ShotsLeft <= 0)
			{
				if (ADPFloodLamp* Lamp = Cast<ADPFloodLamp>(Thing)) { Lamp->TakeHit(); }
				if (ADPGenerator* Gen = Cast<ADPGenerator>(Thing)) { Gen->TakeHit(); }
				bDone = true;
			}
		}
	}
	else if (Move == 6)
	{
		bDone = TickSnipe(DeltaSeconds, Player);
	}
	else if (Move == 2)
	{
		if (MoveTime >= 0.45f)
		{
			if (ADPNetProjectile* Net = ADPNetProjectile::Throw(GetWorld(), Loc + (PlayerLoc - Loc).GetSafeNormal() * ClearOfBody(), PlayerLoc - Loc, false, this)) { IgnoreEachOther(Net); }
			bDone = true;
		}
	}
	else if (Move == 3)
	{
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPSnareDrop), false, this);
		Query.AddIgnoredActor(Player);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Loc, Loc - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Query))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<ADPSnareTrap>(ADPSnareTrap::StaticClass(), Ground.ImpactPoint + FVector(0.f, 0.f, 4.f), FRotator::ZeroRotator, Params);
		}
		bDone = true;
	}
	else if (Move == 4)
	{
		const float WindUp = (ChargesLeft == (bOver ? 3 : 1)) ? 0.8f : 0.45f;
		if (MoveStep == 0)
		{
			SetActorRotation(FRotator(0.f, (PlayerLoc - Loc).Rotation().Yaw, 0.f));
			if (MoveTime >= WindUp)
			{
				ChargeDir = (PlayerLoc - Loc).GetSafeNormal();
				MoveStep = 1;
				MoveTime = 0.f;
				bChargeHit = false;
			}
		}
		else
		{
			SetActorLocation(Loc + ChargeDir * 2300.f * DeltaSeconds, true);
			const FVector Now = GetActorLocation();
			if (!bChargeHit && FVector::Dist(Now, PlayerLoc) < 175.f)
			{
				bChargeHit = true;
				UDPCombatSubsystem::DealAttack(this, Player, TEXT("SkulkerCharge"), this);
				Player->LaunchCharacter(ChargeDir.GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 300.f), true, true);
			}
			// his own snares and Danny's lamps turn a charge against him
			for (TActorIterator<ADPSnareTrap> It(GetWorld()); It; ++It)
			{
				const FVector D = It->GetActorLocation() - Now;
				if (It->IsArmed() && D.Size2D() < 160.f && FMath::Abs(D.Z) < 280.f)
				{
					It->Spend();
					Stun(4.f);
					return;
				}
			}
			for (TActorIterator<ADPFloodLamp> It(GetWorld()); It; ++It)
			{
				if (It->IsInPlay() && It->IsLit() && FVector::Dist2D(It->GetActorLocation(), Now) < 280.f)
				{
					Stun(2.f);
					return;
				}
			}
			if (MoveTime >= 0.9f)
			{
				if (--ChargesLeft > 0)
				{
					MoveStep = 0;
					MoveTime = 0.f;
					if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, WarnYellow, 0.45f); }
				}
				else
				{
					bDone = true;
				}
			}
		}
	}
	else if (Move == 5)
	{
		if (MoveTime >= 0.5f)
		{
			FActorSpawnParameters Params;
			Params.Owner = this;
			Params.Instigator = this;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			for (int32 i = 0; i < 2; ++i)
			{
				const FVector From = Loc + GetActorRightVector() * (i ? 1.f : -1.f) * (ClearOfBody() + 30.f) + GetActorForwardVector() * 40.f + FVector(0.f, 0.f, 120.f);
				if (AActor* Rocket = GetWorld()->SpawnActor<ADPSeekerRocket>(ADPSeekerRocket::StaticClass(), From, (GetActorForwardVector() + FVector(0.f, 0.f, 0.6f)).Rotation(), Params)) { IgnoreEachOther(Rocket); }
			}
			bDone = true;
		}
	}
	if (bDone)
	{
		Move = 0;
		MoveStep = 0;
		NextMove = bOver ? 1.3f : (Phase == EDPSkulkerPhase::Skirmish ? 2.4f : 2.1f);
	}
}

void ADPSkulkerBoss::TickFlight(float DeltaSeconds, ACharacter* Player)
{
	if (Move == 4)
	{
		return;       // winding up or charging: he holds his line
	}
	const FVector PlayerLoc = Player->GetActorLocation();
	if (Phase == EDPSkulkerPhase::Skirmish)
	{
		// the sniper stance: dropped when Danny gets close, taken up again if he gets far away for a while
		const float Gap = FVector::Dist2D(GetActorLocation(), PlayerLoc);
		if (bSnipeStance && Gap < SnipeRange * 0.85f)
		{
			bSnipeStance = false;
			if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, WarnOrange, 0.4f); }
			UGameSoundLibrary::PlayGameSound(this, TEXT("SkulkerHolster"), GetActorLocation(), true);
			UE_LOG(LogDannyPhantom, Log, TEXT("Skulker drops the sniper rifle: Danny got close"));
		}
		else if (!bSnipeStance)
		{
			SnipeFarTime = Gap > SnipePerchDistance ? SnipeFarTime + DeltaSeconds : 0.f;
			if (SnipeFarTime > 3.f) { bSnipeStance = true; SnipeFarTime = 0.f; }
		}
	}
	const float Speed = bSnipeStance ? 420.f : (Phase == EDPSkulkerPhase::Overclock ? 760.f : 520.f);
	OrbitAngle += DeltaSeconds * (bSnipeStance ? 0.12f : 0.5f);
	const float Ring = bSnipeStance ? SnipePerchDistance : 900.f;
	FVector Want = PlayerLoc + FVector(FMath::Cos(OrbitAngle), FMath::Sin(OrbitAngle), 0.f) * Ring + FVector(0.f, 0.f, bSnipeStance ? SnipeHeight : 260.f);
	// he does not leave his ground
	FVector FromHome = Want - Home;
	FromHome.Z = 0.f;
	if (LeashRadius > 0.f && FromHome.Size() > LeashRadius)
	{
		const FVector Edge = Home + FromHome.GetSafeNormal() * LeashRadius;
		Want.X = Edge.X;
		Want.Y = Edge.Y;
	}
	const FVector Loc = GetActorLocation();
	const FVector Step = (Want - Loc).GetClampedToMaxSize(Speed * DeltaSeconds);
	SetActorLocation(Loc + Step, true);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, (PlayerLoc - Loc).Rotation().Yaw, 0.f), DeltaSeconds, 6.f));
}

// Waypoints of the chase. First choice: a route across town, points tagged ChaseRouteTag, flown once from first to last.
// Else the loop: points tagged SkulkerChase round the yard, else a ring round his home.
void ADPSkulkerBoss::BuildChasePoints()
{
	ChasePoints.Reset();
	bChaseRoute = false;
	// order: the number in the point's ChaseNN tag (Chase01, Chase02, ...), wherever that tag sits in its list
	auto Order = [](const AActor& A) -> int32
	{
		for (const FName& Tag : A.Tags)
		{
			const FString Text = Tag.ToString();
			if (Text.Len() > 5 && Text.StartsWith(TEXT("Chase")) && FChar::IsDigit(Text[5])) { return FCString::Atoi(*Text.Mid(5)); }
		}
		return 0;
	};
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(this, ChaseRouteTag, Tagged);
	if (Tagged.Num() >= 2)
	{
		bChaseRoute = true;
	}
	else
	{
		Tagged.Reset();
		UGameplayStatics::GetAllActorsWithTag(this, TEXT("SkulkerChase"), Tagged);
	}
	Tagged.Sort([&Order](const AActor& A, const AActor& B) { return Order(A) < Order(B); });
	for (const AActor* A : Tagged) { ChasePoints.Add(A->GetActorLocation()); }
	if (bChaseRoute)
	{
		ChasePoint = 0;      // a route starts at its first point
		UE_LOG(LogDannyPhantom, Log, TEXT("Skulker chase: a route of %d points"), ChasePoints.Num());
		return;
	}
	if (ChasePoints.Num() < 3)
	{
		ChasePoints.Reset();
		for (int32 i = 0; i < 8; ++i)
		{
			const float Angle = i * PI / 4.f;
			ChasePoints.Add(Home + FVector(FMath::Cos(Angle) * 2400.f, FMath::Sin(Angle) * 2400.f, 400.f + (i % 3) * 350.f));
		}
	}
	// start from the point nearest to him
	float Best = TNumericLimits<float>::Max();
	for (int32 i = 0; i < ChasePoints.Num(); ++i)
	{
		const float D = FVector::DistSquared(ChasePoints[i], GetActorLocation());
		if (D < Best) { Best = D; ChasePoint = i; }
	}
	ChasePoint = (ChasePoint + 1) % ChasePoints.Num();
}

void ADPSkulkerBoss::TickChase(float DeltaSeconds, ACharacter* Player)
{
	ChaseTime += DeltaSeconds;
	const FVector Loc = GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	const float Gap = FVector::Dist(Loc, PlayerLoc);
	// just a little slower than Danny can fly; waits for him if he falls far behind
	const UCharacterMovementComponent* PlayerMove = Player->GetCharacterMovement();
	const float PlayerTop = PlayerMove ? FMath::Max(PlayerMove->MaxFlySpeed, PlayerMove->MaxWalkSpeed) : 1000.f;
	float Speed = PlayerTop * 0.9f;
	if (Gap > 3500.f) { Speed *= 0.15f; }
	else if (Gap > 2200.f) { Speed *= 0.5f; }
	const FVector Target = ChasePoints.Num() > 0 ? ChasePoints[ChasePoint] : Home;
	const FVector Step = (Target - Loc).GetClampedToMaxSize(Speed * DeltaSeconds);
	SetActorLocation(Loc + Step, false);
	if (!Step.IsNearlyZero()) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), Step.Rotation(), DeltaSeconds, 5.f)); }
	if (FVector::Dist(GetActorLocation(), Target) < 180.f && ChasePoints.Num() > 0)
	{
		if (bChaseRoute && ChasePoint >= ChasePoints.Num() - 1)
		{
			Launch();      // the end of the route: he is gone
			return;
		}
		ChasePoint = (ChasePoint + 1) % ChasePoints.Num();
	}
	// staying close fills the meter, falling behind lets it drain
	ChaseMeter = FMath::Clamp(ChaseMeter + (Gap < 1000.f ? DeltaSeconds / 14.f : -DeltaSeconds / 40.f), 0.f, 1.f);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->SetBossBar(NSLOCTEXT("DP", "SkulkerChaseBar", "CATCH SKULKER"), ChaseMeter, 0, 0);
	}
	// the odd shot back over his shoulder
	ChaseShot -= DeltaSeconds;
	if (ChaseShot <= 0.f && Gap < 2500.f)
	{
		ChaseShot = FMath::FRandRange(2.5f, 4.f);
		FireShotAt(PlayerLoc);
	}
	// round the yard the chase is short; on a route it lasts until the last point (or far too long)
	if (bChaseRoute ? ChaseTime >= ChaseRouteMaxSeconds : ((ChaseMeter >= 1.f && ChaseTime >= 15.f) || ChaseTime >= 35.f))
	{
		Launch();
	}
}

// End of the chase: one last taunt and he is gone, far too fast to follow.
void ADPSkulkerBoss::Launch()
{
	bChasing = false;
	EscapeTime = 0.f;
	SetActorEnableCollision(false);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Away = Player ? (GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	EscapeDir = (Away * 0.55f + FVector::UpVector).GetSafeNormal();
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(1.f, 0.5f, 0.05f), 1.2f); }      // jets flare
	SetJetFlare(2.2f);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->SetBossBar(FText::GetEmpty(), 0.f, 0, 0);
		Missions->ShowCallout(NSLOCTEXT("DP", "SkulkerFlees", "SKULKER IS GETTING AWAY"), NSLOCTEXT("DP", "SkulkerFleesHow", "His jets are far too fast to follow"));
	}
	UGameInstance* GI = GetGameInstance();
	UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
	if (Dialogue && !Dialogue->IsPlaying()) { Dialogue->PlayDialogue(TEXT("Skulker_ChaseTaunt")); }
	UE_LOG(LogDannyPhantom, Log, TEXT("Skulker launches away after a %.0f s chase (meter %.2f)"), ChaseTime, ChaseMeter);
}

void ADPSkulkerBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// his health bar, only while the real fight is on
	const bool bBar = IsInFight() || Phase == EDPSkulkerPhase::Bait || Phase == EDPSkulkerPhase::Weakened;
	if (bBar || bBarShown)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			const int32 Lit = Phase == EDPSkulkerPhase::Hunt ? 1 : (Phase == EDPSkulkerPhase::Camouflage || Phase == EDPSkulkerPhase::Bait) ? 2 : 3;
			Missions->SetBossBar(bBar ? NSLOCTEXT("DP", "SkulkerName", "SKULKER") : FText::GetEmpty(), Health / 100.f, Lit, 3);
		}
		bBarShown = bBar;
	}
	if (Phase == EDPSkulkerPhase::Hidden)
	{
		return;
	}
	TickAnimation();
	if (bSkirmishExit)
	{
		SkirmishExitTime += DeltaSeconds;
		const float Speed = 600.f + 3800.f * FMath::Min(SkirmishExitTime / 0.7f, 1.f);
		SetActorLocation(GetActorLocation() + EscapeDir * Speed * DeltaSeconds, false);
		if (SkirmishExitTime >= 1.8f)
		{
			bSkirmishExit = false;
			SetPhase(EDPSkulkerPhase::Hidden);
		}
		return;
	}
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player)
	{
		return;
	}
	// test switch
	const int32 Cheat = CVarDPSkulkerPhase.GetValueOnGameThread();
	if (Cheat != LastCheat)
	{
		LastCheat = Cheat;
		if (IsInFight() && Cheat >= 1 && Cheat <= 4)
		{
			bBaitDone = Cheat >= 3;
			Health = Cheat == 1 ? 100.f : Cheat == 2 ? 60.f : Cheat == 3 ? 34.f : CapturePoint + 0.5f;
			SetPhase(Cheat == 1 ? EDPSkulkerPhase::Hunt : Cheat == 2 ? EDPSkulkerPhase::Camouflage : EDPSkulkerPhase::Overclock);
			if (Cheat == 4) { TakeDamageAmount(1.f); }
		}
	}
	CloakBlocked = FMath::Max(0.f, CloakBlocked - DeltaSeconds);
	if (bCloaked && Dot)
	{
		// the red dot: where he is aiming from
		const FVector Chest = Player->GetActorLocation() + FVector(0.f, 0.f, 35.f);
		Dot->SetWorldLocation(Chest + (GetActorLocation() - Chest).GetSafeNormal() * 42.f);
	}
	if (Phase == EDPSkulkerPhase::Escaping && bChasing)
	{
		TickChase(DeltaSeconds, Player);
		return;
	}
	if (Phase == EDPSkulkerPhase::Escaping)
	{
		EscapeTime += DeltaSeconds;
		const float Speed = 700.f + 4300.f * FMath::Min(EscapeTime / 0.8f, 1.f);       // the jets spool up, then he is gone
		SetActorLocation(GetActorLocation() + EscapeDir * Speed * DeltaSeconds, false);
		if (EscapeTime >= 2.6f && !bEscapeReported)
		{
			bEscapeReported = true;
			SetActorHiddenInGame(true);
			UE_LOG(LogDannyPhantom, Log, TEXT("Skulker escaped"));
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
				Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, FightTag, 1);
			}
		}
		return;
	}
	if (Phase == EDPSkulkerPhase::Weakened)
	{
		return;
	}
	if (StunTime > 0.f)
	{
		StunTime -= DeltaSeconds;
		return;
	}
	if (Phase == EDPSkulkerPhase::Bait)
	{
		// he waits above the cage, daring Danny to come
		if (const ADPStakeoutVan* Van = FindVan())
		{
			const FVector Want = Van->GetCageWorldLocation() + FVector(0.f, 0.f, 480.f);
			SetActorLocation(GetActorLocation() + (Want - GetActorLocation()).GetClampedToMaxSize(600.f * DeltaSeconds), true);
		}
		return;
	}
	if (Phase == EDPSkulkerPhase::Skirmish)
	{
		SkirmishTime += DeltaSeconds;
		if (SkirmishTime >= SkirmishSeconds)
		{
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("Skulker's time is up and he leaves"));
				Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, SkirmishTag, 1);
			}
			return;
		}
	}
	if ((Phase == EDPSkulkerPhase::Camouflage || Phase == EDPSkulkerPhase::Overclock) && !bCloaked && CloakBlocked <= 0.f && Move == 0)
	{
		SetCloaked(true);
	}
	SetJetFlare(IsCharging() ? 1.3f : 0.7f);
	TickFlight(DeltaSeconds, Player);
	if (TickBeacon(DeltaSeconds, Player))
	{
		return;       // he cannot see Danny: no attacks until the beacon lands
	}
	TickMove(DeltaSeconds, Player);
}

// A jet pack on his back: two tanks with Niagara flames under them.
void ADPSkulkerBoss::MakeJets()
{
	UStaticMesh* Tank = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Metal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Placeholder/MI_PH_Metal.MI_PH_Metal"));
	UNiagaraSystem* Flame = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Skulker/NS_SkulkerJet.NS_SkulkerJet"));
	const float R = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? 18.f : -18.f;
		UStaticMeshComponent* Pack = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("JetTank%d"), i));
		Pack->SetupAttachment(GetRootComponent());
		Pack->SetStaticMesh(Tank);
		if (Metal) { Pack->SetMaterial(0, Metal); }
		Pack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pack->SetRelativeLocation(FVector(-R - 8.f, Side, 20.f));
		Pack->SetRelativeScale3D(FVector(0.24f, 0.24f, 0.62f));
		Pack->RegisterComponent();
		if (Flame)
		{
			UNiagaraComponent* Jet = NewObject<UNiagaraComponent>(this, *FString::Printf(TEXT("JetFlame%d"), i));
			Jet->SetupAttachment(GetRootComponent());
			Jet->SetAsset(Flame);
			Jet->SetRelativeLocation(FVector(-R - 8.f, Side, -14.f));
			Jet->SetRelativeRotation(FRotator(180.f, 0.f, 0.f));     // pointing down
			Jet->RegisterComponent();
			Jet->Activate(true);
			JetFlames.Add(Jet);
		}
	}
	if (UNiagaraSystem* Trail = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Skulker/NS_SkulkerTrail.NS_SkulkerTrail")))
	{
		EscapeTrail = NewObject<UNiagaraComponent>(this, TEXT("EscapeTrail"));
		EscapeTrail->SetupAttachment(GetRootComponent());
		EscapeTrail->SetAsset(Trail);
		EscapeTrail->SetRelativeLocation(FVector(-R - 8.f, 0.f, -14.f));
		EscapeTrail->SetAutoActivate(false);
		EscapeTrail->RegisterComponent();
	}
}

void ADPSkulkerBoss::SetJetFlare(float Amount)
{
	if (FMath::IsNearlyEqual(Amount, JetFlare, 0.01f))
	{
		return;
	}
	JetFlare = Amount;
	for (UNiagaraComponent* Jet : JetFlames)
	{
		if (Jet) { Jet->SetRelativeScale3D(FVector(Amount)); }
	}
}

bool ADPSkulkerBoss::TickBeacon(float DeltaSeconds, ACharacter* Player)
{
	BeaconCooldown = FMath::Max(0.f, BeaconCooldown - DeltaSeconds);
	const FBoolProperty* Invisible = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isInvisible?"));
	const bool bPlayerInvisible = Invisible && Invisible->GetPropertyValue_InContainer(Player);
	const ADPRadarBeacon* Tag = Beacon.Get();
	if (!bPlayerInvisible || (Tag && Tag->IsStuck()))
	{
		LostTime = 0.f;
		if (!bPlayerInvisible) { bSaidBeaconLine = false; }
		return false;
	}
	LostTime += DeltaSeconds;
	if (!bSaidBeaconLine && LostTime > 0.3f)
	{
		bSaidBeaconLine = true;
		UGameInstance* GI = GetGameInstance();
		UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
		if (Dialogue && !Dialogue->IsPlaying()) { Dialogue->PlayDialogue(TEXT("Skulker_Beacon")); }
	}
	if (!Tag && BeaconCooldown <= 0.f && LostTime > 1.1f)
	{
		// a beacon at his last idea of where Danny is: it finds him anyway
		const FVector From = GetActorLocation() + (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal() * ClearOfBody();
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADPRadarBeacon* Made = GetWorld()->SpawnActor<ADPRadarBeacon>(ADPRadarBeacon::StaticClass(), From, FRotator::ZeroRotator, Params))
		{
			Made->Launch(Player);
			Beacon = Made;
			BeaconCooldown = 12.f;
			if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, WarnRed, 0.4f); }
			UE_LOG(LogDannyPhantom, Log, TEXT("Skulker fires a radar beacon at invisible Danny"));
		}
	}
	return true;
}

float ADPSkulkerBoss::ClearOfBody() const
{
	// his capsule, or his (scaled-up) mesh if that sticks out further, plus room for the shot itself
	float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	if (const USkeletalMeshComponent* Body = GetMesh())
	{
		const FBoxSphereBounds B = Body->Bounds;
		Radius = FMath::Max(Radius, FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) * 0.8f);
	}
	return Radius + 60.f;
}

void ADPSkulkerBoss::IgnoreEachOther(AActor* Shot)
{
	if (!Shot)
	{
		return;
	}
	TArray<UPrimitiveComponent*> Parts;
	Shot->GetComponents<UPrimitiveComponent>(Parts);
	for (UPrimitiveComponent* Part : Parts) { Part->IgnoreActorWhenMoving(this, true); }
	GetCapsuleComponent()->IgnoreActorWhenMoving(Shot, true);
	if (GetMesh()) { GetMesh()->IgnoreActorWhenMoving(Shot, true); }
}

bool ADPSkulkerBoss::CanThermosCapture(const AActor* Catcher) const
{
	return Phase == EDPSkulkerPhase::Weakened && Capture && Capture->CanInteract(Catcher);
}

// =====================================================================================================================
// The sniper (first meeting, from a distance): a red laser and dot that must stay on Danny for SnipeLockSeconds
// =====================================================================================================================

bool ADPSkulkerBoss::TickSnipe(float DeltaSeconds, ACharacter* Player)
{
	const FVector Chest = Player->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const FVector Body = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.3f);
	const FVector Gun = Body + (Chest - Body).GetSafeNormal() * ClearOfBody();
	if (MoveStep == 0)
	{
		if (!bSnipeStance)
		{
			HideSnipeLaser();
			return true;              // Danny got close: the rifle goes away
		}
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, (Chest - Body).Rotation().Yaw, 0.f), DeltaSeconds, 8.f));
		AimPoint = FMath::VInterpTo(AimPoint, Chest, DeltaSeconds, SnipeAimFollow);
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SkulkerSnipe), false, this);
		Query.AddIgnoredActor(Player);
		const FVector Far = Gun + (AimPoint - Gun) * 1.02f;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Gun, Far, ECC_Visibility, Query);
		const bool bOn = !bBlocked && FVector::Dist(AimPoint, Chest) < 90.f;
		if (bBlocked) { SnipeLock = FMath::Max(0.f, SnipeLock - DeltaSeconds * 2.f); }          // behind cover: he loses him
		else if (bOn) { SnipeLock += DeltaSeconds; }
		else { SnipeLock = FMath::Max(0.f, SnipeLock - DeltaSeconds * 0.5f); }
		ShowSnipeLaser(Gun, bBlocked ? Hit.ImpactPoint : AimPoint, SnipeLock / FMath::Max(SnipeLockSeconds, 0.1f));
		if (!bSaidLockSound && SnipeLock > SnipeLockSeconds * 0.7f)
		{
			bSaidLockSound = true;
			UGameSoundLibrary::PlayGameSound(this, TEXT("SkulkerSniperLock"), GetActorLocation(), true);
		}
		if (SnipeLock >= SnipeLockSeconds)
		{
			FireSnipe(Player, bOn);
			MoveStep = 1;
			MoveTime = 0.f;
		}
		return MoveTime > 14.f;          // he never quite settles: try again from the top
	}
	// the shot's flash, then a two-second reload
	if (MoveTime > 0.12f) { HideSnipeLaser(); }
	return MoveTime >= 2.f;
}

void ADPSkulkerBoss::ShowSnipeLaser(const FVector& From, const FVector& To, float Charge, float Thickness)
{
	if (!SnipeLaser || !SnipeDot)
	{
		return;
	}
	const FVector Line = To - From;
	const float Length = Line.Size();
	SnipeLaser->SetVisibility(true);
	SnipeDot->SetVisibility(true);
	SnipeLaser->SetWorldLocation(From + Line * 0.5f);
	SnipeLaser->SetWorldRotation(FRotationMatrix::MakeFromZ(Line.GetSafeNormal()).Rotator());       // the cylinder lies along its Z
	SnipeLaser->SetWorldScale3D(FVector(0.018f * Thickness, 0.018f * Thickness, Length / 100.f));
	SnipeDot->SetWorldLocation(To);
	SnipeDot->SetWorldScale3D(FVector(0.09f + 0.08f * FMath::Clamp(Charge, 0.f, 1.f)) * Thickness);
	const float Strength = 3.f + 30.f * FMath::Clamp(Charge, 0.f, 1.f) * (0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * (8.f + 22.f * Charge)));
	for (UStaticMeshComponent* C : { SnipeLaser.Get(), SnipeDot.Get() })
	{
		if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0))) { D->SetScalarParameterValue(TEXT("Strength"), Strength * Thickness); }
	}
}

void ADPSkulkerBoss::HideSnipeLaser()
{
	if (SnipeLaser) { SnipeLaser->SetVisibility(false); }
	if (SnipeDot) { SnipeDot->SetVisibility(false); }
}

void ADPSkulkerBoss::FireSnipe(ACharacter* Player, bool bOnTarget)
{
	const FVector Chest = Player->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const FVector Body = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.3f);
	const FVector Gun = Body + (Chest - Body).GetSafeNormal() * ClearOfBody();
	ShowSnipeLaser(Gun, bOnTarget ? Chest : AimPoint, 1.f, 4.f);           // the shot: one bright, thick flash
	LastShotTime = GetWorld()->GetTimeSeconds();
	UGameSoundLibrary::PlayGameSound(this, TEXT("SkulkerSniperShot"), GetActorLocation(), true);
	if (!bOnTarget)
	{
		return;
	}
	const FBoolProperty* Blocking = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isBlocking?"));
	if (Blocking && Blocking->GetPropertyValue_InContainer(Player))
	{
		// only the shield stops it, and it costs a good part of his ghost power
		double Power = 0.0, Unused = 0.0;
		if (UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), TEXT("NewEnumerator3"), 0.0, Power))
		{
			UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), TEXT("NewEnumerator3"), FMath::Max(0.0, Power - SnipeShieldPowerCost), Unused);
		}
		UGameSoundLibrary::PlayGameSound(this, TEXT("ShieldBlock"), Player->GetActorLocation(), true);
		if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(0.5f); }
		return;
	}
	UDPCombatSubsystem::HurtPlayerUnblockable(this, TEXT("SkulkerSniper"));       // through the dash's safe moment and intangibility
	Player->LaunchCharacter((Chest - Body).GetSafeNormal2D() * 700.f + FVector(0.f, 0.f, 250.f), true, true);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(1.f); }
}
