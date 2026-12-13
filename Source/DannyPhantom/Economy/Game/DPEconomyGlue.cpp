#include "Economy/Game/DPEconomyGlue.h"
#include "Audio/SndGameSound.h"

#include "Combat/DPPlayerGuardSubsystem.h"
#include "Core/DPPowerLibrary.h"
#include "Core/DPProgressSubsystem.h"
#include "Core/DPThermosSubsystem.h"
#include "DannyPhantom.h"
#include "Economy/EcoWalletSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/UnrealType.h"

namespace
{
	const TCHAR* HealthStat = TEXT("NewEnumerator0");
	const TCHAR* MaxHealthStat = TEXT("NewEnumerator1");
	const float BaseThermosReach = 2200.f;
	const float BaseCaptureHealth = 0.2f;

	// Calls a no-return Blueprint event on the player, putting Number into its first number input if it has one.
	bool CallWithNumber(UObject* Object, const TCHAR* Event, double Number, bool& bTookNumber)
	{
		UFunction* Fn = Object ? Object->FindFunction(Event) : nullptr;
		if (!Fn)
		{
			return false;
		}
		uint8* Buffer = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Fn->ParmsSize, 1)));
		FMemory::Memzero(Buffer, Fn->ParmsSize);
		bTookNumber = false;
		for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			It->InitializeValue_InContainer(Buffer);
			if (bTookNumber || It->HasAnyPropertyFlags(CPF_ReturnParm)) { continue; }
			if (const FDoubleProperty* D = CastField<FDoubleProperty>(*It)) { D->SetPropertyValue_InContainer(Buffer, Number); bTookNumber = true; }
			else if (const FFloatProperty* F = CastField<FFloatProperty>(*It)) { F->SetPropertyValue_InContainer(Buffer, static_cast<float>(Number)); bTookNumber = true; }
		}
		Object->ProcessEvent(Fn, Buffer);
		for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->DestroyValue_InContainer(Buffer); }
		return true;
	}
}

void UDPEconomyGlue::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UEcoWalletSubsystem* Wallet = Collection.InitializeDependency<UEcoWalletSubsystem>();
	if (Wallet)
	{
		Wallet->CanBuyItem.BindUObject(this, &UDPEconomyGlue::CanBuy);
		Wallet->ApplyItem.BindUObject(this, &UDPEconomyGlue::Apply);
		Wallet->HasFlag.BindUObject(this, &UDPEconomyGlue::HasFlag);
		Wallet->OnDataReplaced.AddUObject(this, &UDPEconomyGlue::ApplyUpgrades);
		Wallet->OnMoneyChanged.AddDynamic(this, &UDPEconomyGlue::HandleMoneyChanged);
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDPEconomyGlue::Tick), 0.5f);
}

void UDPEconomyGlue::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

APawn* UDPEconomyGlue::GetPlayer() const
{
	const APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	return PC ? PC->GetPawn() : nullptr;
}

bool UDPEconomyGlue::HasFlag(FName Flag) const
{
	const UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
	return Progress && Progress->HasStoryFlag(Flag);
}

FText UDPEconomyGlue::CanBuy(const FEcoShopItem& Item) const
{
	if (Item.Effect == TEXT("Health"))
	{
		double Health = 0.0, Max = 0.0;
		const APawn* Player = GetPlayer();
		if (Player && UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Health) && UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), MaxHealthStat, 0.0, Max) && Max > 0.0 && Health >= Max - 0.5)
		{
			return NSLOCTEXT("DP", "ShopFull", "You're not hungry - your health is full");
		}
	}
	if (Item.Effect == TEXT("StoryFlag") && !Item.Param.IsNone() && HasFlag(Item.Param))
	{
		return NSLOCTEXT("DP", "ShopOwned", "You already have this");
	}
	return FText::GetEmpty();
}

void UDPEconomyGlue::Apply(const FEcoShopItem& Item)
{
	if (Item.Effect == TEXT("Health"))
	{
		if (APawn* Player = GetPlayer())
		{
			// the player Blueprint's own Heal adds health and redraws the bar; give it the amount if it takes one
			bool bTook = false;
			double Before = 0.0, After = 0.0, Unused = 0.0;
			UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Before);
			if (!CallWithNumber(Player, TEXT("Heal"), Item.Amount, bTook) || !bTook)
			{
				UDPPowerLibrary::CallStat(Player, TEXT("Add Stat Value"), HealthStat, Item.Amount, Unused);
				CallWithNumber(Player, TEXT("Heal"), 0.0, bTook);       // only to redraw the bar
			}
			UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, After);
			UE_LOG(LogDannyPhantom, Log, TEXT("Shop: %s restored health %.0f -> %.0f"), *Item.Name.ToString(), Before, After);
		}
	}
	else if (Item.Effect == TEXT("StoryFlag"))
	{
		if (UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>())
		{
			Progress->SetStoryFlag(Item.Param);
		}
	}
	ApplyUpgrades();
}

// Lasting upgrades are worked out from what the save says was bought, so they come back after any load.
void UDPEconomyGlue::ApplyUpgrades()
{
	const UEcoWalletSubsystem* Wallet = GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>();
	if (!Wallet)
	{
		return;
	}
	if (UDPThermosSubsystem* Thermos = GetGameInstance()->GetSubsystem<UDPThermosSubsystem>())
	{
		Thermos->Reach = BaseThermosReach + Wallet->GetEffectTotal(TEXT("ThermosReach"));
		Thermos->BossCaptureHealth = FMath::Clamp(BaseCaptureHealth + Wallet->GetEffectTotal(TEXT("CaptureThreshold")), BaseCaptureHealth, 0.5f);
	}
	UDPPlayerGuardSubsystem::ExtraDamageScale = FMath::Clamp(1.f - Wallet->GetEffectTotal(TEXT("Armour")), 0.5f, 1.f);
}

void UDPEconomyGlue::HandleMoneyChanged(int32 NewAmount, int32 Change, FText Reason)
{
	if (UDPMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UDPMissionSubsystem>())
	{
		Missions->SetHudMoney(NewAmount, Change, Reason);
	}
	if (Change < 0) { UGameSoundLibrary::PlayGameSound(this, TEXT("MoneySpent")); }
	else if (Change > 0 && !Reason.ToString().Equals(TEXT("Found"))) { UGameSoundLibrary::PlayGameSound(this, TEXT("MoneyEarned")); }      // a coin plays its own sound
	if (Change != 0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Money %+d (%s): now %d"), Change, *Reason.ToString(), NewAmount);
	}
}

bool UDPEconomyGlue::Tick(float)
{
	UGameInstance* GI = GetGameInstance();
	UEcoWalletSubsystem* Wallet = GI ? GI->GetSubsystem<UEcoWalletSubsystem>() : nullptr;
	if (!Wallet)
	{
		return true;
	}
	// the HUD is made again after every level load: keep its readout right
	if (UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>())
	{
		Missions->SetHudMoney(Wallet->GetMoney(), 0, FText::GetEmpty());
	}
	// small one-time payouts for optional things that set a story flag
	if (const UDPProgressSubsystem* Progress = GI->GetSubsystem<UDPProgressSubsystem>())
	{
		for (int32 i = 1; i <= 5; ++i)
		{
			const FName Flag(*FString::Printf(TEXT("M10_Snare%d"), i));
			if (Progress->HasStoryFlag(Flag))
			{
				Wallet->CollectPickup(FName(*FString::Printf(TEXT("Bonus_%s"), *Flag.ToString())), 10, NSLOCTEXT("DP", "MoneySnare", "Snare disarmed"));
			}
		}
	}
	return true;
}
