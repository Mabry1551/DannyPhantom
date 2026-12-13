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

/** A console in the Ops Center: use it to see the town map, or a scanner readout of the haunted zones left. */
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

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);
};
