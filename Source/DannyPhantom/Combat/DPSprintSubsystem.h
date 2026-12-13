#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPSprintSubsystem.generated.h"

/**
 * Sprint for Fenton and Phantom, on foot and in the air. Press the sprint input (IA_Sprint: click the left stick,
 * or C) to start; it stays on while the player keeps moving and drops when they stop. Speeds are the Blueprint's
 * own, times DP.SprintFactor, and are put back exactly afterwards.
 */
UCLASS()
class DANNYPHANTOM_API UDPSprintSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPSprintSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** The sprint button: on if off, off if on. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Movement")
	void Toggle();

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Movement")
	bool IsSprinting() const { return bSprinting; }

private:
	void Stop(class UCharacterMovementComponent* Move);

	TWeakObjectPtr<class ACharacter> Runner;
	bool bSprinting = false;
	float BaseWalk = 0.f;
	float BaseFly = 0.f;
	float StillTime = 0.f;
};
