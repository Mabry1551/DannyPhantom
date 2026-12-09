#include "World/DPAmbienceArea.h"

#include "Components/BoxComponent.h"
#include "Kismet/KismetMathLibrary.h"

ADPAmbienceArea::ADPAmbienceArea()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(1000.f, 1000.f, 400.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->ShapeColor = FColor(80, 200, 255);
	RootComponent = Box;
}

bool ADPAmbienceArea::Contains(const FVector& Point) const
{
	return UKismetMathLibrary::IsPointInBoxWithTransform(Point, Box->GetComponentTransform(), Box->GetUnscaledBoxExtent());
}
