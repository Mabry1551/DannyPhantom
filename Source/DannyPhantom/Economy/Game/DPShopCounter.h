#pragma once

#include "CoreMinimal.h"
#include "Economy/EcoShopCounter.h"
#include "DPShopCounter.generated.h"

class UDPInteractableComponent;

/**
 * A shop counter for this game: walk up as Danny Fenton and use the interact button. It does not work for the ghost
 * boy (people do not serve him), and it steps aside while a mission step needs the interact button nearby.
 */
UCLASS()
class DANNYPHANTOM_API ADPShopCounter : public AEcoShopCounter
{
	GENERATED_BODY()

public:
	ADPShopCounter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UDPInteractableComponent> Interactable;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);
};
