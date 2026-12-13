#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "DPBalanceTypes.generated.h"

/**
 * One row of the balance table (/Game/Balance/DT_Attacks): one attack and what it does.
 * The row NAME is what the game looks up (e.g. EctoOrb). Danny and an ordinary ghost both have 100 health.
 */
USTRUCT(BlueprintType)
struct FDPAttackRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Plain description, for people reading the table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FString Label;

	/** Whose attack it is, for people reading the table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FString Who;

	/** Health taken per hit (or per tick for beams). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float Damage = 10.f;

	/** How hard the target is thrown back: 1 = normal, 2 = twice as far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float Shove = 1.f;

	/** Ghost power this costs Danny per use (or per tick). Written down from the Blueprint; changing it here does not change the game yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float PowerCost = 0.f;

	/** Seconds before it can be used again. Written down for reference; changing it here does not change the game yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float Cooldown = 0.f;

	/** The extra effect a ghost's Blueprint plays: 0 none, 1 slowed by the beam, 2 iced, 3 frozen solid for 6 seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	int32 Effect = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FString Notes;
};
