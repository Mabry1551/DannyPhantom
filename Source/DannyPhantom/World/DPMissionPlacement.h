#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPMissionPlacement.generated.h"

class UDPMissionData;

/**
 * Puts another actor somewhere else while certain missions are running. Place this where the actor should stand
 * (it uses this actor's position and facing), pick the Target and list the missions. Outside those missions the
 * target goes back to where it was placed in the level. Can also play a sound here while it is active
 * (e.g. Jazz in her room with music on during M6).
 */
UCLASS()
class DANNYPHANTOM_API ADPMissionPlacement : public AActor
{
	GENERATED_BODY()

public:
	ADPMissionPlacement();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	TObjectPtr<AActor> Target;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	TArray<FName> Missions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	TObjectPtr<class USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	float SoundDistance = 1400.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placement")
	TObjectPtr<class UAudioComponent> Audio;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void Refresh(UDPMissionData* Mission);

	/** The engine drops a sound that starts out of earshot, so keep checking and start it when the player is near. */
	void KeepSoundGoing();

	FTimerHandle SoundTimer;

	FTransform Home;
	bool bMoved = false;
};
