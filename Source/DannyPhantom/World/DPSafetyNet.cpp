#include "World/DPSafetyNet.h"

#include "Components/BoxComponent.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMathLibrary.h"
#include "TimerManager.h"

ADPSafetyNet::ADPSafetyNet()
{
	PrimaryActorTick.bCanEverTick = false;
	Net = CreateDefaultSubobject<UBoxComponent>(TEXT("Net"));
	Net->SetBoxExtent(FVector(5000.f, 5000.f, 200.f));
	Net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Net;
}

void ADPSafetyNet::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(WatchTimer, this, &ADPSafetyNet::Watch, 0.25f, true);
}

void ADPSafetyNet::Watch()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	ACharacter* Player = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Player)
	{
		return;
	}
	const FVector Loc = Player->GetActorLocation();
	const float NetTop = Net->GetComponentLocation().Z + Net->GetScaledBoxExtent().Z;
	UCharacterMovementComponent* Move = Player->GetCharacterMovement();
	if (Loc.Z > NetTop + 150.f)
	{
		if (Move && Move->IsMovingOnGround())
		{
			LastSafe = Loc;
			LastSafeRotation = Player->GetActorRotation();
			bHaveSafe = true;
		}
		return;
	}
	// below the level: is he over the net at all?
	const FVector Local = Net->GetComponentTransform().InverseTransformPosition(Loc);
	const FVector Extent = Net->GetUnscaledBoxExtent();
	if (FMath::Abs(Local.X) > Extent.X || FMath::Abs(Local.Y) > Extent.Y)
	{
		return;
	}
	FVector Where = LastSafe;
	FRotator Facing = LastSafeRotation;
	if (!bHaveSafe)
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (!FallbackTag.IsNone() && It->ActorHasTag(FallbackTag))
			{
				Where = It->GetActorLocation();
				Facing = It->GetActorRotation();
				bHaveSafe = true;
				break;
			}
		}
	}
	if (!bHaveSafe)
	{
		return;
	}
	if (Move)
	{
		Move->StopMovementImmediately();
	}
	Player->TeleportTo(Where + FVector(0.f, 0.f, 30.f), Facing, false, true);
	UE_LOG(LogDannyPhantom, Log, TEXT("Safety net: the player fell out of the level and was put back at %s"), *Where.ToCompactString());
}
