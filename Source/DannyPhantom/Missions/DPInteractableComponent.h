#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DPInteractableComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnInteracted, AActor*, Interactor);

/** Makes an actor interactable with the Interact button (story NPCs, lockers, the portal switch ...). */
UCLASS(ClassGroup = (DannyPhantom), meta = (BlueprintSpawnableComponent))
class DANNYPHANTOM_API UDPInteractableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDPInteractableComponent();

	/** Reported to the mission as an Interact event with this tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	FName InteractTag;

	/** Dialogue scene played when used (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	FName DialogueScene;

	/** Shown as "Interact: <PromptText>". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	FText PromptText = NSLOCTEXT("DP", "DefaultPrompt", "Talk");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact", meta = (ClampMin = "50"))
	float InteractRadius = 250.f;

	/** If true, only usable while the current mission objective is "Interact" with this tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	bool bOnlyDuringObjective = false;

	/** A person: cannot be talked to while Danny is in ghost form (until the town trusts Phantom). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	bool bNotAsGhost = false;

	/** Using this sets a story flag (e.g. to count optional things the player did). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	FName StoryFlagOnUse;

	/** Only usable once this mission has been finished (empty = no such rule). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	FName RequiredMissionComplete;

	/** Only usable while this story flag is NOT set (e.g. a one-time talk that sets the same flag). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	FName BlockedByStoryFlag;

	/** A game tip shown when this is used (empty for none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact", meta = (MultiLine = true))
	FText TipOnUse;

	/** Small talk: steps aside whenever the current mission step is itself a "talk to / use" step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	bool bYieldToObjectives = false;

	/** If any are listed, one of these dialogue scenes is played each time (never the same twice in a row). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	TArray<FName> RandomScenes;

	/** Friendly scenes for ghost Danny. With any listed, a person who refuses ghosts will still talk to him if they are a big fan of his (reputation). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	TArray<FName> PhantomScenes;

	int32 LastRandom = -1;

	UPROPERTY(BlueprintAssignable, Category = "Interact")
	FDPOnInteracted OnInteracted;

	UFUNCTION(BlueprintPure, Category = "Interact")
	bool CanInteract(const AActor* Interactor) const;

	UFUNCTION(BlueprintCallable, Category = "Interact")
	void Interact(AActor* Interactor);

	static const TArray<TWeakObjectPtr<UDPInteractableComponent>>& GetAll() { return All; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	static TArray<TWeakObjectPtr<UDPInteractableComponent>> All;
};
