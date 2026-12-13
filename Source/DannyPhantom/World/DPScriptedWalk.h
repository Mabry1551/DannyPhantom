#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/DPTypes.h"
#include "DPScriptedWalk.generated.h"

class USplineComponent;
class ADPStoryNPC;

/**
 * Friends who have just said goodbye walk a set route (this actor's spline) and catch the bus at the end, on their own,
 * so the player can watch or walk along. They only appear if the player comes into this level soon enough after they
 * left, and they start part-way along in proportion to the time that has passed. Nobody can talk to them on the way.
 */
UCLASS()
class DANNYPHANTOM_API ADPScriptedWalk : public AActor
{
	GENERATED_BODY()

public:
	ADPScriptedWalk();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk")
	TObjectPtr<USplineComponent> Route;

	/** Only during this mission... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk")
	FName MissionId = TEXT("M5");

	/** ...and only while it is on this step (0 = the first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk")
	int32 ObjectiveIndex = 0;

	/** They are only shown if the player arrives within this many seconds of the goodbye. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = "10"))
	float WindowSeconds = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = "50"))
	float WalkSpeed = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk")
	TArray<EDPCompanion> Walkers;

	/** Distance between one walker and the next, along the route. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk")
	float Spacing = 140.f;

	/** At the end they wait this long, then the bus stop with this tag sends a bus for them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk")
	float WaitAtStop = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk")
	FName BusStopTag = TEXT("WP_ToCasperHigh");

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void TryStart();
	void Finish(bool bWithBus);
	bool StillWanted() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADPStoryNPC>> People;

	FTimerHandle StartTimer;
	int32 Tries = 0;
	float Distance = 0.f;
	float WaitTime = 0.f;
	TArray<float> Dodges;      // each friend stepping round the player
	bool bHold = false;        // someone has no room to get past him: everyone waits a moment
	/** 0 not started, 1 walking, 2 waiting at the stop, 3 done. */
	int32 State = 0;
};
