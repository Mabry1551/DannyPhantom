#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "RepTypes.generated.h"

/** How a person reacts to the player's (ghost) identity, worked out from their opinion. */
UENUM(BlueprintType)
enum class ERepReaction : uint8
{
	Flee,       // screams and runs
	Wary,       // backs away and stares
	Neutral,    // a wary glance
	Friendly,   // waves or cheers
	Fan         // comes closer, will talk
};

/** One person's own memory of the player, on top of what the town and their area feel. */
USTRUCT(BlueprintType)
struct FRepPersonRecord
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	FName Id;

	/** -100..100; fades toward 0 over time (people forget). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	float Feeling = 0.f;

	/** Play time in seconds when Feeling was last written. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	double Updated = 0.0;
};

/** Everything the reputation system keeps; the game saves it with its own progress. */
USTRUCT(BlueprintType)
struct FRepSaveData
{
	GENERATED_BODY()

	/** 0 = made before the game had reputation: the game may work out a starting point from its story. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	int32 Version = 0;

	/** What the whole town feels, -100..100. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	float Town = 0.f;

	/** Each area's feeling on top of the town's, by area name. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	TMap<FName, float> Areas;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	TArray<FRepPersonRecord> People;

	/** Once-only events already counted (a boss beaten, a zone freed, a mission finished). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	TSet<FName> Done;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Reputation")
	double PlayTime = 0.0;
};

/** One kind of event (the row name is the event name). Witnesses are people who can see it happen within the radius. */
USTRUCT(BlueprintType)
struct FRepEventRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reputation")
	float TownChange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reputation")
	float AreaChange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reputation")
	float WitnessChange = 0.f;

	/** cm; 0 = only the witness the game names (e.g. the person who saw it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reputation")
	float WitnessRadius = 1500.f;
};
