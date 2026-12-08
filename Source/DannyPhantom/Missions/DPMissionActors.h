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

	/** Spawned by the mission to follow Danny in a map that has no placed copy of this friend. */
	bool bSpawnedFollower = false;

	/** Sets mesh, scale and animations from the friend's defaults (used for spawned followers). */
	void ApplyCompanionDefaults(EDPCompanion InCompanion);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void RefreshVisibility(UDPMissionData* Mission = nullptr);

	void PlayLoop(UAnimationAsset* Anim);

	bool bFollowing = false;
	bool bNavFailed = false;
	float FollowSide = 0.f;
	float RepathTimer = 0.f;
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

protected:
	virtual void BeginPlay() override;

private:
	void Check();

	FTimerHandle CheckTimer;
};
