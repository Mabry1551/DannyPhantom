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

	/** Nothing can be bought here until this story flag is set (set when Technus is uploaded to the Fentons' secure computer). None = always open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	FName RequiredStoryFlag = TEXT("UpgradesUnlocked");

	/** Shown instead of the menu while the shop is still locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (MultiLine = true))
	FText LockedTip = NSLOCTEXT("DP", "ShopLocked", "You can't buy anything yet. Buying opens up later in the story.");

	/** Shown instead when the shops can never open in this game: Technus was destroyed, not caught and uploaded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	FText NeverOpenTip = NSLOCTEXT("DP", "ShopNeverOpen", "Closed for good. With Technus destroyed there was nothing to load into the Fentons' secure computer, and the town's shops never opened up to you.");

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	virtual void HandleUsed(AActor* Interactor);

	bool IsUnlocked() const;
};
