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
