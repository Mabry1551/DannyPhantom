#include "World/DPIndoorFlightComponent.h"

#include "Combat/DPCombatSubsystem.h"

#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"
#include "Core/DPPowerLibrary.h"
#include "Core/DPStealthSubsystem.h"

UDPIndoorFlightComponent::UDPIndoorFlightComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UDPIndoorFlightComponent::BeginPlay()
{
	Super::BeginPlay();
	StrafeSign = FMath::RandBool() ? 1.f : -1.f;
	Bob = FMath::FRandRange(0.f, 6.f);
	if (const UWorld* World = GetWorld())
	{
		NextShot = World->GetTimeSeconds() + FMath::FRandRange(1.2f, 2.2f);
		NextFlip = World->GetTimeSeconds() + FMath::FRandRange(3.f, 6.f);
	}
}

void UDPIndoorFlightComponent::UseOutdoorSettings()
{
	FlySpeed = 560.f;
	PreferredDistance = 520.f;
	HoverHeight = 40.f;
	NoticeDistance = 7000.f;
	ShotEvery = FVector2D(0.9f, 1.6f);
	MinHeightAboveGround = 110.f;
	bFleeWhenWeak = true;
}

bool UDPIndoorFlightComponent::StatCall(const TCHAR* Function, double In, double& Out) const
{
	return UDPPowerLibrary::CallStat(GetOwner(), Function, TEXT("NewEnumerator0"), In, Out);
}

void UDPIndoorFlightComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Ghost = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Player = PC ? PC->GetPawn() : nullptr;
	UCharacterMovementComponent* Move = Ghost ? Ghost->GetCharacterMovement() : nullptr;
	if (!Player || !Move)
	{
		return;
	}
	// this component steers; the behaviour tree waits
	if (AAIController* AI = Cast<AAIController>(Ghost->GetController()))
	{
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			if (Brain->IsRunning())
			{
				Brain->StopLogic(TEXT("Indoor flight"));
				AI->StopMovement();
			}
		}
	}
	if (Move->MovementMode == MOVE_None)
	{
		return;          // stunned by a hit; the ghost's own Blueprint ends the stun
	}
	if (Move->MovementMode != MOVE_Flying)
	{
		Move->SetMovementMode(MOVE_Flying);
	}
	Move->MaxFlySpeed = FlySpeed;
	Move->BrakingDecelerationFlying = 700.f;
	Move->bOrientRotationToMovement = false;
	Ghost->bUseControllerRotationYaw = false;

	const float Now = World->GetTimeSeconds();
	const FVector Loc = Ghost->GetActorLocation();
	// invisible Danny: it only knows where he was, and wanders about looking
	const UDPStealthSubsystem* Stealth = UDPStealthSubsystem::Get(this);
	const bool bLost = Stealth && Stealth->IsPlayerHidden();
	if (bLost)
	{
		if (Now >= NextFlip)
		{
			NextFlip = Now + FMath::FRandRange(1.5f, 3.f);
			SearchSpot = Stealth->GetLastKnownLocation() + FVector(FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(0.f, 120.f));
		}
		Move->MaxFlySpeed = FlySpeed * 0.6f;
		FVector To = SearchSpot - Loc;
		if (To.SizeSquared() > FMath::Square(80.f))
		{
			Ghost->AddMovementInput(To.GetSafeNormal());
			Ghost->SetActorRotation(FMath::RInterpTo(Ghost->GetActorRotation(), FRotator(0.f, To.Rotation().Yaw, 0.f), DeltaTime, 4.f));
		}
		NextShot = FMath::Max(NextShot, Now + 1.f);
		return;
	}
	const FVector PlayerLoc = Player->GetActorLocation();
	const FVector Flat(PlayerLoc.X - Loc.X, PlayerLoc.Y - Loc.Y, 0.f);
	const float Dist = Flat.Size();
	if (Dist > NoticeDistance)
	{
		return;
	}
	const FVector Dir = Dist > 1.f ? Flat / Dist : Ghost->GetActorForwardVector();

	// how hurt is it?
	bool bFlee = false;
	bool bFading = false;
	if (bFleeWhenWeak)
	{
		HealthCheckIn -= DeltaTime;
		if (HealthCheckIn <= 0.f)
		{
			HealthCheckIn = 0.25f;
			double Health = 0.0;
			if (StatCall(TEXT("Stat Check"), 0.0, Health))
			{
				if (StartHealth <= 0.f) { StartHealth = FMath::Max(1.f, static_cast<float>(Health)); }
				HealthShare = static_cast<float>(Health) / StartHealth;
				if (HealthShare <= FadeBelow)
				{
					// it has had enough: it drifts off and fades out by itself
					double Unused = 0.0;
					const double Drain = StartHealth * FadeBelow / FMath::Max(1.f, FadeSeconds) * 0.25;
					StatCall(TEXT("Subtract Value"), Drain, Unused);
					if (Health - Drain <= 0.0)
					{
						UE_LOG(LogDannyPhantom, Log, TEXT("%s faded away after running"), *Ghost->GetName());
						Ghost->Destroy();
						return;
					}
				}
			}
		}
		bFlee = HealthShare <= FleeBelow;
		bFading = HealthShare <= FadeBelow;
	}
	if (Now >= NextFlip)
	{
		StrafeSign = -StrafeSign;
		NextFlip = Now + FMath::FRandRange(3.f, 6.f);
	}
	const FVector Tangent(-Dir.Y * StrafeSign, Dir.X * StrafeSign, 0.f);
	const float Radial = FMath::Clamp((Dist - PreferredDistance) / 200.f, -1.f, 1.f);
	FVector Want = Dir * Radial + Tangent * 0.75f;
	if (bFlee)
	{
		Want = -Dir + Tangent * 0.25f;          // straight away from Danny, with a little weave
		Move->MaxFlySpeed = FlySpeed * (bFading ? 0.55f : 1.15f);
	}

	if (LeashRadius > 0.f)
	{
		// it keeps to its patch: at the edge it will not go further out, and outside it comes straight back
		const FVector Out(Loc.X - LeashCentre.X, Loc.Y - LeashCentre.Y, 0.f);
		const float Far = Out.Size();
		if (Far > LeashRadius)
		{
			Want = -Out / Far;
		}
		else if (Far > LeashRadius * 0.9f && FVector::DotProduct(Want, Out) > 0.f)
		{
			const FVector N = Out / Far;
			Want -= N * FVector::DotProduct(Want, N);
		}
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPIndoorFlight), false, Ghost);
	Query.AddIgnoredActor(Player);
	// feel for walls ahead and slide off them
	FHitResult Hit;
	const FVector Ahead = Want.GetSafeNormal2D();
	if (!Ahead.IsNearlyZero() && World->SweepSingleByChannel(Hit, Loc, Loc + Ahead * 150.f, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(38.f), Query))
	{
		StrafeSign = -StrafeSign;
		NextFlip = Now + FMath::FRandRange(2.f, 4.f);
		Want = Dir * Radial * 0.4f + FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f) * 0.9f;
	}
	Bob += DeltaTime;
	float TargetZ = PlayerLoc.Z + HoverHeight + FMath::Sin(Bob * 1.7f) * 22.f;
	FHitResult Ground;
	if (World->LineTraceSingleByChannel(Ground, Loc, Loc - FVector(0.f, 0.f, 6000.f), ECC_WorldStatic, Query))
	{
		TargetZ = FMath::Max(TargetZ, Ground.ImpactPoint.Z + MinHeightAboveGround);
	}
	Want.Z = FMath::Clamp((TargetZ - Loc.Z) / 120.f, -1.f, 1.f);
	Ghost->AddMovementInput(Want.GetClampedToMaxSize(1.f));

	const FRotator Face(0.f, (bFlee ? -Dir : Dir).Rotation().Yaw, 0.f);
	Ghost->SetActorRotation(FMath::RInterpTo(Ghost->GetActorRotation(), Face, DeltaTime, 7.f));

	if (bWindingUp && Now >= FireAt)
	{
		// the warning glow is over: shoot
		bWindingUp = false;
		NextShot = Now + FMath::FRandRange(ShotEvery.X, FMath::Max(ShotEvery.X, ShotEvery.Y));
		UFunction* Fn = (bFlee || FireEvent.IsNone()) ? nullptr : Ghost->FindFunction(FireEvent);
		if (Fn && Fn->NumParms == 0)
		{
			Ghost->ProcessEvent(Fn, nullptr);
		}
	}
	else if (!bWindingUp && Now >= NextShot && !bFlee)
	{
		UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this);
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, Loc, PlayerLoc, ECC_Visibility, Query);
		if (bBlocked)
		{
			NextShot = Now + FMath::FRandRange(ShotEvery.X, FMath::Max(ShotEvery.X, ShotEvery.Y));
		}
		else if (Combat && !Combat->RequestShot(Ghost))
		{
			NextShot = Now + FMath::FRandRange(0.3f, 0.7f);       // another ghost has just fired: wait for a turn
		}
		else
		{
			bWindingUp = true;
			FireAt = Now + 0.45f;
			if (Combat) { Combat->Flash(Ghost, FLinearColor(1.f, 0.45f, 0.05f), 0.45f); }
		}
	}
}
