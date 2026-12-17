#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPOpsTerminal.generated.h"

class UDPInteractableComponent;

UENUM(BlueprintType)
enum class EDPOpsTerminalMode : uint8
{
	/** Opens the town map screen (zones, reputation, objectives). */
	TownMap,
	/** Shows how many zones in town are still haunted. */
	ZoneScanner
};

/**
 * A console in the Ops Center: use it to see the town map, or a scanner readout of the haunted zones left.
 * It is locked until its RequiredStoryFlag is set. By default that is TechnusInComputer: with Technus in the thermos,
 * using the locked console lets him out into it, which unlocks it. If he was sent back through the portal instead,
 * the flag is never set and the console stays locked. Clear RequiredStoryFlag for a console that always works.
 */
UCLASS()
class DANNYPHANTOM_API ADPOpsTerminal : public AActor
{
	GENERATED_BODY()

public:
	ADPOpsTerminal();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Terminal")
	TObjectPtr<UDPInteractableComponent> Interactable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	EDPOpsTerminalMode Mode = EDPOpsTerminalMode::TownMap;

	/** The console stays locked until this story flag is set. None: never locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Lock")
	FName RequiredStoryFlag = TEXT("TechnusInComputer");

	/** Prompt shown while locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Lock")
	FText LockedPrompt = NSLOCTEXT("DP", "ConsoleLocked", "Console (locked)");

	/** Prompt shown while locked and Technus is in the thermos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Lock")
	FText ReleasePrompt = NSLOCTEXT("DP", "ConsoleRelease", "Let Technus out into the console");

	/** What the screen says when the player tries it while locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Lock")
	FText LockedTip = NSLOCTEXT("DP", "ConsoleLockedTip", "The console is locked. It needs a ghost who can run machines from the inside.");

	UFUNCTION(BlueprintPure, Category = "Terminal|Lock")
	bool IsLocked() const;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	void RefreshPrompt();

	FTimerHandle PromptTimer;
	FText OpenPrompt;
};
