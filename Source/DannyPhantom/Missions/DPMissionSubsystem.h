#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "DPMissionSubsystem.generated.h"

class UDPMissionHudWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnMissionEvent, UDPMissionData*, Mission);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnObjectiveChanged, int32, ObjectiveIndex);

/**
 * Runs one story mission at a time: plays its dialogue, tracks the current objective, listens for
 * objective events (triggers, interactions, ghost waves), hands out rewards and saves progress.
 */
UCLASS()
class DANNYPHANTOM_API UDPMissionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UDPMissionSubsystem* Get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	bool StartMission(UDPMissionData* Mission);

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void AbandonMission();

	/** Something happened that may complete the current objective (trigger entered, interact, ghost defeated, custom). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ReportObjectiveEvent(EDPObjectiveType Type, FName Tag, int32 Amount = 1);

	/** A ghost wave with this tag has no ghosts left. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ReportWaveCleared(FName WaveTag);

	/** Goes back to the most recent earlier step of this type and tag (e.g. a boss shook off the capture: back to the fight).
	 *  The step begins again, so its checkpoint is saved again. Returns false if there is no such earlier step. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	bool RewindToObjective(EDPObjectiveType Type, FName Tag);

	/** Debug: completes the current objective. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void SkipObjective();

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	bool IsMissionActive() const { return ActiveMission != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	UDPMissionData* GetActiveMission() const { return ActiveMission; }

	/** Which step of the active mission is current (-1 if none). */
	int32 GetCurrentObjectiveIndex() const { return ActiveMission ? ObjectiveIndex : -1; }

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	int32 GetObjectiveIndex() const { return ObjectiveIndex; }

	/** Seconds since friends who were walking with Danny last said goodbye and left (-1 if they have not). Survives map loads. */
	double GetSecondsSinceFriendsLeft() const { return FriendsLeftAt < 0.0 ? -1.0 : FPlatformTime::Seconds() - FriendsLeftAt; }

	double FriendsLeftAt = -1.0;

	/** False if no objective is active. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	bool GetCurrentObjective(FDPObjective& OutObjective) const;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	int32 GetObjectiveProgress() const { return ObjectiveProgress; }

	/** True if the current objective is of this type and tag. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	bool IsCurrentObjective(EDPObjectiveType Type, FName Tag) const;

	/** Testing: plays the current mission by itself (walks into triggers, talks to NPCs, skips dialogue and fights). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void SetAutoPlay(bool bEnabled);

	/** If a cutscene objective is playing, ends it now (sequence and its dialogue). True if it skipped one. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	bool TrySkipCutscene();

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	bool IsCutscenePlaying() const { return bCutsceneActive; }

	/** The actor the HUD marker points at for the current objective, or null. */
	AActor* ResolveWaypointActor(UWorld* World) const;

	/** A game tip in a box at the top of the screen; goes away on its own. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ShowTip(const FText& Tip, float Seconds = 12.f);

	/** A big pulsing line near the top of the screen with a smaller one under it (empty Big hides it). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ShowCallout(const FText& Big, const FText& Small, FLinearColor Colour = FLinearColor(1.f, 0.35f, 0.8f));

	/** A phone call step: the phone rings until the player answers it with Interact, then the call plays. */
	void AnswerPhone();

	/** A small two-line banner in the bottom-left corner for a few seconds (the zone Danny has walked into). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ShowZoneBanner(const FText& Name, const FText& State, FLinearColor Colour);

	/** A short line above the money for a few seconds with an up or down arrow (how people's feelings about Phantom changed). */
	void ShowReputationNote(const FText& Line, bool bUp);

	/** A dark full-screen card with one line on it ("The next day"), fading in and out. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ShowTimeCard(const FText& Line, float Seconds = 3.f);

	/** Full-screen "caught" notice: dark overlay, a big title and one line under it. Empty title hides it. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void ShowCaught(const FText& Title, const FText& Line);

	/** Money readout on the HUD. Change is what was just earned (+) or spent (-); 0 just keeps the number right. Never creates the HUD. */
	void SetHudMoney(int32 Amount, int32 Change, const FText& Reason);

	/** Interact prompt in the HUD (empty to hide). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void SetInteractPrompt(const FText& Prompt);

	/** Friends currently walking with Danny because of a mission. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Missions")
	TArray<EDPCompanion> GetStoryFollowers() const { return StoryFollowers.Array(); }

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Missions")
	FDPOnMissionEvent OnMissionStarted;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Missions")
	FDPOnObjectiveChanged OnObjectiveChanged;

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Missions")
	FDPOnMissionEvent OnMissionCompleted;

private:
	void BeginObjective(int32 Index);
	void CompleteObjective();
	void FinishMission();
	void PlayThen(FName Scene, TFunction<void()> Then);
	void HandleDialogueFinished(FName Scene);
	void HandlePostLoadMap(UWorld* World);
public:
	/** Saves to the AutoSave slot (Danny's own AutoSave event) with the story progress and the current mission step. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void QuickSave();

	/** After the next map loads, carry on this mission from this step (used when a save is loaded). */
	void SetPendingResume(const FSoftObjectPath& Mission, int32 Objective) { PendingResumeMission = Mission; PendingResumeObjective = Objective; }

	/** After the next map loads, make sure the game (not a menu) has the controls. */
	void RequestGameInputAfterLoad() { bGameInputAfterLoad = true; }

	/** Boss bar at the top of the screen: name, health 0..1 and phase pips. An empty name hides it. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Missions")
	void SetBossBar(const FText& Name, float Fraction, int32 PipsLit = 0, int32 PipsTotal = 0);
	/** A boss bar is on screen (the music uses it). */
	bool IsBossBarShown() const { return bBossBarShown; }
	bool bBossBarShown = false;

	/** Ghost Sense mark: degrees clockwise from straight ahead, and how strong (0 hides it). */
	void SetGhostSense(float AngleDegrees, float Strength);

	/** Tracked meter, 0..1 (below zero hides it). */
	void SetTracked(float Fraction);

	void ArriveAndContinue();
	int32 TravelNextIndex = -1;
	FName TravelArrivalTag;
	FTimerHandle TravelTimer;

	/** Name of the key that skips cutscenes, for the on-screen hint. */
	void SetSkipKeyLabel(const FText& Label);
private:
	FText SkipKeyLabel;
	void ResumePending();
	void KeepFentonPower();
	FSoftObjectPath PendingResumeMission;
	int32 PendingResumeObjective = -1;
	int32 ResumeIndex = -1;
	bool bResuming = false;
	FTimerHandle ResumeTimer;
	FTimerHandle QuickSaveTimer;
	FTimerHandle TownMapTimer;
	int32 TownMapTries = 0;
	void TryOpenTownMap();
	FTimerHandle FentonPowerTimer;
	double FentonPowerFloor = -1.0;
	bool bFentonControlsDone = false;
	bool bGameInputAfterLoad = false;
	int32 GameInputRuns = 0;
	FTimerHandle GameInputTimer;
	void GiveGameInput();
	/** Danny's own Blueprint reloads HasThermos / GhostPowersEngaged from his save on every map; put back what the story has given him. */
	void SyncPlayerWithProgress();
	FTimerHandle PlayerSyncTimer;
	int32 PlayerSyncRuns = 0;
	void RefreshHud();
	UDPMissionHudWidget* EnsureHud();
	void AutoPlayTick();
	void StartCutscene(const FDPObjective& Objective);
	void StartCutsceneDialogue();
	void OnCutsceneSequenceDone();
	void MaybeEndCutscene();
	void EndCutscene();
	void TeleportPlayerToTag(FName Tag);
	/** Calls a function or custom event with no inputs on the player's character. */
	void CallOnPlayer(FName FunctionName);
	/** Completes the current objective once the player variable it is waiting for turns true. */
	void CheckPlayerVariable();
	FTimerHandle PlayerVariableTimer;
	bool IsInMap(FName MapName) const;
	/** Makes the friends in StoryFollowers walk with the player in the current map (spawning them if needed). */
	void ApplyFollowers();
	TSet<EDPCompanion> StoryFollowers;
	FTimerHandle FollowerTimer;
	bool bCutsceneActive = false;
	bool bCutsceneSeqDone = false;
	bool bCutsceneDialogueDone = false;
	bool bCutsceneEnding = false;
	FName CutsceneDialogueScene;
	FName CutsceneTeleportTag;
	TWeakObjectPtr<class ALevelSequenceActor> CutsceneActor;
	/** Friends following Danny are hidden while a cutscene plays (the cutscene has its own copies of them). */
	TArray<TWeakObjectPtr<AActor>> CutsceneHidden;
	FTimerHandle CutsceneTimer;
	FTimerHandle CutsceneDialogueTimer;
	bool bAutoPlay = false;
	FTimerHandle AutoPlayTimer;
	int32 AutoPlayStuckTicks = 0;
	int32 AutoPlayLastObjective = INDEX_NONE;

	UPROPERTY(Transient)
	TObjectPtr<UDPMissionData> ActiveMission;

	UPROPERTY(Transient)
	TObjectPtr<UDPMissionHudWidget> Hud;

	int32 ObjectiveIndex = INDEX_NONE;
	int32 ObjectiveProgress = 0;
	bool bObjectiveDone = false;
	FText Prompt;
	TFunction<void()> AfterDialogue;
	TWeakObjectPtr<AActor> PhoneRing;
	FName PhoneScene;
	void StartPhoneRing(FName Scene);
	void DedupePeople();
	FTimerHandle DedupeTimer;
	FName AfterDialogueScene;
	FTimerHandle WaitTimer;
	FTimerHandle HudClearTimer;
	FDelegateHandle PostLoadHandle;
};
