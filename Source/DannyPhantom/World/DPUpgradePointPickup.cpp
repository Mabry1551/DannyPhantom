#include "World/DPUpgradePointPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ADPUpgradePointPickup::ADPUpgradePointPickup()
{
	Mesh->SetRelativeScale3D(FVector(0.4f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StandIn(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (StandIn.Succeeded())
	{
		Mesh->SetStaticMesh(StandIn.Object);
	}
}

bool ADPUpgradePointPickup::IsAlreadyCollected(const FName& Id) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && Progress->IsUpgradePointCollected(Id);
}

bool ADPUpgradePointPickup::Collect(const FName& Id, int32& OutNewBalance)
{
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Progress || !Progress->CollectUpgradePoint(Id, Points))
	{
		return false;
	}
	OutNewBalance = Progress->GetUpgradePoints();
	return true;
}
