#include "Bosses/DPEmberBoss.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ADPEmberBoss::ADPEmberBoss()
{
	PrimaryActorTick.bCanEverTick = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	Shield = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Shield"));
	Shield->SetupAttachment(GetRootComponent());
	Shield->SetAutoActivate(false);
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ShieldFX(TEXT("/Game/Powers/PlasmiusShield/NS_PlasmiusShield.NS_PlasmiusShield"));
	if (ShieldFX.Succeeded())
	{
		Shield->SetAsset(ShieldFX.Object);
	}

	Capture = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Capture"));
	Capture->InteractTag = CaptureTag;
	Capture->PromptText = NSLOCTEXT("DP", "CaptureEmber", "Capture Ember with the thermos");
	Capture->bOnlyDuringObjective = true;
	Capture->InteractRadius = 400.f;

	static ConstructorHelpers::FClassFinder<AActor> Fireball(TEXT("/Game/Powers/EctoBallPlasmius/BP_PlasmiusOrb"));
	if (Fireball.Succeeded())
	{
		FireballClass = Fireball.Class;
	}
	Tags.Add(TEXT("Enemy"));
}

void ADPEmberBoss::BeginPlay()
{
	Super::BeginPlay();
	Capture->InteractTag = CaptureTag;
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPEmberBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.AddDynamic(this, &ADPEmberBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.AddDynamic(this, &ADPEmberBoss::HandleMissionEvent);
	}
	Phase = EDPEmberPhase::Performing; // force SetPhase to apply
	SetPhase(EDPEmberPhase::Hidden);
	UpdatePhase();
}

void ADPEmberBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FireTimer);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPEmberBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.RemoveDynamic(this, &ADPEmberBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.RemoveDynamic(this, &ADPEmberBoss::HandleMissionEvent);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPEmberBoss::HandleObjectiveChanged(int32)
{
	UpdatePhase();
}

void ADPEmberBoss::HandleMissionEvent(UDPMissionData*)
{
	UpdatePhase();
}

void ADPEmberBoss::UpdatePhase()
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (!Active || Active->MissionId != MissionId)
	{
		SetPhase(EDPEmberPhase::Hidden);
		return;
	}
	if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, ShieldPhaseTag)) { SetPhase(EDPEmberPhase::Shielded); }
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, SpeakerTag)) { SetPhase(EDPEmberPhase::Speakers); }
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, ExposedPhaseTag)) { SetPhase(EDPEmberPhase::Exposed); }
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Interact, CaptureTag)) { SetPhase(EDPEmberPhase::Weakened); }
	else if (Phase == EDPEmberPhase::Hidden || Phase == EDPEmberPhase::Performing) { SetPhase(EDPEmberPhase::Performing); }
	else if (Phase == EDPEmberPhase::Weakened) { SetPhase(EDPEmberPhase::Hidden); } // captured
}

void ADPEmberBoss::SetPhase(EDPEmberPhase NewPhase)
{
	if (NewPhase == Phase)
	{
		return;
	}
	Phase = NewPhase;
	const bool bVisible = Phase != EDPEmberPhase::Hidden;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);

	const bool bShielded = Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers;
	if (bShielded) { Shield->Activate(true); } else { Shield->Deactivate(); }

	UAnimationAsset* Anim = nullptr;
	switch (Phase)
	{
	case EDPEmberPhase::Performing:
	case EDPEmberPhase::Shielded:
	case EDPEmberPhase::Speakers: Anim = PerformAnimation ? PerformAnimation.Get() : FightAnimation.Get(); break;
	case EDPEmberPhase::Exposed:  Anim = FightAnimation; break;
	case EDPEmberPhase::Weakened: Anim = WeakenedAnimation ? WeakenedAnimation.Get() : FightAnimation.Get(); break;
	default: break;
	}
	if (Anim)
	{
		GetMesh()->PlayAnimation(Anim, true);
	}

	GetWorldTimerManager().ClearTimer(FireTimer);
	if (Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers || Phase == EDPEmberPhase::Exposed)
	{
		const float Interval = Phase == EDPEmberPhase::Exposed ? ExposedFireInterval : ShieldedFireInterval;
		GetWorldTimerManager().SetTimer(FireTimer, this, &ADPEmberBoss::Fire, Interval, true, 1.f);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Ember phase: %s"), *UEnum::GetValueAsString(Phase));
	OnPhaseChanged(Phase);
}

void ADPEmberBoss::ReceiveDPHit()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions)
	{
		return;
	}
	if (Phase == EDPEmberPhase::Shielded)
	{
		OnShieldHit();
		if (++ShieldHitCount >= ShieldHits)
		{
			Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ShieldPhaseTag, 1);
		}
	}
	else if (Phase == EDPEmberPhase::Speakers)
	{
		OnShieldHit();
	}
	else if (Phase == EDPEmberPhase::Exposed)
	{
		if (++ExposedHitCount >= ExposedHits)
		{
			Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ExposedPhaseTag, 1);
		}
	}
}

void ADPEmberBoss::FacePlayer()
{
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		FRotator Look = UKismetMathLibrary::FindLookAtRotation(GetActorLocation(), Player->GetActorLocation());
		SetActorRotation(FRotator(0.f, Look.Yaw, 0.f));
	}
}

void ADPEmberBoss::Fire()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || !FireballClass)
	{
		return;
	}
	FacePlayer();
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 120.f + FVector(0.f, 0.f, 60.f);
	const FRotator Aim = UKismetMathLibrary::FindLookAtRotation(Start, Player->GetActorLocation());
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<AActor>(FireballClass, Start, Aim, Params);
}
