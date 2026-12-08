#include "World/DPUpgradeStation.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ADPUpgradeStation::ADPUpgradeStation()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StandIn(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (StandIn.Succeeded())
	{
		Mesh->SetStaticMesh(StandIn.Object);
	}
}

bool ADPUpgradeStation::IsStationActive() const
{
	if (bIsFentonWorksStation)
	{
		return true;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && Progress->GetZoneState(Zone) == EDPZoneState::Peaceful;
}

TArray<EDPPower> ADPUpgradeStation::GetStationPowers() const
{
	if (bIsFentonWorksStation)
	{
		return UDPProgressSubsystem::GetBasePowers();
	}
	if (Zone == EDPZone::Beach)
	{
		return { EDPPower::IceBeam, EDPPower::IceSpikes };
	}
	return { UDPProgressSubsystem::GetZoneRewardPower(Zone) };
}

bool ADPUpgradeStation::CanUpgrade(EDPPower Power) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && IsStationActive() && GetStationPowers().Contains(Power) && Progress->CanUpgradePower(Power);
}

bool ADPUpgradeStation::TryUpgrade(EDPPower Power)
{
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && CanUpgrade(Power) && Progress->UpgradePower(Power);
}
