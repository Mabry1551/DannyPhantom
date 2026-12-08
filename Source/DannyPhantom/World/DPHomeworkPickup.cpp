#include "World/DPHomeworkPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ADPHomeworkPickup::ADPHomeworkPickup()
{
	Mesh->SetRelativeScale3D(FVector(0.4f, 0.3f, 0.01f));
	Mesh->SetRelativeRotation(FRotator(0.f, 0.f, 70.f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StandIn(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (StandIn.Succeeded())
	{
		Mesh->SetStaticMesh(StandIn.Object);
	}
}

bool ADPHomeworkPickup::IsAlreadyCollected(const FName& Id) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && Progress->IsHomeworkCollected(Id);
}

bool ADPHomeworkPickup::Collect(const FName& Id, int32& OutNewBalance)
{
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Progress || !Progress->CollectHomework(Id))
	{
		return false;
	}
	OutNewBalance = Progress->GetHomeworkBalance();
	return true;
}
