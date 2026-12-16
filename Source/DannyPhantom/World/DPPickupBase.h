#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPPickupBase.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class URotatingMovementComponent;

/**
 * Base for one-time collectibles (homework pages, hidden upgrade-point spots). Each placed pickup is
 * collected once per save; its ID comes from the level and actor name unless PickupId is set by hand.
 */
UCLASS(Abstract)
class DANNYPHANTOM_API ADPPickupBase : public AActor
{
	GENERATED_BODY()

public:
	ADPPickupBase();

	/** Leave empty to use the level + actor name. Must be unique across the game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	FName PickupId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<URotatingMovementComponent> Spin;

	/**
	 * Optional: picking this up completes the mission step (type Custom) with this tag.
	 * If the save already has this pickup, the step completes by itself when it comes up.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	FName ReportObjectiveTag;

	UFUNCTION(BlueprintPure, Category = "Pickup")
	FName GetResolvedId() const;

	/** Called after collection, before the pickup disappears (play a sound or effect here). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Pickup")
	void OnCollected(int32 NewBalance);

protected:
	virtual void BeginPlay() override;

	/** True if this save already has this pickup. */
	virtual bool IsAlreadyCollected(const FName& Id) const PURE_VIRTUAL(ADPPickupBase::IsAlreadyCollected, return false;);

	/** Records the pickup. Returns false if it was not collected; sets the new balance. */
	virtual bool Collect(const FName& Id, int32& OutNewBalance) PURE_VIRTUAL(ADPPickupBase::Collect, return false;);

private:
	void ReportIfWanted();
	FTimerHandle ReportTimer;

	/** A mission pickup touched before its step: wait, and take it once the step comes up while Danny is still on it. */
	bool TryCollect(APawn* Pawn);
	void RetryWhileTouching();
	FTimerHandle WaitForStepTimer;
	TWeakObjectPtr<APawn> Waiting;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
