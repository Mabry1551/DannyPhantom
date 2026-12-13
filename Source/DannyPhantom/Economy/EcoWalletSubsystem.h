#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Economy/EcoTypes.h"
#include "EcoWalletSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FEcoOnMoneyChanged, int32, NewAmount, int32, Change, FText, Reason);
DECLARE_DELEGATE_RetVal_OneParam(FText, FEcoCanBuy, const FEcoShopItem&);
DECLARE_DELEGATE_OneParam(FEcoApplyItem, const FEcoShopItem&);
DECLARE_DELEGATE_RetVal_OneParam(bool, FEcoHasFlag, FName);
DECLARE_MULTICAST_DELEGATE(FEcoOnDataReplaced);

/**
 * The player's money and what they have bought. Knows nothing about the game it is in:
 *  - the game saves and loads GetData() / SetData() with its own progress
 *  - the game binds CanBuyItem (a reason why not, or empty), ApplyItem (do what the item does) and HasFlag
 */
UCLASS()
class DANNYPHANTOM_API UEcoWalletSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UEcoWalletSubsystem* Get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Economy")
	int32 GetMoney() const { return Data.Money; }

	UFUNCTION(BlueprintPure, Category = "Economy")
	bool CanAfford(int32 Price) const { return Data.Money >= Price; }

	/** Gives money. Reason is shown beside the "+25" on screen. */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void AddMoney(int32 Amount, FText Reason);

	/** Takes money if there is enough. Returns false (and takes nothing) if there is not. */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	bool SpendMoney(int32 Amount, FText Reason);

	/** A payout that can only ever be taken once per save (a money pickup, a bonus). False if already taken. */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	bool CollectPickup(FName Id, int32 Amount, FText Reason);

	UFUNCTION(BlueprintPure, Category = "Economy")
	bool IsPickupCollected(FName Id) const { return Data.CollectedPickups.Contains(Id); }

	UFUNCTION(BlueprintPure, Category = "Economy")
	int32 GetPurchaseCount(FName ItemId) const { return Data.Purchases.FindRef(ItemId); }

	/** All the Amounts bought so far for one effect name, added up. */
	UFUNCTION(BlueprintPure, Category = "Economy")
	float GetEffectTotal(FName Effect) const { return Data.EffectTotals.FindRef(Effect); }

	/** False while the item's RequiredFlag is not set: shops leave it out. */
	UFUNCTION(BlueprintPure, Category = "Economy")
	bool IsItemOffered(const FEcoShopItem& Item) const;

	/** Why the item cannot be bought right now ("Sold out", "Can't afford", ...). Empty if it can. */
	UFUNCTION(BlueprintPure, Category = "Economy")
	FText WhyNot(const FEcoShopItem& Item) const;

	/** Buys it if possible. OutMessage is a line for the shop menu either way. */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	bool TryBuy(const FEcoShopItem& Item, FText& OutMessage);

	const FEcoWalletData& GetData() const { return Data; }
	void SetData(const FEcoWalletData& NewData);

	UPROPERTY(BlueprintAssignable, Category = "Economy")
	FEcoOnMoneyChanged OnMoneyChanged;

	FEcoCanBuy CanBuyItem;
	FEcoApplyItem ApplyItem;
	FEcoHasFlag HasFlag;
	FEcoOnDataReplaced OnDataReplaced;

private:
	UPROPERTY()
	FEcoWalletData Data;
};
