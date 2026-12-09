#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DPPlayerInteractComponent.generated.h"

class UInputAction;
class UDPInteractableComponent;

/**
 * Add to the player character. Listens to IA_Interact alongside the existing Blueprint input:
 * skips dialogue lines while one is playing, otherwise uses the nearest DPInteractable and shows its prompt.
 */
UCLASS(ClassGroup = (DannyPhantom), meta = (BlueprintSpawnableComponent))
class DANNYPHANTOM_API UDPPlayerInteractComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDPPlayerInteractComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	TSoftObjectPtr<UInputAction> InteractAction;

	UFUNCTION(BlueprintCallable, Category = "Interact")
	void TryInteract();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void TryBindInput();
	void UpdatePrompt();
	void StopHold();
	void FinishHold();
	UDPInteractableComponent* FindBest() const;

	FTimerHandle BindTimer;
	FTimerHandle PromptTimer;
	bool bBound = false;
	FTimerHandle HoldTimer;

public:
	/** Seconds Interact must be held to empty the thermos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	float EmptyThermosHoldTime = 0.9f;
};
