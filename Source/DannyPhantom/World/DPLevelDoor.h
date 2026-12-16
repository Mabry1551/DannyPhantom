#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPLevelDoor.generated.h"

class UDPInteractableComponent;

/**
 * A door to another map that the player uses on purpose (Interact), instead of walking into a teleport zone by
 * accident. The screen fades, the next map opens, and the player arrives at Arrival Location (the same spawn names
 * the teleport zones use, e.g. Spawn_3). Replaces Zone, if set, is switched off while this door is in the level.
 */
UCLASS()
class DANNYPHANTOM_API ADPLevelDoor : public AActor
{
	GENERATED_BODY()

public:
	ADPLevelDoor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Map to open, e.g. OpenWorldMap or FentonWorks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	FName LevelName;

	/** Where the player arrives there (written to the game instance's Location, as the teleport zones do). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	FString ArrivalLocation;

	/** A teleport zone this door stands in for. It is hidden and stops working while the door is here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	TObjectPtr<AActor> ReplacesZone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0"))
	float FadeSeconds = 0.6f;

	/** If set, the door stays locked until this story flag is set (e.g. OpsCenterUnlocked). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Lock")
	FName RequiredStoryFlag;

	/** Prompt shown while locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Lock")
	FText LockedPrompt = NSLOCTEXT("DP", "DoorLocked", "Locked");

	/** Dialogue scene played when the player tries it while locked (none: nothing is said). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Lock")
	FName LockedDialogue;

	/** A person's own front door: it only opens while Danny is overshadowing them (an actor tagged Owner:<this name>). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Lock")
	FName OwnerHost;

	bool IsLocked() const;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	void Travel();

	void RefreshPrompt();

	FTimerHandle TravelTimer;
	FTimerHandle PromptTimer;
	FText OpenPrompt;
	bool bUsed = false;
};
