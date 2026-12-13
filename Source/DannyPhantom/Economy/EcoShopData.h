#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Economy/EcoTypes.h"
#include "EcoShopData.generated.h"

/** A shop: its name, what the shopkeeper says, and what is for sale. Make one data asset per shop. */
UCLASS(BlueprintType)
class DANNYPHANTOM_API UEcoShopData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	FText ShopName;

	/** Shown under the name when the menu opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (MultiLine = true))
	FText Greeting;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TArray<FEcoShopItem> Items;
};
