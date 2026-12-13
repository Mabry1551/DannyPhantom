#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPHomingSubsystem.generated.h"

/**
 * Makes the player's shots curve toward a target, without any change to the projectile Blueprints.
 * It watches for projectiles as they are spawned, decides whether the player fired them, picks a target
 * (the locked-on enemy, otherwise the enemy nearest the line of fire) and steers the shot a little each frame.
 * How hard each kind of shot turns is set in TurnRateFor(). Console: DP.Homing 0/1, DP.HomingScale <number>.
 */
UCLASS()
class DANNYPHANTOM_API UDPHomingSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPHomingSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** Make any actor home in, e.g. from a Blueprint. Turn rate is in degrees per second. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	void MakeHoming(AActor* Shot, float TurnRateDegrees = 90.f, AActor* Target = nullptr);

	/** The enemy closest to a line of fire, within a cone and a range. Null if there is none. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (WorldContext = "WorldContextObject"))
	static AActor* PickTarget(const UObject* WorldContextObject, FVector From, FVector Direction, float ConeDegrees = 25.f, float Range = 4500.f);

private:
	struct FShot
	{
		TWeakObjectPtr<AActor> Shot;
		TWeakObjectPtr<AActor> Target;
		FVector LastLocation = FVector::ZeroVector;
		float TurnRate = 90.f;
		float Age = 0.f;
		bool bAimed = false;
	};

	void HandleActorSpawned(AActor* Actor);
	/** Degrees per second for this kind of projectile; 0 = this kind does not home. */
	static float TurnRateFor(const AActor* Actor);
	static AActor* LockedTarget(const APawn* Player);
	/** Points a fresh shot at the spot under the reticle (or at the locked target), from wherever it really appeared. */
	static void AimAtReticle(AActor* Shot, const AActor* Locked);

	FDelegateHandle SpawnHandle;
	TArray<FShot> Shots;
};
