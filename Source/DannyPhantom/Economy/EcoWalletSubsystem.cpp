#include "Economy/EcoWalletSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

UEcoWalletSubsystem* UEcoWalletSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UEcoWalletSubsystem>() : nullptr;
}

void UEcoWalletSubsystem::AddMoney(int32 Amount, FText Reason)
{
	if (Amount <= 0)
	{
		return;
	}
	Data.Money += Amount;
	OnMoneyChanged.Broadcast(Data.Money, Amount, Reason);
}

bool UEcoWalletSubsystem::SpendMoney(int32 Amount, FText Reason)
{
	if (Amount < 0 || Data.Money < Amount)
	{
		return false;
	}
	if (Amount > 0)
	{
		Data.Money -= Amount;
		OnMoneyChanged.Broadcast(Data.Money, -Amount, Reason);
	}
	return true;
}

bool UEcoWalletSubsystem::CollectPickup(FName Id, int32 Amount, FText Reason)
{
	if (Id.IsNone() || Data.CollectedPickups.Contains(Id))
	{
		return false;
	}
	Data.CollectedPickups.Add(Id);
	AddMoney(Amount, Reason);
	return true;
}

bool UEcoWalletSubsystem::IsItemOffered(const FEcoShopItem& Item) const
{
	return Item.RequiredFlag.IsNone() || (HasFlag.IsBound() && HasFlag.Execute(Item.RequiredFlag));
}

FText UEcoWalletSubsystem::WhyNot(const FEcoShopItem& Item) const
{
	if (!IsItemOffered(Item))
	{
		return NSLOCTEXT("Eco", "NotYet", "Not available yet");
	}
	if (Item.MaxPurchases > 0 && GetPurchaseCount(Item.ResolvedId()) >= Item.MaxPurchases)
	{
		return NSLOCTEXT("Eco", "SoldOut", "Sold out");
	}
	if (!CanAfford(Item.Price))
	{
		return NSLOCTEXT("Eco", "CantAfford", "Can't afford");
	}
	if (CanBuyItem.IsBound())
	{
		return CanBuyItem.Execute(Item);
	}
	return FText::GetEmpty();
}

bool UEcoWalletSubsystem::TryBuy(const FEcoShopItem& Item, FText& OutMessage)
{
	OutMessage = WhyNot(Item);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}
	if (!SpendMoney(Item.Price, Item.Name))
	{
		OutMessage = NSLOCTEXT("Eco", "CantAfford", "Can't afford");
		return false;
	}
	Data.Purchases.FindOrAdd(Item.ResolvedId())++;
	if (!Item.Effect.IsNone())
	{
		Data.EffectTotals.FindOrAdd(Item.Effect) += Item.Amount;
	}
	ApplyItem.ExecuteIfBound(Item);
	OutMessage = FText::Format(NSLOCTEXT("Eco", "Bought", "Bought: {0}"), Item.Name);
	return true;
}

void UEcoWalletSubsystem::SetData(const FEcoWalletData& NewData)
{
	Data = NewData;
	OnDataReplaced.Broadcast();
	OnMoneyChanged.Broadcast(Data.Money, 0, FText::GetEmpty());
}
