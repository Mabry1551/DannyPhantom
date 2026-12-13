#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Reputation/RepTypes.h"
#include "DPReputationGlue.generated.h"

class UDPMissionData;

/**
 * This game's wiring for the reputation system (the reusable part is RepTypes + RepSubsystem):
 * areas are the town's zones, missions finished count as help, the HUD shows changes, the story flag
 * TownTrustsPhantom follows the town's value, and DP.ShowOpinions draws what people think.
 * Not needed (and not copied) when the reputation system is used in another game.
 */
UCLASS()
class DANNYPHANTOM_API UDPReputationGlue : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPReputationGlue, STATGROUP_Tickables); }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always; }

	/** The zone (by its save key, e.g. "Park") at a spot, or none. */
	static FName AreaAt(const UObject* WorldContextObject, const FVector& Where);

	/** Counts an event that happened here (people who can see the spot remember it; Witness always does). */
	static void Fire(const UObject* WorldContextObject, FName Event, const FVector& Where, const AActor* Witness = nullptr, FName OnceKey = NAME_None);

	/** Counts an event for a whole zone, with no witnesses. */
	static void FireInArea(const UObject* WorldContextObject, FName Event, FName Area, FName OnceKey = NAME_None);

	/** How this person reacts to Phantom (their own memory of him, their zone's mood and the town's). */
	static ERepReaction ReactionOf(const AActor* Person);

	/** True where people (by the town's and the zone's mood) are wary of Phantom or worse. */
	static bool FearedAt(const UObject* WorldContextObject, const FVector& Where);

	/** Anyone (a townsperson or a story character) within Radius. */
	static bool AnyoneNear(const UObject* WorldContextObject, const FVector& Where, float Radius);

	static FText FeelingWord(ERepReaction Reaction);

	/** For saves made before reputation existed: a starting point worked out from the story so far. */
	static void SeedFromStory(UGameInstance* GameInstance);

private:
	UFUNCTION()
	void HandleMission(UDPMissionData* Mission);

	void HandleChanged(FName Event, float TownChange, FName Area, float AreaChange);
	static void UpdateTrustFlag(UGameInstance* GameInstance);

	FName NoteArea;
	float NoteSum = 0.f;
	float NoteAge = 100.f;
	float DrawGap = 0.f;
};
