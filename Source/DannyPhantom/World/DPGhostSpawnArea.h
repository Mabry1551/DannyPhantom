#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/DPTypes.h"
#include "DPGhostSpawnArea.generated.h"

class UBoxComponent;

/**
 * Place in the open world to fill part of a zone with ghosts. While the zone is Infested or
 * LiberationAvailable it keeps MaxGhosts alive, respawning beaten ones after RespawnDelay.
 * When the zone becomes Peaceful it stops spawning and removes its ghosts.
 */
UCLASS()
class DANNYPHANTOM_API ADPGhostSpawnArea : public AActor
{
	GENERATED_BODY()

public:
	ADPGhostSpawnArea();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghosts")
	EDPZone Zone = EDPZone::SchoolArea;

	/** Ghost to spawn, e.g. BP_GenericGhost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghosts")
	TSubclassOf<APawn> GhostClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghosts", meta = (ClampMin = "0"))
	int32 MaxGhosts = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghosts", meta = (ClampMin = "0.5"))
	float RespawnDelay = 20.f;

	/** Ghosts spawn this high above the ground found under a random point in the box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghosts")
	float SpawnHeightAboveGround = 150.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ghosts")
	TObjectPtr<UBoxComponent> Area;

	UFUNCTION(BlueprintPure, Category = "Ghosts")
	int32 GetAliveGhostCount() const;

	/** Removes every ghost this area spawned. */
	UFUNCTION(BlueprintCallable, Category = "Ghosts")
	void ClearGhosts();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleZoneStateChanged(EDPZone ChangedZone, EDPZoneState NewState);

	UFUNCTION()
	void HandleProgressLoaded();

	UFUNCTION()
	void HandleGhostDestroyed(AActor* DestroyedActor);

	void Refresh();
	void TopUp();
	bool SpawnOne();
	bool IsActive() const;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<APawn>> Alive;

	FTimerHandle RespawnTimer;
};
