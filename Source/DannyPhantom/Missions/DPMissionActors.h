#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Missions/DPMissionTypes.h"
#include "DPMissionActors.generated.h"

class UBoxComponent;
class UDPInteractableComponent;
class UAnimationAsset;

/** Box the player walks into to complete a "ReachArea" objective with the same tag. Invisible in game. */
UCLASS()
class DANNYPHANTOM_API ADPObjectiveTrigger : public AActor
{
	GENERATED_BODY()

public:
	ADPObjectiveTrigger();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName ObjectiveTag;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<UBoxComponent> Box;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};

/**
 * A character used in story scenes (Dash, Mr. Lancer, Paulina, or stand-ins). Set its mesh and either an
 * Anim Class or an IdleAnimation. Talking to it plays its dialogue and reports an Interact event.
 */
UCLASS()
class DANNYPHANTOM_API ADPStoryNPC : public ACharacter
{
	GENERATED_BODY()

public:
	ADPStoryNPC();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story NPC")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Looping animation if the mesh has no Anim Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC")
	TObjectPtr<UAnimationAsset> IdleAnimation;

	/** Only show this NPC while one of these missions is active (empty = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC")
	TArray<FName> OnlyDuringMissions;

	/** Which friend this is. Missions use it to make them walk with Danny (Start Following on an objective). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC|Follow")
	EDPCompanion Companion = EDPCompanion::None;

	/** Played while following at walking speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC|Follow")
	TObjectPtr<UAnimationAsset> WalkAnimation;

	/** Played while following at running speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC|Follow")
	TObjectPtr<UAnimationAsset> RunAnimation;

	/** Walk with the player (SideOffset: cm to the player's right, negative = left). */
	UFUNCTION(BlueprintCallable, Category = "Story NPC|Follow")
	void SetFollowPlayer(bool bFollow, float SideOffset = 0.f);

	UFUNCTION(BlueprintPure, Category = "Story NPC|Follow")
	bool IsFollowingPlayer() const { return bFollowing; }

	/** Tag of the actor this character walks to when told to leave (e.g. a point at the front door). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC|Leave")
	FName LeaveToTag;

	/** Once this story flag is set the character stays gone, including after the level is loaded again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC|Leave")
	FName GoneAfterStoryFlag;

	/** Walks to the Leave To Tag actor (finding a path through the house) and disappears there. */
	UFUNCTION(BlueprintCallable, Category = "Story NPC|Leave")
	void Leave();

	/** Runs to the actor with this tag and disappears there until the level is loaded again (used when they see a ghost). */
	UFUNCTION(BlueprintCallable, Category = "Story NPC|Leave")
	void RunAway(FName DoorTag);

	/** Runs to the actor tagged Leave To Tag (for relays, which call functions with no inputs). */
	UFUNCTION(BlueprintCallable, Category = "Story NPC")
	void RunToLeaveTag() { RunAway(LeaveToTag); }

	/** A sound that plays from this character while they are there (e.g. the music Jazz is listening to). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC")
	TObjectPtr<class USoundBase> AmbientSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC")
	float AmbientSoundDistance = 1400.f;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> AmbientAudio;

	/** When their mission ends, they walk toward the next objective's marker and vanish once Danny is not looking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC")
	bool bWalkOffAtMissionEnd = false;

	/** After walking or running to Leave To Tag they stay there instead of disappearing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story NPC")
	bool bStayWhereTheyGo = false;

	/** Spawned by the mission to follow Danny in a map that has no placed copy of this friend. */
	bool bSpawnedFollower = false;

	/** Sets mesh, scale and animations from the friend's defaults (used for spawned followers). */
	void ApplyCompanionDefaults(EDPCompanion InCompanion);

	/** For characters moved by a script rather than by their own legs: show the walking loop, or the standing one. */
	void ShowWalking(bool bWalking);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void RefreshVisibility(UDPMissionData* Mission = nullptr);

	void PlayLoop(UAnimationAsset* Anim);

	void TickLeave(float DeltaSeconds);
	void BeGone();
	bool bLeaving = false;
	bool bWalkingOff = false;
	void StartWalkOff();
	bool bRunning = false;
	bool bGone = false;
	FVector LeaveGoal = FVector::ZeroVector;
	float LeaveTime = 0.f;
	bool bFollowing = false;
	bool bWalkingToPlayer = false;
	bool bNavFailed = false;
	float FollowSide = 0.f;
	float RepathTimer = 0.f;
	FVector StuckCheckPos = FVector::ZeroVector;
	float StuckTime = 0.f;
	int32 StuckTries = 0;
	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> CurrentLoop;
};

/**
 * Spawns a wave of ghosts when the current objective is DefeatGhosts with this tag, and reports each
 * defeat (and the whole wave cleared) to the mission.
 */
UCLASS()
class DANNYPHANTOM_API ADPGhostWave : public AActor
{
	GENERATED_BODY()

public:
	ADPGhostWave();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	FName WaveTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	TSubclassOf<APawn> GhostClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "1"))
	int32 GhostCount = 3;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wave")
	TObjectPtr<UBoxComponent> Area;

	/** For ghosts inside a building: they float, circle Danny and shoot instead of chasing on foot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	bool bIndoorFlight = false;

	/** For ghosts out in the open: they fly in close, shoot often, run when weak and fade away if left alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	bool bOutdoorSkirmish = false;

	/** Flying ghosts from this wave stay within this distance of the wave actor (0 = go anywhere). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	float LeashRadius = 0.f;

	/** A named ghost rather than a small one: tagged "Boss" (the thermos only takes it when it is nearly beaten) and it never runs away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Boss")
	bool bBoss = false;

	/** Health of each ghost from this wave, as a multiple of what its Blueprint gives it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Boss", meta = (ClampMin = "0.1"))
	float HealthScale = 1.f;

	/** Size of each ghost from this wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Boss", meta = (ClampMin = "0.2"))
	float GhostScale = 1.f;

	UFUNCTION(BlueprintCallable, Category = "Wave")
	void SpawnWave();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);

	UFUNCTION()
	void HandleGhostDestroyed(AActor* DestroyedActor);

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<APawn>> Alive;

	bool bSpawned = false;
};

/** Starts a mission when the level begins or when the player walks in, unless it is already done. */
UCLASS()
class DANNYPHANTOM_API ADPMissionStarter : public AActor
{
	GENERATED_BODY()

public:
	ADPMissionStarter();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UDPMissionData> Mission;

	/** Start as soon as the level begins (otherwise when the player enters the box). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bStartOnBeginPlay = false;

	/** Only start once this mission is complete (empty = no requirement). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName RequiresMission;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UBoxComponent> Box;

	UFUNCTION(BlueprintCallable, Category = "Mission")
	bool TryStart();

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};

/** A spot the player can use with the Interact button (the portal, the jumpsuit locker, the portal switch). Invisible in game. */
UCLASS()
class DANNYPHANTOM_API ADPInteractPoint : public AActor
{
	GENERATED_BODY()

public:
	ADPInteractPoint();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interact")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interact")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Optional object to show at this spot (e.g. the Fenton Thermos on a shelf). Leave its mesh empty for an invisible spot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interact")
	TObjectPtr<class UStaticMeshComponent> Prop;

	/** The spot (and its object) only exists while one of these missions is active (empty = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	TArray<FName> OnlyDuringMissions;

	/** The object disappears once the player has used the spot (they picked it up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	bool bHidePropWhenUsed = true;

	/** If set, the spot stays with this actor wherever a mission moves them (e.g. small talk with a person). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	TObjectPtr<AActor> FollowActor;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void RefreshVisibility(UDPMissionData* Mission = nullptr);

	UFUNCTION()
	void HandleUsed(AActor* Interactor);

	bool bUsed = false;
};

/**
 * Makes the listed characters run out of the house when they see Danny in his ghost form. They stay away until
 * the level is loaded again (Danny comes back in), and they only run if they can actually see him.
 * Works on story characters and on ordinary character Blueprints such as BP_Jazz.
 */
UCLASS()
class DANNYPHANTOM_API ADPGhostFormWatcher : public AActor
{
	GENERATED_BODY()

public:
	ADPGhostFormWatcher();

	/** The people who are scared of the ghost boy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	TArray<TObjectPtr<AActor>> Targets;

	/** Tag of the actor they run to (the front door). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	FName DoorTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher", meta = (ClampMin = "100"))
	float SightDistance = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher", meta = (ClampMin = "100"))
	float RunSpeed = 520.f;

	/** Once this story flag is set nobody runs any more (for later in the story, when the family knows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	FName StopAfterStoryFlag;

	/** People who ran out come back this many seconds later, once the ghost is gone (0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	float ReturnAfterSeconds = 30.f;

	virtual void Tick(float DeltaSeconds) override;

private:
	struct FRunner
	{
		TWeakObjectPtr<ACharacter> Who;
		float Time = 0.f;
		FVector Home = FVector::ZeroVector;
		float WalkSpeed = 0.f;
	};
	TArray<FRunner> Runners;
	TArray<FRunner> Away;
	TSet<TWeakObjectPtr<AActor>> Started;
};

/**
 * Calls a function or custom event on other actors once a story flag is set, including straight after loading
 * a level where the flag is already set. Example: flag "PortalOpen" calls ActivatePortal on the Fenton portal.
 */
UCLASS()
class DANNYPHANTOM_API ADPStoryFlagRelay : public AActor
{
	GENERATED_BODY()

public:
	ADPStoryFlagRelay();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay")
	FName StoryFlag;

	/** Actors to call. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay")
	TArray<TObjectPtr<AActor>> Targets;

	/** Function or custom event name on the targets (no parameters), e.g. ActivatePortal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay")
	FName FunctionName;

	/**
	 * Components on the targets to set off, by name: an Actor Sequence plays (e.g. OpenDoor), a sound plays,
	 * anything else is made visible (e.g. NS_Portal).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay")
	TArray<FName> TriggerComponents;

	/**
	 * Until the flag is set, the Trigger Components are hidden and (for meshes) walk-through.
	 * Use for parts of a building that only appear later in the story.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay")
	bool bHideUntilFlag = false;

	/** Components on the targets to hide when the flag fires, by name (e.g. PortalDeep when the portal comes on). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay")
	TArray<FName> HideComponents;

	/** Seconds to wait after the flag is set. Skipped if the flag was already set when the level loaded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relay", meta = (ClampMin = "0"))
	float Delay = 0.f;

protected:
	virtual void BeginPlay() override;

private:
	void Check();
	void Fire();

	FTimerHandle CheckTimer;
	bool bCheckedOnce = false;
};

/**
 * Watches an enemy that is already placed in the level (e.g. a boss Blueprint) and tells the mission when it is
 * beaten or captured, the same way a ghost wave does. Can also mark it as a boss for the thermos.
 */
UCLASS()
class DANNYPHANTOM_API ADPDefeatWatcher : public AActor
{
	GENERATED_BODY()

public:
	ADPDefeatWatcher();

	/** The placed enemy to watch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	TObjectPtr<AActor> Target;

	/** Reported as a "defeat ghosts" event with this tag when the target is gone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	FName ReportTag;

	/** Tags the target "Boss": the thermos only takes it when it is nearly beaten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watcher")
	bool bBoss = true;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleTargetDestroyed(AActor* DestroyedActor);
};
