#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPInteriorRoof.generated.h"

class UBoxComponent;

/**
 * A roof you only see from outside. While the player is inside the Inside box the listed roof actors are hidden
 * and stop colliding (so the camera can rise above the rooms); outside, they are shown again.
 */
UCLASS()
class DANNYPHANTOM_API ADPInteriorRoof : public AActor
{
	GENERATED_BODY()

public:
	ADPInteriorRoof();

	/** The space that counts as "inside the building". */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Roof")
	TObjectPtr<UBoxComponent> Inside;

	/** The roof pieces to hide while the player is inside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roof")
	TArray<TObjectPtr<AActor>> RoofActors;

	UFUNCTION(BlueprintPure, Category = "Roof")
	bool IsPlayerInside() const { return bInside; }

protected:
	virtual void BeginPlay() override;
	void Check();
	void Apply(bool bNowInside);

	FTimerHandle CheckTimer;
	bool bInside = false;
	bool bApplied = false;
};
