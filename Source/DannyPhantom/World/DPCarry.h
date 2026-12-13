#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPCarry.generated.h"

class UDPInteractableComponent;
class UStaticMeshComponent;
class UBoxComponent;

/**
 * Something Danny can pick up and carry to a drop spot (a crate, a box of gear).
 * Interact picks it up; it rides in front of him. He can only walk while carrying: going ghost or flying puts it down.
 * Interact at an ADPCarrySpot with the same ObjectiveTag sets it down there and reports a Custom mission event.
 */
UCLASS()
class DANNYPHANTOM_API ADPCarryItem : public AActor
{
	GENERATED_BODY()

public:
	ADPCarryItem();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** The Custom mission step this belongs to. It can only be picked up while that step is the current one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
	FName ObjectiveTag;

	/** Shown as a game tip the first time it is picked up (empty for none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (MultiLine = true))
	FText TipOnPickup;

	/** Only present during these missions (empty = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
	TArray<FName> OnlyDuringMissions;

	bool IsCarriedBy(const AActor* Who) const;
	void Deliver(const FVector& Where, const FRotator& Facing);

	/** The item this player is carrying, if any. */
	static ADPCarryItem* GetCarried(const AActor* Player);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);

	void PutDown();

	TWeakObjectPtr<class ACharacter> Carrier;
	bool bDelivered = false;
	bool bTipShown = false;
	float StateTimer = 0.f;
};

/** Where carried items are set down. Counts them and tells the mission. */
UCLASS()
class DANNYPHANTOM_API ADPCarrySpot : public AActor
{
	GENERATED_BODY()

public:
	ADPCarrySpot();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry")
	TObjectPtr<UDPInteractableComponent> Interactable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
	FName ObjectiveTag;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);

	int32 Delivered = 0;
};
