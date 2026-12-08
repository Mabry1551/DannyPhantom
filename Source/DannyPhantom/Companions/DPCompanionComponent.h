#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/DPTypes.h"
#include "DPCompanionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnFollowChanged, bool, bFollowing);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnPresenceChanged, bool, bPresent);

/**
 * Add to Sam, Tucker and Jazz. Follow/wait: waiting stops the companion and pauses their AI,
 * following resumes it (the bool blackboard key FollowKeyName is also set if the blackboard has it).
 * In the open world (bOnlyWhenActive) it hides the companion unless they are unlocked and active.
 */
UCLASS(ClassGroup = (DannyPhantom), meta = (BlueprintSpawnableComponent))
class DANNYPHANTOM_API UDPCompanionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDPCompanionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
	EDPCompanion Companion = EDPCompanion::Sam;

	/**
	 * True for the companion placed in the open world: present only when unlocked and active.
	 * False for story placements (missions, Fenton Works swap spot) that should always be there.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
	bool bOnlyWhenActive = true;

	/** Blackboard bool the follower behavior tree reads. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
	FName FollowKeyName = TEXT("ShouldFollow");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
	bool bFollowByDefault = true;

	UFUNCTION(BlueprintPure, Category = "Companion")
	bool IsFollowing() const { return bFollowing; }

	UFUNCTION(BlueprintCallable, Category = "Companion")
	void SetFollowing(bool bNewFollowing);

	/** Follow <-> wait. Bind to the talk/interact prompt. */
	UFUNCTION(BlueprintCallable, Category = "Companion")
	void ToggleFollowing();

	/** At the Fenton Works swap spot: makes this companion the active one. */
	UFUNCTION(BlueprintCallable, Category = "Companion")
	bool MakeActiveCompanion();

	UFUNCTION(BlueprintPure, Category = "Companion")
	bool IsPresent() const { return bPresent; }

	UPROPERTY(BlueprintAssignable, Category = "Companion")
	FDPOnFollowChanged OnFollowChanged;

	UPROPERTY(BlueprintAssignable, Category = "Companion")
	FDPOnPresenceChanged OnPresenceChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleCompanionsChanged();

	void RefreshPresence();
	void ApplyPresence(bool bNewPresent);
	void ApplyAIState() const;

	bool bFollowing = true;
	bool bPresent = true;
};
