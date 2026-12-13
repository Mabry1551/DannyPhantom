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

	/** While suspended (the player is at the wheel of a car) this shows no prompts. */
	void SetSuspended(bool bInSuspended) { bSuspended = bInSuspended; }

	/** The character has been given a new input component (taken control of again): hook the buttons up afresh. */
	void RebindInput();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	TSoftObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> OvershadowAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> SwitchTargetAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> LockOnAction;

	UFUNCTION()
	void HandleLockOn();

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> MapAction;

	UFUNCTION()
	void HandleMap();

	/** The triggers and the two keyboard wheel keys: handed to the power wheels, which decide tap or hold. */
	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> TriggerAttackAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> TriggerDefenceAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> WheelAttackAction;

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> WheelDefenceAction;

	void TrigAttackDown();
	void TrigAttackUp();
	void TrigDefenceDown();
	void TrigDefenceUp();
	void WheelAttackDown();
	void WheelAttackUp();
	void WheelDefenceDown();
	void WheelDefenceUp();

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> DefenceAction;

	UFUNCTION()
	void HandleDefence();

	UPROPERTY(EditAnywhere, Category = "Interact")
	TSoftObjectPtr<UInputAction> SprintAction;

	UFUNCTION()
	void HandleSprint();

	UFUNCTION()
	void HandleDodge();

	UFUNCTION()
	void HandleOvershadow();

	UFUNCTION()
	void HandleSwitchTarget();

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
	bool bSuspended = false;
	FTimerHandle HoldTimer;

public:
	/** Seconds Interact must be held to empty the thermos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interact")
	float EmptyThermosHoldTime = 0.9f;
};
