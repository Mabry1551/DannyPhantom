#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPPlayerGuardSubsystem.generated.h"

/**
 * Looks after the player from outside the player Blueprint:
 *  - after a hit, further hits for a short moment do nothing (so one shot cannot count twice)
 *  - coming back from a quickload after dying, health is full again
 *  - while flying outside attack mode, the model turns to face where it is flying instead of being locked to the camera
 * Console: DP.HitSafeSeconds, DP.FreeFlightTurning 0/1.
 */
UCLASS()
class DANNYPHANTOM_API UDPPlayerGuardSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPPlayerGuardSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** The next map that opens gives the player full health once the save has been applied (used by "load last quicksave"). */
	static void RestoreHealthAfterNextLoad();

	/** True for a short moment after the player was hit. Other code that hurts the player should check this first. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Combat", meta = (WorldContext = "WorldContextObject"))
	static bool IsPlayerHitSafe(const UObject* WorldContextObject);

	/** Makes the player safe from hits for this long (e.g. during a dodge). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (WorldContext = "WorldContextObject"))
	static void MakeSafe(const UObject* WorldContextObject, float Seconds);

private:
	void TickHealth(class APawn* Player, float DeltaTime);
	void TickFlight(class APawn* Player, float DeltaTime);

	TWeakObjectPtr<APawn> Known;
	double LastHealth = -1.0;
	float SafeTime = 0.f;
	float WorldAge = 0.f;
	bool bRestorePending = false;
	bool bRestoreToFull = false;
	static double CarriedHealth;
	bool bFreeFlightApplied = false;
	float ToPlayer = -1.f;

public:
	/** Extra softening of every hit Danny takes, from upgrades (1 = none, 0.8 = 20% less). */
	static float ExtraDamageScale;

private:
	bool bBarRefreshed = false;
	int32 FentonFixes = 0;
	static bool bRestoreOnNextWorld;
};
