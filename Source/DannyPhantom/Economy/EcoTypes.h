#pragma once

#include "CoreMinimal.h"
#include "EcoTypes.generated.h"

class UTexture2D;

/**
 * One thing a shop sells. What buying it does is named by Effect; the game decides what each effect name means
 * (see the game-side glue), so the shop code itself knows nothing about any particular game.
 */
USTRUCT(BlueprintType)
struct FEcoShopItem
{
	GENERATED_BODY()

	/** Unique name used to count purchases (stock limits). Leave empty to use the item's display name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	int32 Price = 10;

	/** Optional picture. Without one, a square of Colour is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FLinearColor Colour = FLinearColor(0.9f, 0.7f, 0.2f);

	/** What it does, by name, e.g. "Health". The game handles each name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName Effect;

	/** How much of the effect, e.g. health restored. Amounts of every purchase are also added up per effect and saved. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	float Amount = 0.f;

	/** Extra word for the effect, e.g. the name of a flag to set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName Param;

	/** How many times it can be bought in one save. 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	int32 MaxPurchases = 0;

	/** If set, the item is only offered once the game says this flag is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName RequiredFlag;

	FName ResolvedId() const { return ItemId.IsNone() ? FName(*Name.ToString()) : ItemId; }
};

/** Everything the wallet remembers. Save this with the rest of the game's progress. */
USTRUCT(BlueprintType)
struct FEcoWalletData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Wallet")
	int32 Money = 0;

	/** One-time payouts already taken (money pickups, bonuses), by name. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Wallet")
	TSet<FName> CollectedPickups;

	/** How many of each item have been bought. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Wallet")
	TMap<FName, int32> Purchases;

	/** The Amounts of everything bought, added up per effect name (so lasting upgrades can be re-applied after a load). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Wallet")
	TMap<FName, float> EffectTotals;
};
