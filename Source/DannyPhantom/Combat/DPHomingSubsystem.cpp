#include "Combat/DPHomingSubsystem.h"

#include "Components/PrimitiveComponent.h"
#include "Core/DPPowerLibrary.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarDPHoming(TEXT("DP.Homing"), 1, TEXT("1: the player's shots curve toward a target. 0: they fly straight."));
static TAutoConsoleVariable<int32> CVarDPAimFix(TEXT("DP.AimFix"), 1, TEXT("1: each shot is pointed at the spot under the reticle as it appears. 0: left as the Blueprint fired it."));
static TAutoConsoleVariable<float> CVarDPHomingScale(TEXT("DP.HomingScale"), 1.f, TEXT("Multiplies how hard the player's shots turn."));

namespace
{
	const float GiveUpDegrees = 80.f;      // the target is this far off the shot's path: it has been missed, fly on straight
	const float MaxHomingSeconds = 6.f;
}

void UDPHomingSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UDPHomingSubsystem::HandleActorSpawned));
}

void UDPHomingSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Super::Deinitialize();
}

float UDPHomingSubsystem::TurnRateFor(const AActor* Actor)
{
	const FString Name = Actor ? Actor->GetClass()->GetName() : FString();
	if (Name.Contains(TEXT("Plasmius"))) { return 0.f; }           // an enemy's own shot
	if (Name.Contains(TEXT("FingerOrb"))) { return 150.f; }        // small and quick: homes hard
	if (Name.Contains(TEXT("EctoOrb"))) { return 70.f; }           // the big orb only bends a little
	if (Name.Contains(TEXT("IceSpike"))) { return 45.f; }
	return 0.f;
}

AActor* UDPHomingSubsystem::LockedTarget(const APawn* Player)
{
	if (!Player)
	{
		return nullptr;
	}
	const FBoolProperty* Locked = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isLockedOn?"));
	const FObjectProperty* Lock = FindFProperty<FObjectProperty>(Player->GetClass(), TEXT("TargetLock"));
	if (Locked && Lock && Locked->GetPropertyValue_InContainer(Player))
	{
		return Cast<AActor>(Lock->GetObjectPropertyValue_InContainer(Player));
	}
	return nullptr;
}

AActor* UDPHomingSubsystem::PickTarget(const UObject* WorldContextObject, FVector From, FVector Direction, float ConeDegrees, float Range)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	Direction = Direction.GetSafeNormal();
	if (!World || Direction.IsNearlyZero())
	{
		return nullptr;
	}
	static const FName EnemyTag(TEXT("Enemy"));
	const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		if (Pawn == Player || Pawn->IsHidden() || !Pawn->ActorHasTag(EnemyTag))
		{
			continue;
		}
		const FVector To = Pawn->GetActorLocation() - From;
		const float Dist = To.Size();
		if (Dist > Range || Dist < 1.f)
		{
			continue;
		}
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To / Dist, Direction), -1.f, 1.f)));
		if (Angle > ConeDegrees)
		{
			continue;
		}
		const float Score = Angle + Dist * 0.002f;          // mostly "nearest the line of fire", nearer ones win ties
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Pawn;
		}
	}
	return Best;
}

void UDPHomingSubsystem::HandleActorSpawned(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}
	const float Rate = TurnRateFor(Actor);
	if (Rate <= 0.f)
	{
		return;
	}
	// did the player fire it? Enemies use the same orb, so check who it belongs to, or failing that, who it appeared next to
	const APawn* Player = UGameplayStatics::GetPlayerPawn(Actor, 0);
	if (!Player)
	{
		return;
	}
	bool bPlayers = Actor->GetInstigator() == Player || Actor->GetOwner() == Player;
	if (!bPlayers && !Actor->GetInstigator() && !Actor->GetOwner())
	{
		const float ToPlayer = FVector::Dist(Actor->GetActorLocation(), Player->GetActorLocation());
		bPlayers = ToPlayer < 320.f;
		static const FName EnemyTag(TEXT("Enemy"));
		for (TActorIterator<APawn> It(Actor->GetWorld()); bPlayers && It; ++It)
		{
			if (*It != Player && It->ActorHasTag(EnemyTag) && FVector::Dist(Actor->GetActorLocation(), It->GetActorLocation()) < ToPlayer)
			{
				bPlayers = false;       // it appeared nearer to an enemy than to Danny
			}
		}
	}
	if (bPlayers)
	{
		MakeHoming(Actor, Rate, LockedTarget(Player));
	}
}

void UDPHomingSubsystem::AimAtReticle(AActor* Shot, const AActor* Locked)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(Shot, 0);
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	if (!PC || !PC->PlayerCameraManager || CVarDPAimFix.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FVector From = Shot->GetActorLocation();
	FVector Point;
	if (Locked)
	{
		Point = UDPPowerLibrary::GetAimPointOn(Locked);
	}
	else
	{
		// what is under the middle of the screen, looking from just past Danny so nothing behind him is picked
		FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
		FVector CamDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
		UDPPowerLibrary::GetReticleRay(Player, CamLoc, CamDir);
		const float Skip = FMath::Max(0.f, FVector::DotProduct(From - CamLoc, CamDir)) + 60.f;
		const FVector End = CamLoc + CamDir * 9000.f;
		Point = End;
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPAimFix), false, Player);
		Query.AddIgnoredActor(Shot);
		if (Shot->GetWorld()->LineTraceSingleByChannel(Hit, CamLoc + CamDir * Skip, End, ECC_Visibility, Query) && FVector::Dist(Hit.ImpactPoint, From) > 200.f)
		{
			Point = Hit.ImpactPoint;
		}
	}
	const FVector Dir = (Point - From).GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	Shot->SetActorRotation(Dir.Rotation());
	if (UProjectileMovementComponent* Move = Shot->FindComponentByClass<UProjectileMovementComponent>())
	{
		const float Speed = Move->Velocity.Size() > 1.f ? Move->Velocity.Size() : Move->InitialSpeed;
		Move->Velocity = Dir * Speed;
		Move->ProjectileGravityScale = 0.f;       // energy shots fly straight to the reticle, they do not drop
		Move->UpdateComponentVelocity();
	}
	else if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Shot->GetRootComponent()))
	{
		if (Root->IsSimulatingPhysics()) { Root->SetPhysicsLinearVelocity(Dir * Root->GetPhysicsLinearVelocity().Size()); }
	}
}

void UDPHomingSubsystem::MakeHoming(AActor* Shot, float TurnRateDegrees, AActor* Target)
{
	if (!Shot || TurnRateDegrees <= 0.f)
	{
		return;
	}
	FShot& S = Shots.AddDefaulted_GetRef();
	S.Shot = Shot;
	S.Target = Target;
	S.TurnRate = TurnRateDegrees;
	S.LastLocation = Shot->GetActorLocation();
}

void UDPHomingSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (DeltaTime <= KINDA_SMALL_NUMBER || Shots.Num() == 0)
	{
		return;
	}
	const float Scale = FMath::Max(CVarDPHomingScale.GetValueOnGameThread(), 0.f);
	for (int32 i = Shots.Num() - 1; i >= 0; --i)
	{
		FShot& S = Shots[i];
		AActor* Shot = S.Shot.Get();
		S.Age += DeltaTime;
		if (!Shot || S.Age > MaxHomingSeconds)
		{
			Shots.RemoveAtSwap(i);
			continue;
		}
		if (!S.bAimed)
		{
			// first frame of its life: it has begun play, so its own Blueprint has finished placing it. Point it at the reticle.
			S.bAimed = true;
			AimAtReticle(Shot, S.Target.Get());
			S.LastLocation = Shot->GetActorLocation();
			continue;
		}
		if (CVarDPHoming.GetValueOnGameThread() == 0)
		{
			Shots.RemoveAtSwap(i);
			continue;
		}
		const FVector Loc = Shot->GetActorLocation();
		const FVector Vel = (Loc - S.LastLocation) / DeltaTime;
		S.LastLocation = Loc;
		const float Speed = Vel.Size();
		const FVector Dir = Speed > 1.f ? Vel / Speed : Shot->GetActorForwardVector();

		AActor* Target = S.Target.Get();
		if (!Target || Target->IsHidden())
		{
			Target = PickTarget(Shot, Loc, Dir, 9.f);
			S.Target = Target;
			if (!Target)
			{
				continue;       // nothing near the line of fire yet; look again next frame
			}
		}
		const FVector To = (Target->GetActorLocation() - Loc).GetSafeNormal();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, To), -1.f, 1.f)));
		if (Angle > GiveUpDegrees)
		{
			if (UProjectileMovementComponent* Move = Shot->FindComponentByClass<UProjectileMovementComponent>())
			{
				Move->bIsHomingProjectile = false;
			}
			Shots.RemoveAtSwap(i);      // missed: no turning round for a second pass
			continue;
		}
		const float Rate = S.TurnRate * Scale;
		if (UProjectileMovementComponent* Move = Shot->FindComponentByClass<UProjectileMovementComponent>())
		{
			// the engine's own homing: a sideways pull that turns the shot at about our rate at its current speed
			Move->bIsHomingProjectile = true;
			Move->HomingTargetComponent = Target->GetRootComponent();
			Move->HomingAccelerationMagnitude = FMath::Max(Move->Velocity.Size(), 600.f) * FMath::DegreesToRadians(Rate);
			continue;
		}
		if (Speed <= 1.f)
		{
			continue;
		}
		// moved by its own Blueprint: turn its path a little toward the target
		const FVector NewDir = FMath::VInterpNormalRotationTo(Dir, To, DeltaTime, Rate);
		UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Shot->GetRootComponent());
		if (Root && Root->IsSimulatingPhysics())
		{
			Root->SetPhysicsLinearVelocity(NewDir * Speed);
		}
		else
		{
			Shot->AddActorWorldOffset((NewDir - Dir) * Speed * DeltaTime, false);
			Shot->SetActorRotation(NewDir.Rotation());
		}
	}
}
