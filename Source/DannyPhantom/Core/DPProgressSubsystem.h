#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/DPTypes.h"
#include "DPProgressSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnPowerChanged, EDPPower, Power);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDPOnCompanionsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDPOnZoneStateChanged, EDPZone, Zone, EDPZoneState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnHomeworkChanged, int32, NewBalance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnUpgradePointsChanged, int32, NewBalance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDPOnModifiersChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDPOnProgressLoaded);

/**
 * Owns the player's progress for the whole game session: powers and their upgrade levels,
 * companions, zone states, missions, story flags, homework and modifiers.
 * Blueprints reach it with "Get DPProgressSubsystem" (Game Instance subsystem).
 */
UCLASS()
class DANNYPHANTOM_API UDPProgressSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Name of the story-progress save that goes with one of the player's save slots. */
	static FString StorySlotFor(const FString& PlayerSlot) { return TEXT("DP_Story_") + PlayerSlot; }

	/** The power cannot be used for this many seconds (e.g. a broken shield). */
	void StartPowerCooldown(EDPPower Power, float Seconds);
	bool IsPowerCoolingDown(EDPPower Power) const;

	void SetCheckpoint(const FSoftObjectPath& Mission, int32 Objective) { Progress.CheckpointMission = Mission; Progress.CheckpointObjective = Objective; }
	FSoftObjectPath GetCheckpointMission() const { return Progress.CheckpointMission; }
	int32 GetCheckpointObjective() const { return Progress.CheckpointObjective; }

	/** The two equipped powers, kept with the story progress so they survive quitting. */
	void SetPowerSlots(int32 Offensive, int32 Defensive) { Progress.OffensivePowerSlot = Offensive; Progress.DefensivePowerSlot = Defensive; }
	int32 GetOffensivePowerSlot() const { return Progress.OffensivePowerSlot; }
	int32 GetDefensivePowerSlot() const { return Progress.DefensivePowerSlot; }

	/** Convenience accessor for C++. */
	static UDPProgressSubsystem* Get(const UObject* WorldContextObject);

	// ---- Powers --------------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	bool IsPowerUnlocked(EDPPower Power) const;

	/** True when the power is unlocked and powers are not suppressed (e.g. inside Walker's prison). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	bool CanUsePower(EDPPower Power) const;

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Powers")
	void UnlockPower(EDPPower Power);

	/** 0 when locked, 1..MaxPowerLevel when unlocked. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	int32 GetPowerLevel(EDPPower Power) const;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	int32 GetMaxPowerLevel() const { return MaxPowerLevel; }

	/** Upgrade points the next level of this power costs (its current level: 1 for L1->L2, 2 for L2->L3). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	int32 GetUpgradeCost(EDPPower Power) const;

	/** True when the power is unlocked, below max level, upgradable, and affordable. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	bool CanUpgradePower(EDPPower Power) const;

	/** Spends upgrade points to raise the power one level. Returns false if it can't. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Powers")
	bool UpgradePower(EDPPower Power);

	/** Turns all powers off without losing them (Walker's prison). Not saved. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Powers")
	void SetPowersSuppressed(bool bSuppressed);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	bool ArePowersSuppressed() const { return bPowersSuppressed; }

	/** While Danny is inside someone: his attack and defence powers are held back, but going ghost and flight still count as his (he must stay a ghost in there). Not saved. */
	void SetOvershadowHold(bool bHold) { bOvershadowHold = bHold; }

	/** While on, every power check passes. The mission system switches it on for the moment it triggers one of Danny's powers itself (e.g. a scripted transformation before the player has unlocked going ghost). */
	void SetScriptedOverride(bool bOn) { bScriptedOverride = bOn; }

	/** Powers upgraded at the Fenton Works station. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	static TArray<EDPPower> GetBasePowers();

	// ---- Companions ----------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Companions")
	bool IsCompanionUnlocked(EDPCompanion Companion) const;

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Companions")
	void UnlockCompanion(EDPCompanion Companion);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Companions")
	EDPCompanion GetActiveCompanion() const { return Progress.ActiveCompanion; }

	/** Makes this companion the one who follows Danny (None for nobody). Must be unlocked. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Companions")
	bool SetActiveCompanion(EDPCompanion Companion);

	// ---- Zones ---------------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Zones")
	EDPZoneState GetZoneState(EDPZone Zone) const;

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Zones")
	void SetZoneState(EDPZone Zone, EDPZoneState NewState);

	/** True while ghosts should spawn in this zone (Infested or LiberationAvailable). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Zones")
	bool IsZoneHaunted(EDPZone Zone) const;

	/** Has this mission (by its id, e.g. M8) been finished in this save? */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	bool HasCompletedMission(FName MissionId) const { return Progress.CompletedMissions.Contains(MissionId); }

	/** The power each zone unlocks when liberated. Beach unlocks Ice Beam; Ice Spikes is unlocked alongside it. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Zones")
	static EDPPower GetZoneRewardPower(EDPZone Zone);

	/** Sets the zone Peaceful and unlocks its reward power(s). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Zones")
	void LiberateZone(EDPZone Zone);

	// ---- Missions and story --------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Story")
	void CompleteMission(FName MissionId);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Story")
	bool IsMissionComplete(FName MissionId) const;

	/** The tutorial (missions M1 and M2, before Danny's powers) is over: flag TutorialOver, or M2 done (old saves). */
	static bool IsTutorialOver(const UObject* WorldContextObject);
	/** During the tutorial only Fenton Works, the town (OpenWorldMap) and any map the active mission's own steps name can be travelled to. */
	static bool TutorialAllowsMap(const UObject* WorldContextObject, FName Map);

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Story")
	void SetStoryFlag(FName Flag, bool bValue = true);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Story")
	bool HasStoryFlag(FName Flag) const;

	/** Where a drivable car was last left (saved with the story). */
	void SetVehicleSpot(FName CarId, const FTransform& Where) { if (!CarId.IsNone()) { Progress.VehicleSpots.Add(CarId, Where); } }
	bool GetVehicleSpot(FName CarId, FTransform& OutWhere) const { const FTransform* T = Progress.VehicleSpots.Find(CarId); if (T) { OutWhere = *T; } return T != nullptr; }

	// ---- Upgrade points -------------------------------------------------------
	/** Records a hidden upgrade-point spot as found and adds Amount points. False if already found. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Upgrade Points")
	bool CollectUpgradePoint(FName PointId, int32 Amount = 1);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Upgrade Points")
	bool IsUpgradePointCollected(FName PointId) const;

	/** Adds points directly, e.g. as a mission reward. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Upgrade Points")
	void AddUpgradePoints(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Upgrade Points")
	int32 GetUpgradePoints() const { return Progress.UpgradePoints; }

	// ---- Homework and modifiers ---------------------------------------------
	/** Records a homework page as found. Returns false if this page was already collected. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Homework")
	bool CollectHomework(FName HomeworkId);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Homework")
	bool IsHomeworkCollected(FName HomeworkId) const;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Homework")
	int32 GetHomeworkBalance() const { return Progress.HomeworkBalance; }

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Homework")
	int32 GetHomeworkFoundCount() const { return Progress.CollectedHomework.Num(); }

	/** Price in homework pages. Placeholder values until prices are decided. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Modifiers")
	static int32 GetModifierPrice(EDPModifier Modifier);

	/** Story-spoiling modifiers only appear after the game is beaten (story flag "GameComplete"). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Modifiers")
	bool IsModifierForSale(EDPModifier Modifier) const;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Modifiers")
	bool OwnsModifier(EDPModifier Modifier) const;

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Modifiers")
	bool BuyModifier(EDPModifier Modifier);

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Modifiers")
	void SetModifierEnabled(EDPModifier Modifier, bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Modifiers")
	bool IsModifierEnabled(EDPModifier Modifier) const;

	// ---- Save / load ---------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Save")
	bool SaveProgress(const FString& SlotName = TEXT("DP_Progress"));

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Save")
	bool LoadProgress(const FString& SlotName = TEXT("DP_Progress"));

	/** Testing (the test map): from now until the game is closed, nothing is written to the save files. */
	void StopSavingForThisRun() { bSavingOff = true; }
	bool IsSavingOff() const { return bSavingOff; }

	/** Fresh game: no powers, no companions, every zone Locked. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Save")
	void ResetProgress();

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Save")
	const FDPProgressData& GetProgress() const { return Progress; }

	/** One-line-per-item summary, for debugging. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Debug")
	FString DescribeProgress() const;

	// ---- Events --------------------------------------------------------------
	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnPowerChanged OnPowerUnlocked;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnPowerChanged OnPowerLevelChanged;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnCompanionsChanged OnCompanionsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnZoneStateChanged OnZoneStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnHomeworkChanged OnHomeworkChanged;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnUpgradePointsChanged OnUpgradePointsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnModifiersChanged OnModifiersChanged;

	/** Testing only: adds homework pages without a pickup. */
	void AddHomeworkForTesting(int32 Amount);

	/** Fired after LoadProgress or ResetProgress replaces everything at once. */
	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Events")
	FDPOnProgressLoaded OnProgressLoaded;

private:
	UPROPERTY()
	FDPProgressData Progress;

	bool bSavingOff = false;
	bool bPowersSuppressed = false;
	bool bOvershadowHold = false;
	bool bScriptedOverride = false;

	static constexpr int32 MaxPowerLevel = 3;

private:
	/** Whenever one of the player's save slots is written, the story progress is saved beside it. */
	void WatchSaveSlots();
	FTimerHandle SaveWatchTimer;
	TMap<FString, FDateTime> SlotTimes;
	bool bSlotTimesKnown = false;
	TMap<EDPPower, double> CooldownUntil;
};
