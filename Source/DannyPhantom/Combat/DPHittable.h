#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DPHittable.generated.h"

UINTERFACE(MinimalAPI)
class UDPHittable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything Danny's attacks can hurt that keeps its own health in C++ (Technus, the robot spiders, later enemies).
 * UDPCombatSubsystem::DealAttack, the one damage call, sends it every hit with the balance table's damage.
 */
class DANNYPHANTOM_API IDPHittable
{
	GENERATED_BODY()

public:
	/** Damage is the table's number for this attack (an Ecto Ball is 20). Return false if it did nothing (immune now). */
	virtual bool TakePlayerHit(float Damage, FName Attack, AActor* Causer) = 0;

	/** A boss: the Ice Beam only slows it, and the Ghostly Wail is capped. */
	virtual bool IsBossForHits() const { return false; }
};
