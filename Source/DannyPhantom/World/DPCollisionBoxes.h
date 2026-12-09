#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPCollisionBoxes.generated.h"

/**
 * A set of invisible solid boxes in one actor. Used for the floors and outer limits that must stay solid when the
 * building itself can be phased through. Boxes are in world space.
 */
UCLASS()
class DANNYPHANTOM_API ADPCollisionBoxes : public AActor
{
	GENERATED_BODY()

public:
	ADPCollisionBoxes();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boxes")
	TArray<FBox> Boxes;

protected:
	virtual void BeginPlay() override;
};
