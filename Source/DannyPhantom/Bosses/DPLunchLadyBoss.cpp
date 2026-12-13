#include "Bosses/DPLunchLadyBoss.h"

#include "Audio/SndGameSound.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace
{
	UMaterialInterface* GlowMaterial() { return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash")); }
	UStaticMesh* Shape(const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name)); }

	bool ReadBool(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}
}

// ---- ADPFoodOrb -----------------------------------------------------------------------------------------------

ADPFoodOrb::ADPFoodOrb()
{
	PrimaryActorTick.bCanEverTick = true;
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	RootComponent = Ball;
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetCastShadow(false);
	InitialLifeSpan = 16.f;
}

void ADPFoodOrb::Launch(float InSpeed, const FLinearColor& Colour)
{
	Speed = InSpeed;
	Start = GetActorLocation();
	Ball->SetStaticMesh(Shape(TEXT("Sphere")));
	if (UMaterialInterface* Glow = GlowMaterial())
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, this);
		D->SetVectorParameterValue(TEXT("Colour"), Colour);
		Ball->SetMaterial(0, D);
	}
	SetActorScale3D(FVector(0.05f));
	UGameSoundLibrary::PlayGameSound(this, TEXT("OrbRise"), Start, true);
}

void ADPFoodOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Age < 0.9f)
	{
		// rising off the table: easy to see coming
		const float A = Age / 0.9f;
		SetActorLocation(Start + FVector(0.f, 0.f, 150.f * A));
		SetActorScale3D(FVector(FMath::Lerp(0.05f, 0.42f, A)));
		return;
	}
	if (!Player)
	{
		return;
	}
	const FVector Chest = Player->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const FVector To = (Chest - GetActorLocation()).GetSafeNormal();
	Dir = Dir.IsNearlyZero() ? To : FMath::VInterpNormalRotationTo(Dir, To, DeltaSeconds, 35.f);      // drifts after him, gently
	SetActorLocation(GetActorLocation() + Dir * Speed * DeltaSeconds);
	SetActorRotation(FRotator(0.f, Age * 120.f, Age * 70.f));
	if (FVector::Dist(GetActorLocation(), Chest) < 75.f)
	{
		if (ReadBool(Player, TEXT("isBlocking?")))
		{
			UGameSoundLibrary::PlayGameSound(this, TEXT("ShieldBlock"), GetActorLocation(), true);
			if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(Player, FLinearColor(0.4f, 0.8f, 1.f), 0.12f); }
		}
		else
		{
			UDPCombatSubsystem::DealAttack(this, Player, TEXT("LunchLadyOrb"), this);
		}
		Destroy();
	}
}

// ---- ADPLunchLadyBoss -----------------------------------------------------------------------------------------

ADPLunchLadyBoss::ADPLunchLadyBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetCharacterMovement()->GravityScale = 0.f;
	GetCharacterMovement()->DefaultLandMovementMode = MOVE_Flying;

	Apron = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Apron"));
	Apron->SetupAttachment(GetCapsuleComponent());
	Apron->SetRelativeLocation(FVector(26.f, 0.f, -5.f));
	Apron->SetRelativeScale3D(FVector(0.08f, 0.62f, 0.95f));
	Apron->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Cap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cap"));
	Cap->SetupAttachment(GetCapsuleComponent());
	Cap->SetRelativeLocation(FVector(0.f, 0.f, 92.f));
	Cap->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.16f));
	Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Capture = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Capture"));
	Capture->InteractTag = CaptureTag;
	Capture->PromptText = NSLOCTEXT("DP", "CaptureLunchLady", "Capture the Lunch Lady with the thermos");
	Capture->bOnlyDuringObjective = true;
	Capture->InteractRadius = 450.f;
	Tags.Add(TEXT("Enemy"));
}

void ADPLunchLadyBoss::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Capture->InteractTag = CaptureTag;
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Apron->SetStaticMesh(Shape(TEXT("Cube")));
	Cap->SetStaticMesh(Shape(TEXT("Cylinder")));
	if (UMaterialInterface* White = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Placeholder/MI_PH_White.MI_PH_White")))
	{
		Apron->SetMaterial(0, White);
		Cap->SetMaterial(0, White);
	}
	if (UMaterialInterface* Glow = GlowMaterial())
	{
		// a faint dinner-lady green over the borrowed ghost body
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, this);
		D->SetVectorParameterValue(TEXT("Colour"), FLinearColor(0.55f, 0.75f, 0.35f));
		D->SetScalarParameterValue(TEXT("Strength"), 0.35f);
		GetMesh()->SetOverlayMaterial(D);
	}
	// where the floor is under her, for when she sits down
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPLunchFloor), false, this);
	FloorZ = GetWorld()->LineTraceSingleByChannel(Hit, Home, Home - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query) ? Hit.ImpactPoint.Z : Home.Z - 200.f;
	for (int32 i = 0; i < 6; ++i)
	{
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Dazed%d"), i));
		S->SetupAttachment(GetRootComponent());
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		S->SetCastShadow(false);
		S->SetStaticMesh(Shape(TEXT("Sphere")));
		if (UMaterialInterface* Glow = GlowMaterial())
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, this);
			D->SetVectorParameterValue(TEXT("Colour"), i % 2 ? FLinearColor(1.f, 0.9f, 0.3f) : FLinearColor(0.6f, 1.f, 0.5f));
			S->SetMaterial(0, D);
		}
		S->SetRelativeScale3D(FVector(0.1f));
		S->SetVisibility(false);
		S->RegisterComponent();
		Sparkles.Add(S);
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPLunchLadyBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.AddDynamic(this, &ADPLunchLadyBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.AddDynamic(this, &ADPLunchLadyBoss::HandleMissionEvent);
	}
	SetPhase(EDPLunchPhase::Hidden);
	UpdatePhase();
}

void ADPLunchLadyBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RecoverTimer);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPLunchLadyBoss::HandleObjectiveChanged);
		Missions->OnMissionStarted.RemoveDynamic(this, &ADPLunchLadyBoss::HandleMissionEvent);
		Missions->OnMissionCompleted.RemoveDynamic(this, &ADPLunchLadyBoss::HandleMissionEvent);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPLunchLadyBoss::HandleObjectiveChanged(int32) { UpdatePhase(); }
void ADPLunchLadyBoss::HandleMissionEvent(UDPMissionData*) { UpdatePhase(); }

void ADPLunchLadyBoss::UpdatePhase()
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const bool bFight = Missions && Missions->IsCurrentObjective(EDPObjectiveType::Custom, FightTag);
	const bool bCapture = Missions && Missions->IsCurrentObjective(EDPObjectiveType::Interact, CaptureTag);
	if (bFight)
	{
		if (Phase == EDPLunchPhase::Hidden)
		{
			Health = 100.f;
			Wave = 0;
			bRecovered = false;
			StartBarrage();
		}
	}
	else if (bCapture)
	{
		if (Phase == EDPLunchPhase::Hidden)
		{
			Health = CapturePoint;          // a reload on the capture step: she is still worn out
			SetPhase(EDPLunchPhase::Weakened);
		}
	}
	else
	{
		SetPhase(EDPLunchPhase::Hidden);
	}
}

void ADPLunchLadyBoss::StartBarrage()
{
	++Wave;
	OrbsLeft = FMath::Min(3 + 2 * Wave, 13);
	NextOrb = 1.2f;
	SetPhase(EDPLunchPhase::Barrage);
	static const TCHAR* Lines[] = { TEXT("LL_Barrage1"), TEXT("LL_Barrage2"), TEXT("LL_Barrage3") };
	Say(Lines[(Wave - 1) % 3]);
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (Progress && !Progress->HasStoryFlag(TEXT("Tip_LunchShield")))
	{
		Progress->SetStoryFlag(TEXT("Tip_LunchShield"));
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ShowTip(NSLOCTEXT("DP", "LunchShieldTip", "Food is flying! Raise your shield (left trigger, or F) to knock it away. She can't be hurt while she throws. Wait until she stops to catch her breath, then attack."), 14.f);
		}
	}
}

void ADPLunchLadyBoss::SetPhase(EDPLunchPhase NewPhase)
{
	if (NewPhase == Phase)
	{
		return;
	}
	const EDPLunchPhase Old = Phase;
	Phase = NewPhase;
	PhaseTime = 0.f;
	const bool bVisible = Phase != EDPLunchPhase::Hidden;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	for (UStaticMeshComponent* S : Sparkles) { if (S) { S->SetVisibility(Phase == EDPLunchPhase::Tired || Phase == EDPLunchPhase::Weakened); } }
	GetWorldTimerManager().ClearTimer(RecoverTimer);
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Phase == EDPLunchPhase::Hidden || Phase == EDPLunchPhase::Weakened)
	{
		for (const TWeakObjectPtr<ADPFoodOrb>& O : Orbs) { if (O.IsValid()) { O->Destroy(); } }      // the food drops when she stops
		Orbs.Reset();
	}
	if (Missions)
	{
		if (Phase == EDPLunchPhase::Tired)
		{
			Missions->ShowCallout(NSLOCTEXT("DP", "LunchOpen", "SHE'S WIDE OPEN - ATTACK!"), NSLOCTEXT("DP", "LunchOpenHow", "Hit her before she gets her breath back"), FLinearColor(1.f, 0.85f, 0.2f));
		}
		else if (Phase == EDPLunchPhase::Weakened)
		{
			Missions->ShowCallout(NSLOCTEXT("DP", "CaptureLunchBig", "CAPTURE THE LUNCH LADY"), NSLOCTEXT("DP", "CaptureLunchHow", "She's worn out - use the Fenton Thermos before she recovers"));
			GetWorldTimerManager().SetTimer(RecoverTimer, this, &ADPLunchLadyBoss::Recover, CaptureWindow, false);
		}
		else if (Old == EDPLunchPhase::Tired || Old == EDPLunchPhase::Weakened)
		{
			Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Lunch Lady phase: %s (health %.0f, barrage %d)"), *UEnum::GetValueAsString(Phase), Health, Wave);
}

void ADPLunchLadyBoss::SpawnOrb()
{
	if (OrbSpawns.Num() == 0)
	{
		OrbSpawns.Add(Home - FVector(0.f, 0.f, 120.f));
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	// the tables nearest Danny, so the food comes from around him and not only from behind her
	FVector From = OrbSpawns[FMath::RandRange(0, OrbSpawns.Num() - 1)];
	if (Player)
	{
		float Best = TNumericLimits<float>::Max();
		for (int32 Try = 0; Try < 3; ++Try)
		{
			const FVector P = OrbSpawns[FMath::RandRange(0, OrbSpawns.Num() - 1)];
			const float D = FVector::DistSquared2D(P, Player->GetActorLocation());
			if (D > FMath::Square(350.f) && D < Best) { Best = D; From = P; }
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADPFoodOrb* Orb = GetWorld()->SpawnActor<ADPFoodOrb>(ADPFoodOrb::StaticClass(), From, FRotator::ZeroRotator, Params))
	{
		static const FLinearColor Foods[] = { FLinearColor(1.f, 0.55f, 0.1f), FLinearColor(0.55f, 1.f, 0.25f), FLinearColor(1.f, 0.9f, 0.3f), FLinearColor(1.f, 0.3f, 0.25f) };
		Orb->Launch(FMath::Min(FirstOrbSpeed + OrbSpeedStep * (Wave - 1), MaxOrbSpeed), Foods[FMath::RandRange(0, 3)]);
		Orbs.Add(Orb);
	}
}

void ADPLunchLadyBoss::ReceiveScaledHit(float Scale)
{
	UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this);
	if (Phase != EDPLunchPhase::Tired)
	{
		if (Combat && Phase == EDPLunchPhase::Barrage) { Combat->Flash(this, FLinearColor(0.6f, 0.6f, 0.6f), 0.1f); }      // shrugs it off while she throws
		return;
	}
	static float BossScale = -1.f;
	if (BossScale < 0.f)
	{
		BossScale = 1.f;
		GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("DamageToBosses"), BossScale, GGameIni);
	}
	Health -= DamagePerHit * FMath::Max(Scale, 0.f) * BossScale;
	if (Combat) { Combat->Flash(this, FLinearColor::White, 0.12f); }
	if (Health <= CapturePoint)
	{
		Health = CapturePoint;
		SetPhase(EDPLunchPhase::Weakened);
		Say(TEXT("LL_Worn"));
		if (!bRecovered)
		{
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, FightTag, 1);      // on to the capture step
			}
		}
	}
}

void ADPLunchLadyBoss::NotifyCaptureStarted()
{
	bCaptureStarted = true;
	GetWorldTimerManager().ClearTimer(RecoverTimer);
}

void ADPLunchLadyBoss::Recover()
{
	if (Phase != EDPLunchPhase::Weakened || bCaptureStarted)
	{
		return;
	}
	Health = 35.f;
	// back to the fight step as well, so the checkpoint does not say she was beaten
	UDPMissionSubsystem* RewindMissions = UDPMissionSubsystem::Get(this);
	bRecovered = !(RewindMissions && RewindMissions->RewindToObjective(EDPObjectiveType::Custom, FightTag));
	if (ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FVector Away = Player->GetActorLocation() - GetActorLocation();
		if (Away.Size() < 700.f)
		{
			Player->LaunchCharacter(Away.GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 300.f), true, true);
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("The Lunch Lady got her second wind: she has to be worn down again"));
	StartBarrage();
}

bool ADPLunchLadyBoss::CanThermosCapture(const AActor* Catcher) const
{
	return Phase == EDPLunchPhase::Weakened && Capture && Capture->CanInteract(Catcher);
}

bool ADPLunchLadyBoss::TryThermosCapture(AActor* Catcher)
{
	if (!bCaptureStarted && !CanThermosCapture(Catcher))
	{
		return false;
	}
	bCaptureStarted = false;
	Capture->Interact(Catcher);
	return true;
}

void ADPLunchLadyBoss::Say(const TCHAR* Scene) const
{
	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
	if (Dialogue && !Dialogue->IsPlaying())
	{
		Dialogue->PlayDialogue(Scene);
	}
}

void ADPLunchLadyBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	PhaseTime += DeltaSeconds;
	const bool bBar = Phase != EDPLunchPhase::Hidden;
	if (bBar || bBarShown)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->SetBossBar(bBar ? NSLOCTEXT("DP", "LunchLadyName", "THE LUNCH LADY") : FText::GetEmpty(), Health / 100.f, FMath::Clamp(Wave, 1, 4), 4);
		}
		bBarShown = bBar;
	}
	if (Phase == EDPLunchPhase::Hidden)
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player)
	{
		const FVector To = Player->GetActorLocation() - GetActorLocation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, To.Rotation().Yaw, 0.f), DeltaSeconds, 4.f));
	}
	// floats over the counter while she throws, sits on the floor when she is tired or beaten
	const bool bDown = Phase == EDPLunchPhase::Tired || Phase == EDPLunchPhase::Weakened;
	const float GroundZ = FloorZ + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.8f;
	const float WantZ = bDown ? GroundZ : Home.Z + FMath::Sin(Age * 1.6f) * 18.f;
	FVector Loc = GetActorLocation();
	Loc.X = FMath::FInterpTo(Loc.X, Home.X, DeltaSeconds, 2.f);
	Loc.Y = FMath::FInterpTo(Loc.Y, Home.Y, DeltaSeconds, 2.f);
	Loc.Z = FMath::FInterpTo(Loc.Z, WantZ, DeltaSeconds, bDown ? 6.f : 2.5f);
	SetActorLocation(Loc);
	// the dazed ring over her head
	const float HeadZ = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 40.f;
	for (int32 i = 0; i < Sparkles.Num(); ++i)
	{
		if (UStaticMeshComponent* S = Sparkles[i])
		{
			const float A = Age * 3.4f + i * (2.f * PI / FMath::Max(Sparkles.Num(), 1));
			S->SetRelativeLocation(FVector(FMath::Cos(A) * 46.f, FMath::Sin(A) * 46.f, HeadZ + FMath::Sin(Age * 4.f + i) * 8.f));
		}
	}
	Orbs.RemoveAll([](const TWeakObjectPtr<ADPFoodOrb>& O) { return !O.IsValid(); });
	if (Phase == EDPLunchPhase::Barrage)
	{
		NextOrb -= DeltaSeconds;
		if (OrbsLeft > 0 && NextOrb <= 0.f)
		{
			SpawnOrb();
			--OrbsLeft;
			NextOrb = FMath::Max(0.35f, 1.15f - 0.15f * Wave);         // each barrage comes thicker
		}
		// all thrown and the last ones gone (or long enough): she has to stop for breath
		if (OrbsLeft == 0 && (Orbs.Num() == 0 || NextOrb < -6.f))
		{
			SetPhase(EDPLunchPhase::Tired);
			static const TCHAR* Lines[] = { TEXT("LL_Tired1"), TEXT("LL_Tired2") };
			Say(Lines[Wave % 2]);
		}
	}
	else if (Phase == EDPLunchPhase::Tired && PhaseTime >= TiredSeconds)
	{
		StartBarrage();
	}
}
