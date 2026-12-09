#include "World/DPCollisionBoxes.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"

ADPCollisionBoxes::ADPCollisionBoxes()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPCollisionBoxes::BeginPlay()
{
	Super::BeginPlay();
	for (int32 i = 0; i < Boxes.Num(); ++i)
	{
		const FBox& B = Boxes[i];
		UBoxComponent* Box = NewObject<UBoxComponent>(this, *FString::Printf(TEXT("Box_%d"), i));
		Box->SetupAttachment(RootComponent);
		Box->SetUsingAbsoluteLocation(true);
		Box->SetUsingAbsoluteRotation(true);
		Box->SetUsingAbsoluteScale(true);
		Box->SetWorldLocation(B.GetCenter());
		Box->SetBoxExtent(B.GetExtent(), false);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Box->SetCanEverAffectNavigation(false);
		Box->SetHiddenInGame(true);
		Box->RegisterComponent();
	}
}
