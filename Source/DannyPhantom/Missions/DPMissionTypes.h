#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/DPTypes.h"
#include "DPMissionTypes.generated.h"

class ULevelSequence;

UENUM(BlueprintType)
enum class EDPObjectiveType : uint8
{
	/** Walk into a DPObjectiveTrigger whose tag matches TargetTag. */
	ReachArea,
	/** Press Interact on a DPInteractable (story NPC, object) whose tag matches TargetTag. */
	Interact,
	/** Defeat every ghost of the DPGhostWave whose tag matches TargetTag (or Count ghosts). */
	DefeatGhosts,
	/** Play the dialogue scene named by TargetTag (rows TargetTag_1, TargetTag_2 ... in DT_Dialogue). */
	PlayDialogue,
	/** Wait WaitSeconds. */
	Wait,
	/** Completed by a Blueprint calling Report Objective Event with Custom and the tag. */
	Custom,
	/** Plays the Cutscene level sequence (with DialogueOnStart over it). Ends when both are done, or when the player skips with Interact. */
	Cutscene,
	/** Done when the map named by TargetTag (e.g. FentonWorks) finishes loading, or right away if the player is already there. */
	ReachMap
};

USTRUCT(BlueprintType)
struct FDPObjective
{
	GENERATED_BODY()

	/** Shown on the HUD, e.g. "Get to Mr. Lancer's class". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	EDPObjectiveType Type = EDPObjectiveType::ReachArea;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName TargetTag;

	/** Overshadow: while this step is current, actors with this tag can be overshadowed; doing so reports a Custom event with this tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName AllowOvershadowTag;

	/** How many events are needed (e.g. ghosts to defeat). 0 for DefeatGhosts = the whole wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (EditCondition = "Type == EDPObjectiveType::Wait"))
	float WaitSeconds = 0.f;

	/** Dialogue scene played when the objective begins (rows Name_1, Name_2 ...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName DialogueOnStart;

	/** Dialogue scene played when the objective is done, before the next one begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName DialogueOnComplete;

	/** Secret Rule Off: during this step nobody "catches" Danny changing form (use where the story needs him to change in front of people). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bSecretRuleOff = false;

	/** No Driving: the car cannot be used during this step (a step that is meant to be walked or flown). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bNoDriving = false;

	/** When this step is done, open this map and carry on with the next step there (None = stay in this map). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Travel")
	FName OpenMapOnComplete;

	/** After that map has opened, the player is put at the actor with this tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Travel")
	FName OpenMapArrivalTag;

	/** This step happens at night: the sky and sun go dark and the street lamps come on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|World")
	bool bNight = false;

	/** At night: the street lamps go out one after another when this step begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|World")
	bool bLampsOut = false;

	/** The hunter is on Danny's trail: the Tracked meter fills while he is a ghost outdoors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|World")
	bool bTracked = false;

	/** A game tip shown in a box at the top of the screen when this objective is done (empty for none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (MultiLine = true))
	FText TipOnComplete;

	/** A game tip shown when this objective begins (after its DialogueOnStart, if any). Empty for none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (MultiLine = true))
	FText TipOnStart;

	/** A dark full-screen card with this line ("The next day") shown for a few seconds as the step begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText TimeCard;

	/** Powers unlocked when this objective is done (e.g. the transformation). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TArray<EDPPower> UnlockPowers;

	/** Story flags set when this objective is done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TArray<FName> SetStoryFlags;

	/** Actor tag the HUD marker points at (e.g. a teleporter tagged WP_ToFentonWorks). If no actor in the current map has it, or it is empty, the marker points at the objective's own trigger (Reach Area) or character (Interact). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName WaypointTag;

	/**
	 * Custom objectives: done as soon as this true/false variable on Danny's character is true,
	 * e.g. "GoneGhost?" for "Go ghost on purpose". Leave empty for objectives completed some other way.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Player")
	FName CompleteWhenPlayerIs;

	/** No HUD marker for this objective (the player has to look for it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bHideMarker = false;

	/** Cutscene objectives: the Level Sequence to play. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Cutscene")
	TSoftObjectPtr<ULevelSequence> Cutscene;

	/** Cutscene objectives: seconds into the cutscene before DialogueOnStart begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Cutscene", meta = (ClampMin = "0"))
	float DialogueDelay = 0.f;

	/** Friends who start walking with Danny when this objective begins (they keep following across maps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Followers")
	TArray<EDPCompanion> StartFollowing;

	/** Friends who stop following when this objective begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Followers")
	TArray<EDPCompanion> StopFollowing;

	/** When the objective ends, the player is moved to the actor with this tag (e.g. where the cutscene left Danny). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName TeleportPlayerTo;

	/** Function or custom event (no inputs) called on Danny's character when the objective begins, e.g. SetFenton. Several can be listed with commas: "GoGhost,ResetGoghost" plays his full transformation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Player")
	FName CallOnPlayerOnStart;

	/** Function or custom event (no inputs) called on Danny's character when the objective is done, e.g. SetPhantom after the transformation scene. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Player")
	FName CallOnPlayerOnComplete;

	/** If this story flag is set, the step is passed over without being done (and without its flags or rewards),
	 *  e.g. uploading Technus when he was destroyed instead of caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName SkipIfStoryFlag;

	/** When this step starts (after its dialogue), the town map opens by itself with the actor tagged this marked "Go here". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName OpenTownMapAtTag;
};

/** One story mission: objectives in order, then rewards. Create in the editor as a Data Asset of this class. */
UCLASS(BlueprintType)
class DANNYPHANTOM_API UDPMissionData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** e.g. "M1". Recorded as complete in the progress save. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName MissionId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FDPObjective> Objectives;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dialogue")
	FName DialogueOnStart;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dialogue")
	FName DialogueOnComplete;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards")
	TArray<EDPPower> RewardPowers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards")
	TArray<EDPCompanion> RewardCompanions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards")
	TMap<EDPZone, EDPZoneState> ZoneChanges;

	/** Zones liberated by this mission (sets Peaceful and unlocks the zone power). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards")
	TArray<EDPZone> LiberateZones;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards")
	TArray<FName> RewardStoryFlags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards", meta = (ClampMin = "0"))
	int32 RewardUpgradePoints = 0;

	/** Money paid when the mission is finished. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rewards", meta = (ClampMin = "0"))
	int32 RewardMoney = 0;

	/** Started automatically when this mission ends (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TSoftObjectPtr<UDPMissionData> NextMission;

	/** Map to open after the mission ends (optional), e.g. /Game/ThirdPerson/Maps/FentonWorks/FentonWorks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TSoftObjectPtr<UWorld> TravelToMapOnComplete;
};
