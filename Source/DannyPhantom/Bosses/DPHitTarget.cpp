#include "Bosses/DPHitTarget.h"

#include "Components/StaticMeshComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ADPHitTarget::ADPHitTarget()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetNotifyRigidBodyCollision(true);
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StandIn(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (StandIn.Succeeded())
	{
		Mesh->SetStaticMesh(StandIn.Object);
		Mesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 2.4f));
	}
	Tags.Add(TEXT("Enemy"));
}

void ADPHitTarget::ReceiveDPHit()
{
	if (bBroken)
	{
		return;
	}
	if (bOnlyDuringObjective && !ReportTag.IsNone())
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		if (!Missions || !Missions->IsCurrentObjective(EDPObjectiveType::Custom, ReportTag))
		{
			return;
		}
	}
	++Hits;
	OnHit(FMath::Max(0, HitsToBreak - Hits));
	if (Hits < HitsToBreak)
	{
		return;
	}
	bBroken = true;
	OnBroken();
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ReportTag, 1);
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	Tags.Remove(TEXT("Enemy"));
}
