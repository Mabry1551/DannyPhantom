#include "Bosses/DPTechnusBoss.h"

#include "Animation/AnimSequenceBase.h"
#include "Audio/SndGameSound.h"
#include "Bosses/DPRobotSpider.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* BlinkFX = TEXT("/Game/FX/Layered/NS_TechnusBlink.NS_TechnusBlink");
	FText BossName() { return NSLOCTEXT("DP", "TechnusName", "Technus"); }
}

ADPTechnusBoss::ADPTechnusBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCharacterMovement()->GravityScale = 0.f;
	GetCharacterMovement()->DefaultLandMovementMode = MOVE_Flying;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/Characters/Technus/SK_Technus.SK_Technus"));
	if (Model.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(Model.Object);
	}
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> Idle(TEXT("/Game/Characters/Technus/Animations/A_Technus_Idle.A_Technus_Idle"));
	if (Idle.Succeeded()) { IdleAnimation = Idle.Object; }
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> Cast(TEXT("/Game/Characters/Technus/Animations/A_Technus_Cast.A_Technus_Cast"));
	if (Cast.Succeeded()) { CastAnimation = Cast.Object; }
	Capture = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Capture"));
	Capture->InteractTag = CaptureTag;
	Capture->PromptText = NSLOCTEXT("DP", "CaptureTechnus", "Catch Technus with the thermos");
	Capture->bOnlyDuringObjective = true;
	Capture->InteractRadius = 450.f;
	Tags.Add(TEXT("Enemy"));
	Tags.Add(TEXT("Boss"));
}

void ADPTechnusBoss::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Capture->InteractTag = CaptureTag;
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPTechnusBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.AddDynamic(this, &ADPTechnusBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.AddDynamic(this, &ADPTechnusBoss::HandleMissionEvent);
	}
	Phase = EDPTechnusPhase::Taunting;    // force SetPhase to apply
	SetPhase(EDPTechnusPhase::Hidden);
	UpdatePhase();
}

void ADPTechnusBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (FTimerHandle* T : { &SpawnTimer, &AttackTimer, &BoltTimer, &RecoverTimer, &LoopTimer }) { GetWorldTimerManager().ClearTimer(*T); }
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPTechnusBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.RemoveDynamic(this, &ADPTechnusBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.RemoveDynamic(this, &ADPTechnusBoss::HandleMissionEvent);
		if (Phase != EDPTechnusPhase::Hidden) { Missions->SetBossBar(FText::GetEmpty(), 0.f); }
	}
	for (const TWeakObjectPtr<ADPRobotSpider>& S : Alive) { if (S.IsValid()) { S->Destroy(); } }
	Super::EndPlay(EndPlayReason);
}

void ADPTechnusBoss::HandleObjectiveChanged(int32) { UpdatePhase(); }
void ADPTechnusBoss::HandleMissionEvent(UDPMissionData*) { UpdatePhase(); }

void ADPTechnusBoss::UpdatePhase()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (!Active || Active->MissionId != MissionId)
	{
		SetPhase(EDPTechnusPhase::Hidden);
		return;
	}
	const bool bFight = Missions->IsCurrentObjective(EDPObjectiveType::Custom, FightTag);
	const bool bCapture = Missions->IsCurrentObjective(EDPObjectiveType::Interact, CaptureTag);
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (bCapture && (Phase == EDPTechnusPhase::Destroyed || (Progress && Progress->HasStoryFlag(TEXT("TechnusDestroyed")))))
	{
		// nothing left to catch: the capture step is over at once
		TWeakObjectPtr<ADPTechnusBoss> Weak(this);
		const FName Tag = CaptureTag;
		GetWorldTimerManager().SetTimerForNextTick([Weak, Tag]()
		{
			if (UDPMissionSubsystem* M = Weak.IsValid() ? UDPMissionSubsystem::Get(Weak.Get()) : nullptr) { M->ReportObjectiveEvent(EDPObjectiveType::Interact, Tag, 1); }
		});
		return;
	}
	if (Phase == EDPTechnusPhase::Destroyed)
	{
		return;
	}
	if (bFight)
	{
		if (Phase == EDPTechnusPhase::Hidden) { SetPhase(EDPTechnusPhase::Taunting); }
	}
	else if (bCapture)
	{
		if (Phase == EDPTechnusPhase::Hidden || Phase == EDPTechnusPhase::Fighting || Phase == EDPTechnusPhase::Taunting)
		{
			Health = FMath::Min(Health, WeakenAt);        // a reload on the capture step: he is still worn down
			SetPhase(EDPTechnusPhase::Weakened);
		}
	}
	else
	{
		SetPhase(EDPTechnusPhase::Hidden);
	}
}

void ADPTechnusBoss::SetPhase(EDPTechnusPhase NewPhase)
{
	if (NewPhase == Phase)
	{
		return;
	}
	const EDPTechnusPhase Old = Phase;
	Phase = NewPhase;
	const bool bVisible = Phase != EDPTechnusPhase::Hidden && Phase != EDPTechnusPhase::Destroyed;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	GetWorldTimerManager().ClearTimer(SpawnTimer);
	GetWorldTimerManager().ClearTimer(AttackTimer);
	GetWorldTimerManager().ClearTimer(BoltTimer);
	GetWorldTimerManager().ClearTimer(RecoverTimer);
	ShockRadius = -1.f;
	ShockWindup = 0.f;
	if (ShockRing) { ShockRing->SetVisibility(false); }
	Tags.Remove(TEXT("Immune"));
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Old == EDPTechnusPhase::Weakened && Missions) { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }
	switch (Phase)
	{
	case EDPTechnusPhase::Hidden:
		for (const TWeakObjectPtr<ADPRobotSpider>& S : Alive) { if (S.IsValid()) { S->Destroy(); } }
		Alive.Reset();
		SetActorLocation(Home);
		Health = 100.f;
		SpidersSpawned = 0;
		SpidersBeaten = 0;
		if (Missions && Old != EDPTechnusPhase::Hidden) { Missions->SetBossBar(FText::GetEmpty(), 0.f); }
		break;
	case EDPTechnusPhase::Taunting:
	{
		Tags.AddUnique(TEXT("Immune"));                 // behind a wall of static until his machines are gone
		Health = 100.f;
		SpidersSpawned = 0;
		SpidersBeaten = 0;
		const TArray<FVector> Spots = FindSpots();
		const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		if (Player && Spots.Num() > 0)
		{
			FVector Far = Spots[0];
			for (const FVector& S : Spots) { if (FVector::Dist(S, Player->GetActorLocation()) > FVector::Dist(Far, Player->GetActorLocation())) { Far = S; } }
			SetActorLocation(Far);
		}
		GetWorldTimerManager().SetTimer(SpawnTimer, this, &ADPTechnusBoss::SpawnSpider, SpiderEvery, true, 1.2f);
		Say(TEXT("Technus_Taunt"));
		if (Missions)
		{
			Missions->ShowTip(NSLOCTEXT("DP", "TipTechnusSpiders", "Technus is hiding behind his machines. Smash the robot spiders first. If they jump on you, dash, go intangible or punch to throw them off."));
		}
		break;
	}
	case EDPTechnusPhase::Fighting:
		GetWorldTimerManager().SetTimer(AttackTimer, this, &ADPTechnusBoss::Attack, AttackEvery, true, 1.5f);
		HurtSinceBlink = 0.f;
		Say(TEXT("Technus_Fight"));
		break;
	case EDPTechnusPhase::Weakened:
		if (Missions)
		{
			Missions->ShowCallout(NSLOCTEXT("DP", "CatchTechnusBig", "CATCH TECHNUS"), NSLOCTEXT("DP", "CatchTechnusHow", "Use the thermos. Keep beaming him and he will be destroyed instead."), FLinearColor(0.3f, 1.f, 0.4f));
			Missions->ShowTip(NSLOCTEXT("DP", "TipTechnusCatch", "Catch him with the thermos: the Fentons' lab computer could use what is in his head. If you destroy him there will be nothing to upload, and the shops will never open."));
		}
		Say(TEXT("Technus_Weak"));
		GetWorldTimerManager().SetTimer(RecoverTimer, this, &ADPTechnusBoss::Recover, CaptureWindow, false);
		break;
	default:
		break;
	}
	PlayLoop();
	UpdateBar();
	UE_LOG(LogDannyPhantom, Log, TEXT("Technus phase: %s (health %.0f)"), *UEnum::GetValueAsString(Phase), Health);
}

void ADPTechnusBoss::UpdateBar()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions || Phase == EDPTechnusPhase::Hidden || Phase == EDPTechnusPhase::Destroyed)
	{
		return;
	}
	if (Phase == EDPTechnusPhase::Taunting)
	{
		// full and protected; the pips are the machines still to smash
		Missions->SetBossBar(NSLOCTEXT("DP", "TechnusProtected", "Technus (protected by his machines)"), 1.f, SpiderTotal - SpidersBeaten, SpiderTotal);
		return;
	}
	Missions->SetBossBar(BossName(), FMath::Clamp(Health / 100.f, 0.f, 1.f));
}

void ADPTechnusBoss::PlayLoop()
{
	if (IdleAnimation)
	{
		GetMesh()->PlayAnimation(IdleAnimation, true);
	}
}

void ADPTechnusBoss::Say(const TCHAR* Scene)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		UDPDialogueSubsystem* Dialogue = GI->GetSubsystem<UDPDialogueSubsystem>();
		// never cut off a scene the mission is playing (his entrance); being destroyed is the one line that always plays
		if (Dialogue && (!Dialogue->IsPlaying() || FCString::Strcmp(Scene, TEXT("Technus_Destroyed")) == 0)) { Dialogue->PlayDialogue(FName(Scene)); }
	}
}

TArray<FVector> ADPTechnusBoss::FindSpots() const
{
	TArray<FVector> Spots;
	TArray<AActor*> Tagged;
	for (int32 i = 1; i <= 12; ++i)
	{
		Tagged.Reset();
		UGameplayStatics::GetAllActorsWithTag(this, FName(*FString::Printf(TEXT("TechnusSpot%02d"), i)), Tagged);
		for (const AActor* A : Tagged) { Spots.Add(A->GetActorLocation()); }
	}
	if (Spots.Num() == 0)
	{
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = i * PI / 3.f;
			Spots.Add(Home + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 1300.f);
		}
	}
	return Spots;
}

void ADPTechnusBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Phase == EDPTechnusPhase::Hidden || Phase == EDPTechnusPhase::Destroyed)
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	if (!bBlinking)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, (Player->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f), DeltaSeconds, 5.f));
	}
	// the blink: he folds to a thin green line, vanishes, and unfolds at the new spot
	if (bBlinking)
	{
		BlinkClock += DeltaSeconds;
		const float Fold = BlinkClock < 0.15f ? 1.f - BlinkClock / 0.15f : (BlinkClock < 0.45f ? 0.f : FMath::Min(1.f, (BlinkClock - 0.45f) / 0.15f));
		GetMesh()->SetRelativeScale3D(FVector(FMath::Max(Fold, 0.03f), FMath::Max(Fold, 0.03f), 1.f + (1.f - Fold) * 0.3f));
		if (BlinkClock >= 0.3f && GetActorLocation() != BlinkTo)
		{
			SetActorLocation(BlinkTo);
			if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, BlinkFX)) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, BlinkTo); }
		}
		if (BlinkClock >= 0.6f) { FinishBlink(); }
	}
	else if ((Phase == EDPTechnusPhase::Taunting || Phase == EDPTechnusPhase::Fighting) && FVector::Dist(Player->GetActorLocation(), GetActorLocation()) < BlinkDistance)
	{
		BlinkAway();          // too close: he is gone before Danny reaches him
	}
	// the floor shock: a warning glow at his feet, then a ring that rolls out along the floor
	if (ShockWindup > 0.f)
	{
		ShockWindup -= DeltaSeconds;
		if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(0.3f, 1.f, 0.4f), 0.05f); }
		if (ShockWindup <= 0.f)
		{
			ShockRadius = 80.f;
			bShockHit = false;
			UGameSoundLibrary::PlayGameSound(this, TEXT("TechnusShock"), GetActorLocation(), true);
		}
	}
	if (ShockRadius > 0.f && ShockRing)
	{
		const float Before = ShockRadius;
		ShockRadius += 1500.f * DeltaSeconds;
		ShockRing->SetVisibility(true);
		ShockRing->SetWorldLocation(ShockOrigin);
		ShockRing->SetWorldScale3D(FVector(ShockRadius / 50.f, ShockRadius / 50.f, 6.f));
		const FVector To = Player->GetActorLocation() - ShockOrigin;
		const ACharacter* Char = Cast<ACharacter>(Player);
		const bool bOnFloor = Char && Char->GetCharacterMovement() && Char->GetCharacterMovement()->IsMovingOnGround();
		if (!bShockHit && bOnFloor && To.Size2D() >= Before - 50.f && To.Size2D() <= ShockRadius + 50.f && FMath::Abs(To.Z) < 250.f)
		{
			bShockHit = true;            // jumping or flying over it is the way through
			UDPCombatSubsystem::DealAttack(this, Player, TEXT("TechnusShock"), this);
		}
		if (ShockRadius > 1400.f)
		{
			ShockRadius = -1.f;
			ShockRing->SetVisibility(false);
		}
	}
}

void ADPTechnusBoss::BlinkAway()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const TArray<FVector> Spots = FindSpots();
	if (!Player || Spots.Num() == 0)
	{
		return;
	}
	FVector Far = Spots[0];
	for (const FVector& S : Spots) { if (FVector::Dist(S, Player->GetActorLocation()) > FVector::Dist(Far, Player->GetActorLocation())) { Far = S; } }
	if (FVector::Dist(Far, GetActorLocation()) < 200.f)
	{
		return;
	}
	bBlinking = true;
	BlinkClock = 0.f;
	BlinkTo = Far;
	HurtSinceBlink = 0.f;
	if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, BlinkFX)) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, GetActorLocation()); }
	UGameSoundLibrary::PlayGameSound(this, TEXT("TechnusBlink"), GetActorLocation(), true);
}

void ADPTechnusBoss::FinishBlink()
{
	bBlinking = false;
	GetMesh()->SetRelativeScale3D(FVector(1.f));
}

void ADPTechnusBoss::SpawnSpider()
{
	Alive.RemoveAll([](const TWeakObjectPtr<ADPRobotSpider>& S) { return !S.IsValid(); });
	if (SpidersSpawned >= SpiderTotal)
	{
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		return;
	}
	if (Alive.Num() >= MaxSpidersAlive)
	{
		return;
	}
	// the school's computers wake up one after another; each one that wakes turns into a spider
	TArray<AActor*> Sources;
	UGameplayStatics::GetAllActorsWithTag(this, TEXT("TechnusSpawn"), Sources);
	FVector At = Home + FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0.f);
	if (Sources.Num() > 0)
	{
		AActor* Source = Sources[SpawnIndex++ % Sources.Num()];
		At = Source->GetActorLocation() + FVector(0.f, 0.f, 40.f);
		if (!Source->IsHidden())
		{
			Source->SetActorHiddenInGame(true);       // the machine itself has become the spider
			Source->SetActorEnableCollision(false);
		}
	}
	// stand it on the floor
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SpiderFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 200.f), At - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query))
	{
		At = Hit.ImpactPoint + FVector(0.f, 0.f, 40.f);
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ADPRobotSpider* Spider = GetWorld()->SpawnActorDeferred<ADPRobotSpider>(ADPRobotSpider::StaticClass(), FTransform(FRotator::ZeroRotator, At), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Spider)
	{
		Spider->Look = SpidersSpawned % 3;
		UGameplayStatics::FinishSpawningActor(Spider, FTransform(FRotator::ZeroRotator, At));
		Spider->OnGone.AddUObject(this, &ADPTechnusBoss::SpiderGone);
		Alive.Add(Spider);
		++SpidersSpawned;
		if (CastAnimation) { GetMesh()->PlayAnimation(CastAnimation, false); GetWorldTimerManager().SetTimer(LoopTimer, this, &ADPTechnusBoss::PlayLoop, 1.2f, false); }
	}
}

void ADPTechnusBoss::SpiderGone(ADPRobotSpider* Spider)
{
	++SpidersBeaten;
	UpdateBar();
	if (Phase == EDPTechnusPhase::Taunting && SpidersBeaten >= SpiderTotal)
	{
		SetPhase(EDPTechnusPhase::Fighting);      // his machines are scrap: now he has to fight himself
	}
}

void ADPTechnusBoss::Attack()
{
	if (bBlinking || Phase != EDPTechnusPhase::Fighting)
	{
		return;
	}
	if (CastAnimation) { GetMesh()->PlayAnimation(CastAnimation, false); GetWorldTimerManager().SetTimer(LoopTimer, this, &ADPTechnusBoss::PlayLoop, 1.2f, false); }
	if (FMath::FRand() < 0.65f)
	{
		BoltsLeft = 3;
		GetWorldTimerManager().SetTimer(BoltTimer, this, &ADPTechnusBoss::FireBolt, 0.3f, true, 0.35f);
	}
	else
	{
		StartShock();
	}
}

void ADPTechnusBoss::FireBolt()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UClass* ShotClass = LoadClass<AActor>(nullptr, TEXT("/Game/Powers/EctoBallPlasmius/BP_PlasmiusOrb.BP_PlasmiusOrb_C"));
	if (--BoltsLeft < 0 || !Player || !ShotClass)
	{
		GetWorldTimerManager().ClearTimer(BoltTimer);
		return;
	}
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 110.f + FVector(0.f, 0.f, 50.f);
	const FVector Target = Player->GetActorLocation() + Player->GetVelocity() * 0.2f;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AActor* Shot = GetWorld()->SpawnActor<AActor>(ShotClass, Start, UKismetMathLibrary::FindLookAtRotation(Start, Target), Params))
	{
		Shot->Tags.AddUnique(TEXT("Attack:TechnusBolt"));
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("TechnusBolt"), GetActorLocation(), true);
}

void ADPTechnusBoss::StartShock()
{
	if (!ShockRing)
	{
		ShockRing = NewObject<UStaticMeshComponent>(this, TEXT("ShockRing"));
		ShockRing->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FX/Ember/SM_EmberBurstRing.SM_EmberBurstRing")));
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Bosses/Technus/FX/MI_Shield_Technus.MI_Shield_Technus"))) { ShockRing->SetMaterial(0, M); }
		ShockRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShockRing->SetCastShadow(false);
		ShockRing->SetUsingAbsoluteLocation(true);
		ShockRing->SetUsingAbsoluteScale(true);
		ShockRing->SetupAttachment(GetRootComponent());
		ShockRing->RegisterComponent();
		ShockRing->SetVisibility(false);
	}
	// the ring starts from the floor under him
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TechnusFloor), false, this);
	ShockOrigin = GetActorLocation() - FVector(0.f, 0.f, 90.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), GetActorLocation() - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query))
	{
		ShockOrigin = Hit.ImpactPoint + FVector(0.f, 0.f, 20.f);
	}
	ShockWindup = 0.8f;
	UGameSoundLibrary::PlayGameSound(this, TEXT("TechnusCharge"), GetActorLocation(), true);
}

bool ADPTechnusBoss::TakePlayerHit(float Damage, FName Attack, AActor* Causer)
{
	if (Phase != EDPTechnusPhase::Fighting && Phase != EDPTechnusPhase::Weakened)
	{
		return false;
	}
	const bool bBeam = Attack == TEXT("EctoBeam");
	if (!bBeam && !bSaidBeamTip)
	{
		bSaidBeamTip = true;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ShowTip(NSLOCTEXT("DP", "TipTechnusBeam", "That barely scratched him. He is made of electricity: the Ecto Beam is what really hurts Technus."));
		}
	}
	const float Lost = Damage * (bBeam ? 1.f : OtherDamageScale);
	Health -= Lost;
	HurtSinceBlink += Lost;
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(0.6f, 1.f, 0.6f), 0.08f); }
	if (Phase == EDPTechnusPhase::Fighting && Health <= WeakenAt)
	{
		Health = WeakenAt;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, FightTag))
			{
				Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, FightTag, 1);     // the capture step follows
			}
		}
		SetPhase(EDPTechnusPhase::Weakened);
		return true;
	}
	if (Phase == EDPTechnusPhase::Weakened && Health <= 0.f)
	{
		Explode();
		return true;
	}
	if (Phase == EDPTechnusPhase::Fighting && HurtSinceBlink >= 30.f)
	{
		BlinkAway();
	}
	UpdateBar();
	return true;
}

void ADPTechnusBoss::Recover()
{
	if (Phase != EDPTechnusPhase::Weakened || bCaptureStarted)
	{
		return;
	}
	Health = 45.f;
	UE_LOG(LogDannyPhantom, Log, TEXT("Technus shook it off: he has to be worn down again"));
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions || !Missions->RewindToObjective(EDPObjectiveType::Custom, FightTag))
	{
		SetPhase(EDPTechnusPhase::Fighting);
	}
}

void ADPTechnusBoss::Explode()
{
	const FVector At = GetActorLocation();
	if (UNiagaraSystem* Burst = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Layered/NS_TechnusBurst.NS_TechnusBurst")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Burst, At);
	}
	if (UNiagaraSystem* Smoke = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Layered/NS_TechnusSmoke.NS_TechnusSmoke")))
	{
		if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Smoke, At - FVector(0.f, 0.f, 60.f)))
		{
			TWeakObjectPtr<UNiagaraComponent> Weak(C);
			FTimerHandle Stop;
			GetWorld()->GetTimerManager().SetTimer(Stop, [Weak]() { if (Weak.IsValid()) { Weak->Deactivate(); } }, 10.f, false);     // the smoke thins out after ten seconds
		}
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("TechnusExplode"), At, true);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(1.2f); }
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this)) { Progress->SetStoryFlag(TEXT("TechnusDestroyed")); }
	UE_LOG(LogDannyPhantom, Log, TEXT("Technus was destroyed (no capture, no upload: the shops stay closed)"));
	SetPhase(EDPTechnusPhase::Destroyed);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->SetBossBar(FText::GetEmpty(), 0.f);
		Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
		if (Missions->IsCurrentObjective(EDPObjectiveType::Interact, CaptureTag))
		{
			Missions->ReportObjectiveEvent(EDPObjectiveType::Interact, CaptureTag, 1);
		}
	}
	Say(TEXT("Technus_Destroyed"));
}

bool ADPTechnusBoss::CanThermosCapture(const AActor* Catcher) const
{
	return Phase == EDPTechnusPhase::Weakened && Capture && Capture->CanInteract(Catcher);
}

void ADPTechnusBoss::NotifyCaptureStarted()
{
	bCaptureStarted = true;
	GetWorldTimerManager().ClearTimer(RecoverTimer);
}

bool ADPTechnusBoss::TryThermosCapture(AActor* Catcher)
{
	if (!bCaptureStarted && !CanThermosCapture(Catcher))
	{
		return false;
	}
	bCaptureStarted = false;
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this)) { Progress->SetStoryFlag(TEXT("TechnusCaught")); }
	Capture->Interact(Catcher);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->SetBossBar(FText::GetEmpty(), 0.f);
		Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
	}
	return true;
}
