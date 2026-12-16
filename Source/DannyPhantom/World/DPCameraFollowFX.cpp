#include "World/DPCameraFollowFX.h"

#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

ADPCameraFollowFX::ADPCameraFollowFX(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
}

void ADPCameraFollowFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FVector Where = Camera->GetCameraLocation();
		if (FVector::DistSquared(Where, GetActorLocation()) > FMath::Square(Step))
		{
			SetActorLocation(Where);
		}
	}
}
