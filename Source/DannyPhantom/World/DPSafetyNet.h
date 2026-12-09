#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPSafetyNet.generated.h"

class UBoxComponent;

/**
 * Put this box under a level. If the player falls into it they are put back at the last place they were standing
 * on solid ground (or at the actor tagged Fallback Tag if they never stood anywhere).
 */
UCLASS()
class DANNYPHANTOM_API ADPSafetyNet : public AActor
{
	GENERATED_BODY()

public:
	ADPSafetyNet();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Safety Net")
	TObjectPtr<UBoxComponent> Net;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Safety Net")
	FName FallbackTag;

protected:
	virtual void BeginPlay() override;
	void Watch();

	FTimerHandle WatchTimer;
	FVector LastSafe = FVector::ZeroVector;
	FRotator LastSafeRotation = FRotator::ZeroRotator;
	bool bHaveSafe = false;
};
