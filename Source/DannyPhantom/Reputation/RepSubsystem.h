#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Reputation/RepTypes.h"
#include "RepSubsystem.generated.h"

class UDataTable;

/** Event name, town change, area name, area change. */
DECLARE_MULTICAST_DELEGATE_FourParams(FRepOnChanged, FName, float, FName, float);

/**
 * How the people of a game world feel about the player. Knows nothing about the game it is in:
 *  - a town value, a value per area (on top of the town's) and a memory per person (on top of both), -100..100
 *  - events (rows of a data table, see FRepEventRow) change them; people who can see an event remember it
 *  - a person's opinion = town + their area + their own memory, which fades back toward 0 as time passes
 *  - people are anyone tagged "RepPerson"; tag "RepId:<id>" gives spawned people a stable id
 * The game saves GetData() / SetData() with its own progress. Tuning: [Reputation] in DefaultGame.ini.
 */
UCLASS()
class DANNYPHANTOM_API URepSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static URepSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(URepSubsystem, STATGROUP_Tickables); }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always; }

	UFUNCTION(BlueprintPure, Category = "Reputation")
	float GetTown() const { return Data.Town; }

	UFUNCTION(BlueprintPure, Category = "Reputation")
	float GetArea(FName Area) const { return Data.Areas.FindRef(Area); }

	/** What someone in this area feels with no memory of their own: town + area. */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	float GetMood(FName Area) const;

	/** One person's feeling: town + area + their own (fading) memory. */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	float GetOpinion(const AActor* Person, FName Area) const;

	UFUNCTION(BlueprintPure, Category = "Reputation")
	ERepReaction ReactionFor(float Opinion) const;

	/**
	 * Counts an event. Where: for finding witnesses (people tagged RepPerson who can see it, within the row's radius).
	 * Witness: one person who always counts (e.g. the one who saw it). OnceKey: counted only once per save.
	 * Returns false if the event is unknown or already counted.
	 */
	UFUNCTION(BlueprintCallable, Category = "Reputation")
	bool ApplyEvent(FName Event, FVector Where, FName Area, AActor* Witness = nullptr, FName OnceKey = NAME_None, bool bUseWhere = true);

	static FName PersonId(const AActor* Person);

	const FRepSaveData& GetData() const { return Data; }
	void SetData(const FRepSaveData& NewData);
	/** Fresh start values (a new game). */
	void StartNew();

	FRepOnChanged OnChanged;
	/** While true, changes are made but nobody is told (used when working out a starting point). */
	bool bQuiet = false;

	static const FName PersonTag;

	float StartTown = -50.f;
	float FleeBelow = -40.f;
	float WaryBelow = -10.f;
	float FriendlyAbove = 15.f;
	float FanAbove = 45.f;
	float DriftSeconds = 900.f;
	int32 MaxPeople = 400;

private:
	bool FindRow(FName Event, FRepEventRow& Out);
	float FeelingOf(const FRepPersonRecord& Record) const;
	FRepPersonRecord& RecordFor(FName Id);
	void Reindex();

	UPROPERTY()
	FRepSaveData Data;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Table;

	FString TablePath = TEXT("/Game/Balance/DT_ReputationEvents.DT_ReputationEvents");
	bool bTriedTable = false;
	TMap<FName, int32> Index;
};
