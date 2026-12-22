#include "Bosses/DPEmberBoss.h"

#include "Animation/AnimSequenceBase.h"
#include "Bosses/DPEnergyWave.h"
#include "Core/DPGameFlowLibrary.h"
#include "GameFramework/PlayerController.h"

#include "Components/CapsuleComponent.h"
#include "Combat/DPCombatSubsystem.h"
#include "Audio/SndGameSound.h"
#include "NiagaraFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPStealthSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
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

	Song = CreateDefaultSubobject<UAudioComponent>(TEXT("Song"));
	Song->SetupAttachment(GetRootComponent());
	Song->bAutoActivate = false;
	Song->bOverrideAttenuation = true;
	Song->AttenuationOverrides.bAttenuate = true;
	Song->AttenuationOverrides.bSpatialize = false;
	Song->AttenuationOverrides.FalloffDistance = 7000.f;
	Song->AttenuationOverrides.AttenuationShapeExtents = FVector(900.f, 0.f, 0.f);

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
	StageSpot = GetActorLocation();
	GetCharacterMovement()->bRunPhysicsWithNoController = true;      // she walks with no AI controller (phase 3 running)
	auto Load = [](TObjectPtr<UAnimationAsset>& Slot, const TCHAR* Path) { if (!Slot) { Slot = LoadObject<UAnimationAsset>(nullptr, Path); } };
	Load(RunAnimation, TEXT("/Game/Characters/Ember/Animations/Running.Running"));
	Load(JumpAnimation, TEXT("/Game/Characters/Ember/Animations/Great_Sword_Jump_Attack.Great_Sword_Jump_Attack"));
	Load(CallingAnimation, TEXT("/Game/Characters/Ember/Animations/Calling.Calling"));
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
	GetWorldTimerManager().ClearTimer(StrumTimer);
	GetWorldTimerManager().ClearTimer(WaveTimer);
	GetWorldTimerManager().ClearTimer(LoopTimer);
	GetWorldTimerManager().ClearTimer(StealthTimer);
	GetWorldTimerManager().ClearTimer(PulseTimer);
	GetWorldTimerManager().ClearTimer(PulseGrowTimer);
	GetWorldTimerManager().ClearTimer(ShieldOffTimer);
	for (FTimerHandle* T : { &RingTimer, &BurstTickTimer, &BurstEndTimer, &PopTimer, &PopEndTimer, &RelocateTimer, &MoveTimer, &LandTimer })
	{
		GetWorldTimerManager().ClearTimer(*T);
	}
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
	// once the capture step is behind us she is gone for the rest of the mission (also after a reload)
	for (int32 i = 0; i < Active->Objectives.Num(); ++i)
	{
		if (Active->Objectives[i].Type == EDPObjectiveType::Interact && Active->Objectives[i].TargetTag == CaptureTag)
		{
			if (Missions->GetCurrentObjectiveIndex() > i)
			{
				SetPhase(EDPEmberPhase::Hidden);
				return;
			}
			break;
		}
	}
	if (Phase == EDPEmberPhase::ShieldBurst && Missions->IsCurrentObjective(EDPObjectiveType::Custom, ShieldPhaseTag)) { return; }   // the burst finishes first
	if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, ShieldPhaseTag)) { SetPhase(EDPEmberPhase::Shielded); }
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, SpeakerTag)) { SetPhase(EDPEmberPhase::Speakers); }
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, ExposedPhaseTag)) { SetPhase(EDPEmberPhase::Exposed); }
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Interact, CaptureTag)) { SetPhase(bRecovered ? EDPEmberPhase::Exposed : EDPEmberPhase::Weakened); }
	else if (Phase == EDPEmberPhase::Hidden || Phase == EDPEmberPhase::Performing) { SetPhase(EDPEmberPhase::Performing); }
	else if (Phase == EDPEmberPhase::Weakened) { SetPhase(EDPEmberPhase::Hidden); } // captured
}

void ADPEmberBoss::SetPhase(EDPEmberPhase NewPhase)
{
	if (NewPhase == Phase)
	{
		return;
	}
	const EDPEmberPhase Before = Phase;
	Phase = NewPhase;
	if (Phase != EDPEmberPhase::Exposed)
	{
		// phase 3's extras stop (and a pop-up shield goes) whenever she leaves it
		GetWorldTimerManager().ClearTimer(PopTimer);
		GetWorldTimerManager().ClearTimer(RelocateTimer);
		EndPopShield();
		StopMoving();
	}
	if (Phase == EDPEmberPhase::Hidden && Before != EDPEmberPhase::Hidden && bLeftStage)
	{
		SetActorLocation(StageSpot, false, nullptr, ETeleportType::ResetPhysics);     // a fresh try starts on the stage again
		bLeftStage = false;
	}
	// while she performs, aim help (homing, lock-on) leaves her alone, so only a shot aimed at her on purpose fails the mission
	if (Phase == EDPEmberPhase::Hidden || Phase == EDPEmberPhase::Performing) { Tags.Remove(TEXT("Enemy")); }
	else { Tags.AddUnique(TEXT("Enemy")); }
	const bool bVisible = Phase != EDPEmberPhase::Hidden;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);

	Shield->Deactivate();          // the shield only shows for a moment, when it pulses

	UAnimationAsset* Anim = nullptr;
	switch (Phase)
	{
	case EDPEmberPhase::Performing:
	case EDPEmberPhase::Shielded:
	case EDPEmberPhase::Speakers: Anim = PerformAnimation ? PerformAnimation.Get() : FightAnimation.Get(); break;
	case EDPEmberPhase::Exposed:  Anim = FightAnimation; break;
	case EDPEmberPhase::Weakened: Anim = WeakenedAnimation ? WeakenedAnimation.Get() : FightAnimation.Get(); break;
	case EDPEmberPhase::ShieldBurst: Anim = StrumAnimation ? StrumAnimation.Get() : PerformAnimation.Get(); break;
	default: break;
	}
	// her song: on while she is on stage in any form but beaten
	const bool bSing = PerformSound && (Phase == EDPEmberPhase::Performing || Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers || Phase == EDPEmberPhase::Exposed || Phase == EDPEmberPhase::ShieldBurst);
	if (bSing && !Song->IsPlaying())
	{
		Song->AttenuationOverrides.FalloffDistance = SongDistance;
		Song->SetSound(PerformSound);
		Song->Play();
	}
	else if (!bSing && Song->IsPlaying())
	{
		Song->FadeOut(1.5f, 0.f);
	}
	LoopAnimation = Anim;
	if (Phase == EDPEmberPhase::Weakened && CallingAnimation)
	{
		GetMesh()->PlayAnimation(CallingAnimation, false);      // beaten: she plays it once and holds the last pose
	}
	else if (Anim)
	{
		GetMesh()->PlayAnimation(Anim, true);
	}

	GetWorldTimerManager().ClearTimer(StrumTimer);
	GetWorldTimerManager().ClearTimer(WaveTimer);
	GetWorldTimerManager().ClearTimer(LoopTimer);
	const float StrumEvery = (Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers) ? ShieldedStrumInterval : (Phase == EDPEmberPhase::Exposed ? ExposedStrumInterval * BurstSpeedUp : 0.f);
	if (StrumEvery > 0.f)
	{
		GetWorldTimerManager().SetTimer(StrumTimer, this, &ADPEmberBoss::Strum, StrumEvery, true, StrumEvery * 0.6f);
	}

	GetWorldTimerManager().ClearTimer(FireTimer);
	GetWorldTimerManager().ClearTimer(StealthTimer);
	if (Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers || Phase == EDPEmberPhase::Exposed)
	{
		GetWorldTimerManager().SetTimer(StealthTimer, this, &ADPEmberBoss::WatchForInvisible, 0.3f, true);
		const float Interval = Phase == EDPEmberPhase::Exposed ? ExposedFireInterval * BurstSpeedUp : ShieldedFireInterval;
		GetWorldTimerManager().SetTimer(FireTimer, this, &ADPEmberBoss::Fire, FMath::Max(Interval, 0.3f), true, 1.f);
	}
	if (Phase == EDPEmberPhase::Exposed)
	{
		GetWorldTimerManager().SetTimer(PopTimer, this, &ADPEmberBoss::PopShield, PopShieldEvery, true, PopShieldEvery * 0.7f);
		if (!bLeftStage) { LeaveStage(); }
		else { GetWorldTimerManager().SetTimer(RelocateTimer, this, &ADPEmberBoss::Relocate, FMath::FRandRange(RelocateEveryMin, RelocateEveryMax), false); }
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Ember phase: %s"), *UEnum::GetValueAsString(Phase));
	UpdateLooks();
	OnPhaseChanged(Phase);
}

// The pink bubble while her shield is up, and the sparkles and call-out while she can be captured.
void ADPEmberBoss::UpdateLooks()
{
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Bosses/Ember/FX/M_EmberWave.M_EmberWave"));
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Bubble && Ball)
	{
		Bubble = NewObject<UStaticMeshComponent>(this, TEXT("ShieldBubble"));
		Bubble->SetupAttachment(GetRootComponent());
		Bubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bubble->SetCastShadow(false);
		Bubble->SetStaticMesh(Ball);
		Bubble->SetRelativeScale3D(FVector(3.4f));
		// the pink version of the shield material every main ghost's shield is made from
		UMaterialInterface* ShieldLook = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Powers/Shields/MI_Shield_Ember.MI_Shield_Ember"));
		if (!ShieldLook) { ShieldLook = Glow; }
		if (ShieldLook) { Bubble->SetMaterial(0, ShieldLook); Bubble->CreateAndSetMaterialInstanceDynamic(0); }
		Bubble->RegisterComponent();
		for (int32 i = 0; i < 6; ++i)
		{
			UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Sparkle%d"), i));
			S->SetupAttachment(GetRootComponent());
			S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			S->SetCastShadow(false);
			S->SetStaticMesh(Ball);
			S->SetRelativeScale3D(FVector(0.14f));
			if (Glow)
			{
				S->SetMaterial(0, Glow);
				if (UMaterialInstanceDynamic* D = S->CreateAndSetMaterialInstanceDynamic(0)) { D->SetVectorParameterValue(TEXT("Colour"), i % 2 ? FLinearColor(1.f, 0.9f, 0.3f) : FLinearColor(1.f, 0.4f, 0.9f)); }
			}
			S->RegisterComponent();
			Sparkles.Add(S);
		}
	}
	const bool bShield = Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers;
	const bool bHelpless = Phase == EDPEmberPhase::Weakened;
	if (Bubble) { Bubble->SetVisibility(bShield); }
	if (!bShield)
	{
		// the shield is down: nothing of it may linger (a pulse still growing, or pulse particles that never fade by themselves)
		GetWorldTimerManager().ClearTimer(PulseGrowTimer);
		if (Pulse) { Pulse->SetVisibility(false); }
		if (PulseFX) { PulseFX->DeactivateImmediate(); }
		Shield->DeactivateImmediate();
		UE_LOG(LogDannyPhantom, Log, TEXT("Ember: shield visuals cleared (bubble %s)"), Bubble && Bubble->IsVisible() ? TEXT("STILL SHOWN") : TEXT("hidden"));
	}
	for (UStaticMeshComponent* S : Sparkles) { if (S) { S->SetVisibility(bHelpless); } }
	GetWorldTimerManager().ClearTimer(RecoverTimer);
	if (bShield || bHelpless)
	{
		LooksAge = 0.f;
		GetWorldTimerManager().SetTimer(LooksTimer, this, &ADPEmberBoss::TickLooks, 0.03f, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(LooksTimer);
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		if (bHelpless)
		{
			Missions->ShowCallout(NSLOCTEXT("DP", "CaptureEmber", "CAPTURE EMBER"), NSLOCTEXT("DP", "CaptureEmberHow", "She is dazed - use the Fenton Thermos before she recovers"));
			GetWorldTimerManager().SetTimer(RecoverTimer, this, &ADPEmberBoss::Recover, CaptureWindow, false);
		}
		else
		{
			Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
		}
	}
	TickLooks();
}

void ADPEmberBoss::TickLooks()
{
	LooksAge += 0.03f;
	if (Bubble && Bubble->IsVisible())
	{
		// full strength while the loudspeakers feed it; otherwise it thins out as shots get through
		const float Strength = Phase == EDPEmberPhase::Speakers ? 1.f : FMath::Clamp(1.f - static_cast<float>(ShieldHitCount) / FMath::Max(ShieldHits, 1), 0.f, 1.f);
		const float Shimmer = 0.9f + 0.1f * FMath::Sin(LooksAge * 5.f);
		if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(Bubble->GetMaterial(0)))
		{
			const float A = (0.12f + 0.88f * Strength) * Shimmer;
			const float Bright = 0.45f + 0.55f * A;      // it dims a little as it thins, but stays clearly pink
			D->SetVectorParameterValue(TEXT("Colour"), FLinearColor(1.f * Bright, 0.18f * Bright, 0.75f * Bright, 1.f));
			D->SetScalarParameterValue(TEXT("Opacity"), A);
		}
	}
	// a ring of sparkles turning above her head
	const float HeadZ = GetSimpleCollisionHalfHeight() + 45.f;
	for (int32 i = 0; i < Sparkles.Num(); ++i)
	{
		if (UStaticMeshComponent* S = Sparkles[i])
		{
			const float Angle = LooksAge * 3.2f + i * (2.f * PI / FMath::Max(Sparkles.Num(), 1));
			S->SetRelativeLocation(FVector(FMath::Cos(Angle) * 48.f, FMath::Sin(Angle) * 48.f, HeadZ + FMath::Sin(LooksAge * 4.f + i) * 9.f));
		}
	}
}

// Nobody captured her in time: a burst throws Danny back and she is back in the fight until she is worn down again.
void ADPEmberBoss::NotifyCaptureStarted()
{
	bCaptureStarted = true;
	GetWorldTimerManager().ClearTimer(RecoverTimer);
}

void ADPEmberBoss::Recover()
{
	if (Phase != EDPEmberPhase::Weakened || bCaptureStarted)
	{
		return;
	}
	StartPulse(FLinearColor(1.f, 0.12f, 0.75f), 1400.f, false);
	if (ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FVector Away = Player->GetActorLocation() - GetActorLocation();
		if (Away.Size() < 1400.f)
		{
			Player->LaunchCharacter(Away.GetSafeNormal2D() * 1300.f + FVector(0.f, 0.f, 420.f), true, true);
		}
	}
	ExposedHitCount = ExposedHits / 2;        // half the work is still done
	UE_LOG(LogDannyPhantom, Log, TEXT("Ember shook it off: she has to be worn down again"));
	// the mission goes back to "Finish Ember" too, so its checkpoint no longer says she was beaten
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions || !Missions->RewindToObjective(EDPObjectiveType::Custom, ExposedPhaseTag))
	{
		bRecovered = true;       // no earlier step to go back to: the old in-step recovery
		SetPhase(EDPEmberPhase::Exposed);
	}
	ExposedHitCount = ExposedHits / 2;
}

void ADPEmberBoss::FailTooSoon()
{
	bFailing = true;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr)
	{
		Player->DisableInput(PC);
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCaught(NSLOCTEXT("DP", "MissionFailed", "MISSION FAILED"), TooSoonLine);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Ember was attacked on stage before the trance was broken: mission failed, back to the checkpoint"));
	GetWorldTimerManager().SetTimer(FailTimer, this, &ADPEmberBoss::FinishFail, 3.0f, false);
}

void ADPEmberBoss::FinishFail()
{
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCaught(FText::GetEmpty(), FText::GetEmpty());
	}
	UDPGameFlowLibrary::LoadQuickSave(this);
}

void ADPEmberBoss::ReceiveDPHit()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions)
	{
		return;
	}
	if (bFailing)
	{
		return;
	}
	if ((Phase == EDPEmberPhase::Performing || Phase == EDPEmberPhase::Speakers) && !Missions->IsCutscenePlaying())
	{
		FailTooSoon();       // she is still on stage with the crowd under her spell
		return;
	}
	if (Phase == EDPEmberPhase::Shielded)
	{
		const double Now = FPlatformTime::Seconds();
		if (Now >= NextShieldPulse)
		{
			// the pulse is ready: it bursts out and eats this shot
			NextShieldPulse = Now + ShieldPulseInterval;
			OnShieldHit();       // (the old red burst effect is no longer shown: the pink bubble and pulse are her shield now)
			StartPulse(FLinearColor(1.f, 0.12f, 0.75f), ShieldPulseRadius, false);
			if (ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				const FVector Away = Player->GetActorLocation() - GetActorLocation();
				if (ShieldPulsePush > 0.f && Away.Size() < ShieldPulseRadius)
				{
					Player->LaunchCharacter(Away.GetSafeNormal2D() * ShieldPulsePush + FVector(0.f, 0.f, ShieldPulsePush * 0.35f), true, true);
				}
			}
			return;
		}
		// between pulses: this one gets through
		if (++ShieldHitCount >= ShieldHits)
		{
			StartShieldBurst();          // the shield breaks: it bursts out in rings first, then phase 3
		}
	}
	else if (Phase == EDPEmberPhase::Speakers)
	{
		OnShieldHit();
	}
	else if (Phase == EDPEmberPhase::Exposed)
	{
		if (bPopShield)
		{
			OnShieldHit();           // her pop-up shield took it
			return;
		}
		if (++ExposedHitCount >= ExposedHits)
		{
			if (bRecovered)
			{
				bRecovered = false;                       // the mission is already on its capture step: just drop her again
				SetPhase(EDPEmberPhase::Weakened);
			}
			else
			{
				Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ExposedPhaseTag, 1);
			}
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
	const UDPStealthSubsystem* Stealth = UDPStealthSubsystem::Get(this);
	if (!Player || !FireballClass || bMoving || (Stealth && Stealth->IsPlayerHidden()))
	{
		return;          // she cannot aim at what she cannot see
	}
	FacePlayer();
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 120.f + FVector(0.f, 0.f, 60.f);
	const FRotator Aim = UKismetMathLibrary::FindLookAtRotation(Start, Player->GetActorLocation());
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AActor* Shot = GetWorld()->SpawnActor<AActor>(FireballClass, Start, Aim, Params))
	{
		Shot->Tags.AddUnique(TEXT("Attack:EmberFireball"));       // which row of the balance table this shot uses
	}
}

void ADPEmberBoss::Strum()
{
	if (!UGameplayStatics::GetPlayerPawn(this, 0) || bMoving)
	{
		return;
	}
	FacePlayer();
	OnStrum();
	if (StrumAnimation)
	{
		GetMesh()->PlayAnimation(StrumAnimation, false);
		const UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(StrumAnimation);
		GetWorldTimerManager().SetTimer(LoopTimer, this, &ADPEmberBoss::BackToLoop, Seq ? FMath::Clamp(Seq->GetPlayLength(), 0.3f, 1.8f) : 1.f, false);
	}
	WavesLeft = Phase == EDPEmberPhase::Exposed ? ExposedWaves : 1;
	GetWorldTimerManager().SetTimer(WaveTimer, this, &ADPEmberBoss::SendWave, 0.55f, true, 0.35f);
}

void ADPEmberBoss::BackToLoop()
{
	if (LoopAnimation)
	{
		GetMesh()->PlayAnimation(LoopAnimation, true);
	}
}

void ADPEmberBoss::SendWave()
{
	if (--WavesLeft <= 0)
	{
		GetWorldTimerManager().ClearTimer(WaveTimer);
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UWorld* World = GetWorld();
	if (!Player || !World)
	{
		return;
	}
	// it rolls along the floor Danny is over, from Ember towards him
	FVector Dir = Player->GetActorLocation() - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.Normalize())
	{
		Dir = GetActorForwardVector();
	}
	FVector Start = GetActorLocation() + Dir * 220.f;
	FHitResult Floor;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPEmberWave), false, this);
	Query.AddIgnoredActor(Player);
	const FVector Above(Start.X, Start.Y, FMath::Max(Start.Z, Player->GetActorLocation().Z) + 100.f);
	float FloorZ = Player->GetActorLocation().Z - 90.f;
	FHitResult UnderPlayer;
	if (World->LineTraceSingleByChannel(UnderPlayer, Player->GetActorLocation(), Player->GetActorLocation() - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query))
	{
		FloorZ = UnderPlayer.ImpactPoint.Z;
	}
	UClass* Class = WaveClass ? WaveClass.Get() : ADPEnergyWave::StaticClass();
	const float Half = Class->GetDefaultObject<ADPEnergyWave>()->Height * 0.5f;
	Start.Z = FloorZ + Half + 4.f;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	World->SpawnActor<ADPEnergyWave>(Class, Start, Dir.Rotation(), Params);
}

void ADPEmberBoss::WatchForInvisible()
{
	const UDPStealthSubsystem* Stealth = UDPStealthSubsystem::Get(this);
	if (!Stealth || !Stealth->IsPlayerHidden() || bPulsePending)
	{
		return;
	}
	bPulsePending = true;
	if (UGameInstance* GI = GetGameInstance())
	{
		UDPDialogueSubsystem* Dialogue = GI->GetSubsystem<UDPDialogueSubsystem>();
		if (Dialogue && !InvisibleDialogue.IsNone() && !Dialogue->IsPlaying())
		{
			Dialogue->PlayDialogue(InvisibleDialogue);
		}
	}
	GetWorldTimerManager().SetTimer(PulseTimer, this, &ADPEmberBoss::FirePulse, 1.4f, false);
}

void ADPEmberBoss::FirePulse()
{
	OnDisruptPulse();
	StartPulse(FLinearColor(0.1f, 0.45f, 1.f), 3500.f, true);
}

void ADPEmberBoss::ShieldOff()
{
	Shield->Deactivate();
}

// A glowing shell that grows out from her to RadiusCm.
void ADPEmberBoss::StartPulse(const FLinearColor& Colour, float RadiusCm, bool bShowsDanny)
{
	if (!Pulse)
	{
		Pulse = NewObject<UStaticMeshComponent>(this, TEXT("Pulse"));
		Pulse->SetupAttachment(GetRootComponent());
		Pulse->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pulse->SetCastShadow(false);
		Pulse->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Bosses/Ember/FX/M_EmberWave.M_EmberWave")))
		{
			Pulse->SetMaterial(0, Mat);
			Pulse->CreateAndSetMaterialInstanceDynamic(0);
		}
		Pulse->RegisterComponent();
	}
	if (UMaterialInstanceDynamic* Dyn = Cast<UMaterialInstanceDynamic>(Pulse->GetMaterial(0)))
	{
		Dyn->SetVectorParameterValue(TEXT("Colour"), Colour);
	}
	// the pink Niagara bubble grows with it (its sphere is 100 cm across, like the mesh)
	if (!PulseFX)
	{
		if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Ember/NS_EmberShieldPulse.NS_EmberShieldPulse")))
		{
			PulseFX = NewObject<UNiagaraComponent>(this, TEXT("PulseFX"));
			PulseFX->SetupAttachment(GetRootComponent());
			PulseFX->SetAutoActivate(false);
			PulseFX->SetAsset(FX);
			PulseFX->RegisterComponent();
		}
	}
	if (PulseFX)
	{
		PulseFX->SetWorldScale3D(FVector(0.5f));
		PulseFX->Activate(true);
	}
	bPulseShowsDanny = bShowsDanny;
	PulseTargetScale = RadiusCm / 50.f;          // the sphere mesh is 50 cm in radius
	PulseAge = 0.f;
	Pulse->SetVisibility(true);
	Pulse->SetWorldScale3D(FVector(0.5f));
	GetWorldTimerManager().SetTimer(PulseGrowTimer, this, &ADPEmberBoss::GrowPulse, 0.02f, true);
}

void ADPEmberBoss::GrowPulse()
{
	PulseAge += 0.02f;
	const float A = FMath::Clamp(PulseAge / 0.6f, 0.f, 1.f);
	Pulse->SetWorldScale3D(FVector(FMath::Lerp(0.5f, PulseTargetScale, A)));
	if (PulseFX) { PulseFX->SetWorldScale3D(FVector(FMath::Lerp(0.5f, PulseTargetScale, A))); }
	if (A >= 0.5f && bPulseShowsDanny && bPulsePending)
	{
		bPulsePending = false;
		if (UDPStealthSubsystem* Stealth = UDPStealthSubsystem::Get(this))
		{
			Stealth->ForceVisible(InvisibleCooldown);
		}
	}
	if (A >= 1.f)
	{
		Pulse->SetVisibility(false);
		if (PulseFX) { PulseFX->DeactivateImmediate(); }       // (Deactivate alone leaves any particle that never ends on screen)
		GetWorldTimerManager().ClearTimer(PulseGrowTimer);
	}
}

bool ADPEmberBoss::TryThermosCapture(AActor* Catcher)
{
	// once the pull-in has begun it counts, even if a line of dialogue or a call-out got in the way meanwhile
	if (!bCaptureStarted && (Phase != EDPEmberPhase::Weakened || !Capture->CanInteract(Catcher)))
	{
		return false;
	}
	bCaptureStarted = false;
	Capture->Interact(Catcher);
	return true;
}

bool ADPEmberBoss::CanThermosCapture(const AActor* Catcher) const
{
	return Phase == EDPEmberPhase::Weakened && Capture && Capture->CanInteract(Catcher);
}

// =====================================================================================================================
// When the shield breaks: rings burst out of her, then phase 3 (faster, pop-up shields, off the stage)
// =====================================================================================================================

void ADPEmberBoss::StartShieldBurst()
{
	SetPhase(EDPEmberPhase::ShieldBurst);
	Tags.AddUnique(TEXT("Immune"));                    // nothing lands while it bursts
	BurstOrigin = GetActorLocation() - FVector(0.f, 0.f, GetSimpleCollisionHalfHeight() - 60.f);
	RingsLeft = BurstRings;
	StartPulse(FLinearColor(1.f, 0.12f, 0.75f), 700.f, false);
	if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Layered/NS_EmberShieldBurst.NS_EmberShieldBurst")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, GetActorLocation());
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("EmberShieldBreak"), GetActorLocation(), true);
	UE_LOG(LogDannyPhantom, Log, TEXT("Ember's shield broke: %d rings"), BurstRings);
	FireBurstRing();
	GetWorldTimerManager().SetTimer(RingTimer, this, &ADPEmberBoss::FireBurstRing, BurstRingGap, true);
	GetWorldTimerManager().SetTimer(BurstTickTimer, this, &ADPEmberBoss::TickBurst, 0.02f, true);
	const float Last = BurstRingGap * (BurstRings - 1) + BurstRadius / FMath::Max(BurstRingSpeed, 100.f);
	GetWorldTimerManager().SetTimer(BurstEndTimer, this, &ADPEmberBoss::EndShieldBurst, Last + 0.2f, false);
}

void ADPEmberBoss::FireBurstRing()
{
	if (RingsLeft-- <= 0)
	{
		GetWorldTimerManager().ClearTimer(RingTimer);
		return;
	}
	UStaticMesh* RingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FX/Ember/SM_EmberBurstRing.SM_EmberBurstRing"));
	if (!RingMesh)
	{
		RingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	}
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	M->SetStaticMesh(RingMesh);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->SetUsingAbsoluteLocation(true);
	M->SetUsingAbsoluteRotation(true);
	M->SetUsingAbsoluteScale(true);
	M->SetupAttachment(GetRootComponent());
	M->RegisterComponent();
	M->SetWorldLocation(BurstOrigin);
	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Powers/Shields/MI_Shield_Ember.MI_Shield_Ember")))
	{
		M->SetMaterial(0, Look);
	}
	FRing& R = Rings.AddDefaulted_GetRef();
	R.Mesh = M;
	R.Radius = 60.f;
	UGameSoundLibrary::PlayGameSound(this, TEXT("EmberShieldBurst"), GetActorLocation(), true);
}

void ADPEmberBoss::TickBurst()
{
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const float Step = BurstRingSpeed * 0.02f;
	for (int32 i = Rings.Num() - 1; i >= 0; --i)
	{
		FRing& R = Rings[i];
		UStaticMeshComponent* M = R.Mesh.Get();
		const float Before = R.Radius;
		R.Radius += Step;
		if (!M || R.Radius > BurstRadius)
		{
			if (M) { M->DestroyComponent(); }
			Rings.RemoveAt(i);
			continue;
		}
		// the ring mesh is 50 cm across its centre line at scale 1; it stays about a metre tall
		M->SetWorldScale3D(FVector(R.Radius / 50.f, R.Radius / 50.f, 14.f));
		if (Player && !R.bHitDanny)
		{
			const FVector To = Player->GetActorLocation() - BurstOrigin;
			const float Flat = To.Size2D();
			if (Flat >= Before - 40.f && Flat <= R.Radius + 40.f && FMath::Abs(To.Z) < 450.f)
			{
				R.bHitDanny = true;
				UDPCombatSubsystem::HurtPlayerUnblockable(this, TEXT("EmberShieldBurst"));
				UDPCombatSubsystem::StripPlayerPowers(this);
				if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this))
				{
					Combat->Flash(Player, FLinearColor(1.f, 0.2f, 0.75f), 0.25f);
					Combat->JoltCamera(0.6f);
				}
				Player->LaunchCharacter(To.GetSafeNormal2D() * 500.f + FVector(0.f, 0.f, 220.f), true, true);
			}
		}
	}
	if (Rings.Num() == 0 && RingsLeft <= 0)
	{
		GetWorldTimerManager().ClearTimer(BurstTickTimer);
	}
}

void ADPEmberBoss::EndShieldBurst()
{
	GetWorldTimerManager().ClearTimer(RingTimer);
	GetWorldTimerManager().ClearTimer(BurstTickTimer);
	for (FRing& R : Rings) { if (R.Mesh.IsValid()) { R.Mesh->DestroyComponent(); } }
	Rings.Reset();
	Tags.Remove(TEXT("Immune"));
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, ShieldPhaseTag))
		{
			Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ShieldPhaseTag, 1);     // phase 3 follows from the mission
			return;
		}
	}
	SetPhase(EDPEmberPhase::Exposed);        // (outside the mission's step, e.g. a test: straight on)
}

void ADPEmberBoss::PopShield()
{
	if (Phase != EDPEmberPhase::Exposed || !Bubble)
	{
		return;
	}
	bPopShield = true;
	Tags.AddUnique(TEXT("Immune"));
	Bubble->SetVisibility(true);
	if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(Bubble->GetMaterial(0)))
	{
		D->SetVectorParameterValue(TEXT("Colour"), FLinearColor(1.f, 0.18f, 0.75f, 1.f));
		D->SetScalarParameterValue(TEXT("Opacity"), 1.f);
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("EmberShieldPop"), GetActorLocation(), true);
	GetWorldTimerManager().SetTimer(PopEndTimer, this, &ADPEmberBoss::EndPopShield, PopShieldSeconds, false);
}

void ADPEmberBoss::EndPopShield()
{
	if (!bPopShield)
	{
		return;
	}
	bPopShield = false;
	Tags.Remove(TEXT("Immune"));
	if (Bubble && Phase != EDPEmberPhase::Shielded && Phase != EDPEmberPhase::Speakers)
	{
		Bubble->SetVisibility(false);
	}
}

TArray<FVector> ADPEmberBoss::FindSpots() const
{
	TArray<FVector> Spots;
	TArray<AActor*> Tagged;
	for (int32 i = 1; i <= 12; ++i)
	{
		Tagged.Reset();
		UGameplayStatics::GetAllActorsWithTag(this, FName(*FString::Printf(TEXT("EmberSpot%02d"), i)), Tagged);
		for (const AActor* A : Tagged) { Spots.Add(A->GetActorLocation()); }
	}
	if (Spots.Num() > 0)
	{
		return Spots;
	}
	// none placed: a ring of spots round the stage, on whatever ground is there
	for (int32 i = 0; i < 8; ++i)
	{
		const float Angle = i * PI / 4.f;
		const FVector Top = StageSpot + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * SpotRingRadius + FVector(0.f, 0.f, 400.f);
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(EmberSpot), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Top, Top - FVector(0.f, 0.f, 4000.f), ECC_WorldStatic, Query))
		{
			Spots.Add(Hit.ImpactPoint + FVector(0.f, 0.f, GetSimpleCollisionHalfHeight() + 5.f));
		}
	}
	return Spots;
}

void ADPEmberBoss::LeaveStage()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const TArray<FVector> Spots = FindSpots();
	if (!Player || Spots.Num() == 0)
	{
		bLeftStage = true;       // nowhere to go: she fights from where she is
		return;
	}
	// off the stage on the side nearest Danny, but not on top of him
	FVector Best = Spots[0];
	float BestScore = TNumericLimits<float>::Max();
	for (const FVector& S : Spots)
	{
		const float D = FVector::Dist2D(S, Player->GetActorLocation());
		const float Score = FMath::Abs(D - 1100.f);
		if (Score < BestScore) { BestScore = Score; Best = S; }
	}
	bLeftStage = true;
	StopMoving();
	if (JumpAnimation)
	{
		GetMesh()->PlayAnimation(JumpAnimation, false);
	}
	const FVector Flat = Best - GetActorLocation();
	const float Time = 0.9f;
	LaunchCharacter(FVector(Flat.X / Time, Flat.Y / Time, 650.f), true, true);
	UGameSoundLibrary::PlayGameSound(this, TEXT("EmberJump"), GetActorLocation(), true);
	GetWorldTimerManager().SetTimer(LandTimer, this, &ADPEmberBoss::BackToLoop, 1.2f, false);
	GetWorldTimerManager().SetTimer(RelocateTimer, this, &ADPEmberBoss::Relocate, FMath::FRandRange(RelocateEveryMin, RelocateEveryMax), false);
	UE_LOG(LogDannyPhantom, Log, TEXT("Ember jumps off the stage"));
}

void ADPEmberBoss::Relocate()
{
	if (Phase != EDPEmberPhase::Exposed)
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	TArray<FVector> Spots = FindSpots();
	// somewhere not next to Danny and not where she is now
	Spots.RemoveAll([&](const FVector& S) { return (Player && FVector::Dist2D(S, Player->GetActorLocation()) < 800.f) || FVector::Dist2D(S, GetActorLocation()) < 500.f; });
	if (Spots.Num() > 0)
	{
		MoveTarget = Spots[FMath::RandRange(0, Spots.Num() - 1)];
		bMoving = true;
		MoveAge = 0.f;
		if (RunAnimation) { GetMesh()->PlayAnimation(RunAnimation, true); }
		GetWorldTimerManager().SetTimer(MoveTimer, this, &ADPEmberBoss::TickMove, 0.03f, true);
	}
	GetWorldTimerManager().SetTimer(RelocateTimer, this, &ADPEmberBoss::Relocate, FMath::FRandRange(RelocateEveryMin, RelocateEveryMax), false);
}

void ADPEmberBoss::TickMove()
{
	MoveAge += 0.03f;
	FVector To = MoveTarget - GetActorLocation();
	To.Z = 0.f;
	if (To.Size() < 120.f || MoveAge > 5.f)
	{
		StopMoving();
		FacePlayer();
		return;
	}
	AddMovementInput(To.GetSafeNormal(), 1.f);
	SetActorRotation(FRotator(0.f, To.Rotation().Yaw, 0.f));
}

void ADPEmberBoss::StopMoving()
{
	GetWorldTimerManager().ClearTimer(MoveTimer);
	if (!bMoving)
	{
		return;
	}
	bMoving = false;
	GetCharacterMovement()->StopMovementImmediately();
	BackToLoop();
}
