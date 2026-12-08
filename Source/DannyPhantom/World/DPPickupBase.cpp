#include "World/DPPickupBase.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Misc/PackageName.h"

ADPPickupBase::ADPPickupBase()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(90.f);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	RootComponent = Trigger;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Trigger);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Spin = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Spin"));
	Spin->RotationRate = FRotator(0.f, 90.f, 0.f);
}

FName ADPPickupBase::GetResolvedId() const
{
	if (!PickupId.IsNone())
	{
		return PickupId;
	}
	const FString Level = GetLevel() && GetLevel()->GetOutermost() ? FPackageName::GetShortName(GetLevel()->GetOutermost()->GetName()) : TEXT("Level");
	return FName(*FString::Printf(TEXT("%s.%s"), *Level, *GetName()));
}

void ADPPickupBase::BeginPlay()
{
	Super::BeginPlay();
	if (IsAlreadyCollected(GetResolvedId()))
	{
		Destroy();
		return;
	}
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ADPPickupBase::HandleOverlap);
}

void ADPPickupBase::HandleOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}
	int32 NewBalance = 0;
	if (Collect(GetResolvedId(), NewBalance))
	{
		OnCollected(NewBalance);
		Destroy();
	}
}
