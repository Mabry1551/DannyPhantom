#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EcoShopCounter.generated.h"

class UEcoShopData;

/**
 * A place in a level where a shop can be opened. Pick the Shop data asset; call OpenShop to show the buy menu.
 * How the player triggers it (an interact prompt, a trigger box, a key) is up to the game: see the game-side counter.
 */
UCLASS(Blueprintable)
class DANNYPHANTOM_API AEcoShopCounter : public AActor
{
	GENERATED_BODY()

public:
	AEcoShopCounter();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UEcoShopData> Shop;

	/** Opens the buy menu for this player. Does nothing if a shop menu is already open or there is no Shop. */
	UFUNCTION(BlueprintCallable, Category = "Shop")
	void OpenShop(APlayerController* Player);
};
