#include "Bosses/DPRobotSpider.h"

#include "Audio/SndGameSound.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPMissionSubsystem.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

TArray<TWeakObjectPtr<ADPRobotSpider>> ADPRobotSpider::Latched;
TWeakObjectPtr<ADPRobotSpider> ADPRobotSpider::Leaper;
float ADPRobotSpider::NoLatchUntil = -100.f;
float ADPRobotSpider::BaseWalk = -1.f;
float ADPRobotSpider::BaseFly = -1.f;

namespace
{
	const FLinearColor TechGreen(0.25f, 1.f, 0.35f);

	UStaticMeshComponent* Part(AActor* Owner, USceneComponent* Parent, const TCHAR* Shape, const TCHAR* Material, const FVector& Loc, const FVector& Size)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Material)) { C->SetMaterial(0, M); }
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->SetupAttachment(Parent);
		C->SetRelativeLocation(Loc);
		C->SetRelativeScale3D(Size / 100.f);           // the basic shapes are 100 cm
		C->RegisterComponent();
		return C;
	}

	UStaticMeshComponent* Glow(AActor* Owner, USceneComponent* Parent, const TCHAR* Shape, const FVector& Loc, const FVector& Size, float Strength)
	{
		UStaticMeshComponent* C = Part(Owner, Parent, Shape, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash"), Loc, Size);
		C->SetCastShadow(false);
		if (UMaterialInstanceDynamic* D = C->CreateAndSetMaterialInstanceDynamic(0))
		{
			D->SetVectorParameterValue(TEXT("Colour"), TechGreen);
			D->SetScalarParameterValue(TEXT("Strength"), Strength);
		}
		return C;
	}

	bool PlayerFlag(const AActor* Player, const TCHAR* Name)
	{
		const FBoolProperty* P = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Player);
	}
}

ADPRobotSpider::ADPRobotSpider()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 26.f);
	GetMesh()->SetVisibility(false);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->MaxWalkSpeed = 430.f;
	Move->AirControl = 0.1f;
	Move->bOrientRotationToMovement = false;
	Move->GravityScale = 1.4f;
	Tags.Add(TEXT("Enemy"));
}

void ADPRobotSpider::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	BuildBody();
	BodyRoot->SetRelativeScale3D(FVector(0.05f));
	SetState(EState::Spawning);
	if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Layered/NS_TechnusBlink.NS_TechnusBlink")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, GetActorLocation(), FRotator::ZeroRotator, FVector(0.5f));
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderWake"), GetActorLocation(), true);
}

void ADPRobotSpider::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const bool bWasLatched = Latched.Contains(this);
	Latched.RemoveAll([this](const TWeakObjectPtr<ADPRobotSpider>& S) { return !S.IsValid() || S.Get() == this; });
	if (Leaper.Get() == this) { Leaper = nullptr; }
	if (bWasLatched)
	{
		UpdatePlayerSlow(Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)));
		UpdateCallout(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPRobotSpider::BuildBody()
{
	BodyRoot = NewObject<USceneComponent>(this, TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetRootComponent());
	BodyRoot->RegisterComponent();
	const TCHAR* Metal = TEXT("/Game/Materials/Placeholder/MI_PH_Metal.MI_PH_Metal");
	const TCHAR* Shell = TEXT("/Game/Materials/Placeholder/MI_PH_White.MI_PH_White");
	switch (Look % 3)
	{
	case 0:      // an old monitor: a deep box with a glowing face
		BodyHalf = FVector(26.f, 30.f, 22.f);
		Part(this, BodyRoot, TEXT("Cube"), Shell, FVector(0.f, 0.f, 8.f), BodyHalf * 2.f);
		Glows.Add(Glow(this, BodyRoot, TEXT("Cube"), FVector(BodyHalf.X + 0.5f, 0.f, 10.f), FVector(1.f, 48.f, 32.f), 8.f));
		break;
	case 1:      // a computer tower: tall and narrow, with a light strip
		BodyHalf = FVector(30.f, 14.f, 30.f);
		Part(this, BodyRoot, TEXT("Cube"), Metal, FVector(0.f, 0.f, 16.f), BodyHalf * 2.f);
		Glows.Add(Glow(this, BodyRoot, TEXT("Cube"), FVector(BodyHalf.X + 0.5f, 0.f, 30.f), FVector(1.f, 6.f, 34.f), 10.f));
		break;
	default:     // a keyboard: long and flat, its keys lit
		BodyHalf = FVector(16.f, 42.f, 7.f);
		Part(this, BodyRoot, TEXT("Cube"), Metal, FVector(0.f, 0.f, 0.f), BodyHalf * 2.f);
		Glows.Add(Glow(this, BodyRoot, TEXT("Cube"), FVector(0.f, 0.f, BodyHalf.Z + 0.5f), FVector(26.f, 76.f, 1.f), 5.f));
		break;
	}
	Glows.Add(Glow(this, BodyRoot, TEXT("Sphere"), FVector(BodyHalf.X + 3.f, 0.f, BodyHalf.Z + 14.f), FVector(10.f), 18.f));      // the eye
	for (int32 i = 0; i < 12; ++i)
	{
		LegParts.Add(Part(this, BodyRoot, TEXT("Cylinder"), Metal, FVector::ZeroVector, FVector(4.f, 4.f, 30.f)));
	}
}

void ADPRobotSpider::SetState(EState NewState)
{
	State = NewState;
	StateTime = 0.f;
}

void ADPRobotSpider::PoseLegs(float DeltaSeconds)
{
	// six legs, three each side; each is two pieces from the hip to the knee to the foot on the ground
	const float Speed = GetVelocity().Size2D();
	WalkPhase += DeltaSeconds * (State == EState::Latched ? 14.f : 3.f + Speed / 35.f);
	const float Ground = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	auto Place = [](UStaticMeshComponent* C, const FVector& A, const FVector& B)
	{
		const FVector Line = B - A;
		C->SetRelativeLocation(A + Line * 0.5f);
		C->SetRelativeRotation(FRotationMatrix::MakeFromZ(Line.GetSafeNormal()).Rotator());
		C->SetRelativeScale3D(FVector(0.045f, 0.045f, Line.Size() / 100.f));
	};
	for (int32 i = 0; i < 6; ++i)
	{
		const float Side = i < 3 ? -1.f : 1.f;
		const float Along = ((i % 3) - 1) * BodyHalf.X * 0.85f;
		const float Step = FMath::Sin(WalkPhase + (i % 2) * PI + (i % 3) * 0.7f);
		const FVector Hip(Along, Side * BodyHalf.Y, 4.f);
		const FVector Foot(Along * 1.4f + Step * 12.f, Side * (BodyHalf.Y + 42.f), State == EState::Leap ? -6.f : Ground + FMath::Max(0.f, Step) * 10.f);
		const FVector Knee = (Hip + Foot) * 0.5f + FVector(0.f, Side * 8.f, 26.f);
		if (LegParts.IsValidIndex(i * 2 + 1))
		{
			Place(LegParts[i * 2], Hip, Knee);
			Place(LegParts[i * 2 + 1], Knee, Foot);
		}
	}
}

void ADPRobotSpider::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	LeapCooldown -= DeltaSeconds;
	PoseLegs(DeltaSeconds);
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	FVector To = Player->GetActorLocation() - GetActorLocation();
	const float Dist = To.Size2D();
	To.Z = 0.f;
	switch (State)
	{
	case EState::Spawning:
		BodyRoot->SetRelativeScale3D(FVector(FMath::Min(1.f, 0.05f + StateTime / 0.35f)));
		if (StateTime >= 0.35f) { SetState(EState::Crawl); }
		break;
	case EState::Crawl:
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, 6.f));
		if (Dist > 90.f) { AddMovementInput(To.GetSafeNormal(), 1.f); }
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SpiderSight), false, this);
		Query.AddIgnoredActor(Player);
		const bool bSees = !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Player->GetActorLocation(), ECC_Visibility, Query);
		// one leaper at a time, and only when it can see him
		if (LeapCooldown <= 0.f && Dist > LeapMin && Dist < LeapMax && bSees && !Leaper.IsValid() && Now >= NoLatchUntil && Latched.Num() < 3)
		{
			Leaper = this;
			SetState(EState::Crouch);
			UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderWhine"), GetActorLocation(), true);
		}
		break;
	}
	case EState::Crouch:
		// the tell: it squats and its lights flare
		BodyRoot->SetRelativeScale3D(FVector(1.1f, 1.1f, FMath::Lerp(1.f, 0.6f, FMath::Min(StateTime / 0.4f, 1.f))));
		SetActorRotation(To.Rotation());
		for (UStaticMeshComponent* G : Glows)
		{
			if (UMaterialInstanceDynamic* D = G ? Cast<UMaterialInstanceDynamic>(G->GetMaterial(0)) : nullptr) { D->SetScalarParameterValue(TEXT("Strength"), 25.f + 40.f * StateTime); }
		}
		if (StateTime >= 0.4f)
		{
			// an arc that comes down where he is now (plus a little of where he is heading)
			const float T = 0.7f;
			const float G = -GetWorld()->GetGravityZ() * GetCharacterMovement()->GravityScale;
			const FVector Target = Player->GetActorLocation() + Player->GetVelocity() * 0.25f;
			const FVector D = Target - GetActorLocation();
			LaunchCharacter(FVector(D.X / T, D.Y / T, D.Z / T + 0.5f * G * T), true, true);
			BodyRoot->SetRelativeScale3D(FVector(1.f));
			SetState(EState::Leap);
			UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderLeap"), GetActorLocation(), true);
		}
		break;
	case EState::Leap:
		if (FVector::Dist(GetActorLocation(), Player->GetActorLocation()) < 115.f)
		{
			TryLatch(Player);
		}
		else if (StateTime > 2.f)
		{
			SetState(EState::Stuck);
		}
		break;
	case EState::Stuck:
	case EState::Stunned:
		if (Leaper.Get() == this) { Leaper = nullptr; }
		if (StateTime >= (State == EState::Stuck ? 1.f : 1.5f))
		{
			LeapCooldown = FMath::FRandRange(1.2f, 2.5f);
			SetState(EState::Crawl);
		}
		break;
	case EState::Latched:
		// shaken off by going intangible (all), by a dash (the newest one) or by a punch (TakePlayerHit)
		if (PlayerFlag(Player, TEXT("isIntangible?")))
		{
			Throw(true);
			break;
		}
		if (UDPCombatSubsystem::LastDashTime > LatchedAt && Latched.Num() > 0 && Latched.Last().Get() == this)
		{
			Throw(true);
			break;
		}
		BiteClock += DeltaSeconds;
		if (BiteClock >= 1.f)
		{
			BiteClock = 0.f;
			UDPCombatSubsystem::DealAttack(this, Player, TEXT("SpiderBite"), this);
			UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderBite"), GetActorLocation(), true);
		}
		break;
	}
}

void ADPRobotSpider::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (State == EState::Leap)
	{
		if (Leaper.Get() == this) { Leaper = nullptr; }
		SetState(EState::Stuck);      // a miss leaves it stuck where it came down for a moment
		UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderLand"), GetActorLocation(), true);
	}
}

void ADPRobotSpider::TryLatch(ACharacter* Player)
{
	if (Leaper.Get() == this) { Leaper = nullptr; }
	const float Now = GetWorld()->GetTimeSeconds();
	if (Latched.Num() >= 3 || Now < NoLatchUntil || PlayerFlag(Player, TEXT("isIntangible?")))
	{
		LaunchCharacter(-GetVelocity() * 0.3f + FVector(0.f, 0.f, 250.f), true, true);
		SetState(EState::Stuck);
		return;
	}
	UDPCombatSubsystem::DealAttack(this, Player, TEXT("SpiderLeap"), this);
	// three places on him: back, chest and leg, kept to the sides so they never hide the view
	static const FVector Slots[3] = { FVector(-30.f, 18.f, 30.f), FVector(28.f, -20.f, 10.f), FVector(-6.f, 26.f, -45.f) };
	Slot = Latched.Num();
	Latched.Add(this);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_None);
	SetActorEnableCollision(false);
	AttachToComponent(Player->GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	SetActorRelativeLocation(Slots[Slot % 3]);
	SetActorRelativeRotation(FRotator(0.f, Slot == 1 ? 180.f : 90.f, Slot == 2 ? 70.f : 0.f));
	BodyRoot->SetRelativeScale3D(FVector(0.7f));
	LatchedAt = Now;
	BiteClock = 0.f;
	SetState(EState::Latched);
	UpdatePlayerSlow(Player);
	UpdateCallout(this);
	UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderLatch"), GetActorLocation(), true);
}

void ADPRobotSpider::Throw(bool bHard)
{
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Latched.RemoveAll([this](const TWeakObjectPtr<ADPRobotSpider>& S) { return !S.IsValid() || S.Get() == this; });
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	SetActorEnableCollision(true);
	BodyRoot->SetRelativeScale3D(FVector(1.f));
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	const FVector Away = Player ? (GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
	LaunchCharacter(Away * (bHard ? 700.f : 400.f) + FVector(0.f, 0.f, 380.f), true, true);
	NoLatchUntil = GetWorld()->GetTimeSeconds() + 1.5f;      // a moment's grace: nothing can latch straight back on
	SetState(EState::Stunned);
	UpdatePlayerSlow(Player);
	UpdateCallout(this);
	UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderThrown"), GetActorLocation(), true);
}

bool ADPRobotSpider::TakePlayerHit(float Damage, FName Attack, AActor* Causer)
{
	if (State == EState::Spawning)
	{
		return false;
	}
	Health -= Damage;
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(1.f, 1.f, 1.f), 0.1f); }
	if (Health <= 0.f)
	{
		Die();
		return true;
	}
	if (State == EState::Latched)
	{
		Throw(true);
	}
	return true;
}

void ADPRobotSpider::Die()
{
	if (State == EState::Latched)
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Layered/NS_SpiderBreak.NS_SpiderBreak")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, GetActorLocation());
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("SpiderBreak"), GetActorLocation(), true);
	OnGone.Broadcast(this);
	Destroy();
}

int32 ADPRobotSpider::NumLatched()
{
	Latched.RemoveAll([](const TWeakObjectPtr<ADPRobotSpider>& S) { return !S.IsValid(); });
	return Latched.Num();
}

void ADPRobotSpider::UpdatePlayerSlow(ACharacter* Player)
{
	UCharacterMovementComponent* Move = Player ? Player->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		return;
	}
	const int32 Count = NumLatched();
	if (Count > 0 && BaseWalk < 0.f)
	{
		BaseWalk = Move->MaxWalkSpeed;
		BaseFly = Move->MaxFlySpeed;
	}
	if (BaseWalk > 0.f)
	{
		const float Scale = 1.f - 0.15f * Count;          // each one on him slows him a little
		Move->MaxWalkSpeed = BaseWalk * Scale;
		Move->MaxFlySpeed = BaseFly * Scale;
	}
	if (Count == 0)
	{
		BaseWalk = -1.f;
		BaseFly = -1.f;
	}
}

void ADPRobotSpider::UpdateCallout(const UObject* Context)
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(Context);
	if (!Missions)
	{
		return;
	}
	if (NumLatched() > 0)
	{
		Missions->ShowCallout(NSLOCTEXT("DP", "SpidersOn", "SHAKE THEM OFF"), NSLOCTEXT("DP", "SpidersHow", "Dash, go intangible, or punch them off"), FLinearColor(0.3f, 1.f, 0.4f));
	}
	else
	{
		Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
	}
}
