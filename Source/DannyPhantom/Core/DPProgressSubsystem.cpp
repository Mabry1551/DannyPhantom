#include "Core/DPProgressSubsystem.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "InputAction.h"

#include "Economy/EcoWalletSubsystem.h"
#include "Outfits/FitOutfitSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "Reputation/RepSubsystem.h"

#include "Core/DPProgressSaveGame.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "Engine/GameInstance.h"

void UDPProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UFitOutfitSubsystem>();
	Collection.InitializeDependency<UEcoWalletSubsystem>();      // the wallet must exist before progress is loaded into it
	Collection.InitializeDependency<URepSubsystem>();
	ResetProgress();
	// In the real game, pick up where the player left off. Play-in-editor always starts fresh for testing.
	const FWorldContext* Context = GetGameInstance() ? GetGameInstance()->GetWorldContext() : nullptr;
	const bool bPlayInEditor = Context && Context->WorldType == EWorldType::PIE;
	if (!bPlayInEditor)
	{
		LoadProgress();
	}
	GetGameInstance()->GetTimerManager().SetTimer(SaveWatchTimer, FTimerDelegate::CreateUObject(this, &UDPProgressSubsystem::WatchSaveSlots), 1.0f, true);
}

void UDPProgressSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(SaveWatchTimer);
	}
	Super::Deinitialize();
}

void UDPProgressSubsystem::WatchSaveSlots()
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.sav")), true, false);
	for (const FString& File : Files)
	{
		const FString Slot = FPaths::GetBaseFilename(File);
		if (Slot.StartsWith(TEXT("DP_")))
		{
			continue;          // our own files
		}
		const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*(Dir / File));
		const FDateTime* Known = SlotTimes.Find(Slot);
		if (bSlotTimesKnown && (!Known || *Known != Stamp))
		{
			SaveProgress(StorySlotFor(Slot));
			UE_LOG(LogDannyPhantom, Log, TEXT("Save slot %s was written; story progress saved beside it"), *Slot);
		}
		SlotTimes.Add(Slot, Stamp);
	}
	bSlotTimesKnown = true;
}

UDPProgressSubsystem* UDPProgressSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UDPProgressSubsystem>() : nullptr;
}

// ---- Powers -----------------------------------------------------------------

bool UDPProgressSubsystem::IsPowerUnlocked(EDPPower Power) const
{
	return Power != EDPPower::None && Progress.UnlockedPowers.Contains(Power);
}

bool UDPProgressSubsystem::CanUsePower(EDPPower Power) const
{
	const bool bHeld = bOvershadowHold && Power != EDPPower::GoingGhost && Power != EDPPower::Flight;
	return bScriptedOverride || (!bPowersSuppressed && !bHeld && IsPowerUnlocked(Power) && !IsPowerCoolingDown(Power));
}

void UDPProgressSubsystem::UnlockPower(EDPPower Power)
{
	if (Power == EDPPower::None || IsPowerUnlocked(Power))
	{
		return;
	}
	Progress.UnlockedPowers.Add(Power);
	Progress.PowerLevels.FindOrAdd(Power) = 1;
	UE_LOG(LogDannyPhantom, Log, TEXT("Power unlocked: %s"), *UEnum::GetValueAsString(Power));
	OnPowerUnlocked.Broadcast(Power);
	OnPowerLevelChanged.Broadcast(Power);
	UGameInstance* GI = GetGameInstance();
	if (Power == EDPPower::IceSpikes && GI)
	{
		// Overshadow comes right after Ice Spikes
		FTimerHandle Next;
		GI->GetTimerManager().SetTimer(Next, FTimerDelegate::CreateWeakLambda(this, [this]() { UnlockPower(EDPPower::Overshadow); }), 3.f, false);
	}
	else if (Power == EDPPower::Overshadow && GI)
	{
		if (UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>())
		{
			const FText Key = UDPInputDeviceSubsystem::GetKeyLabelForAction(GI, LoadObject<UInputAction>(nullptr, TEXT("/Game/ThirdPerson/Input/Actions/IA_Overshadow.IA_Overshadow")));
			Missions->ShowCallout(NSLOCTEXT("DP", "NewPowerOvershadow", "NEW POWER: OVERSHADOW"), FText::Format(NSLOCTEXT("DP", "NewPowerOvershadowHow", "As Phantom, walk up to someone and press {0}"), Key), FLinearColor(0.3f, 1.f, 0.4f));
			Missions->ShowTip(FText::Format(NSLOCTEXT("DP", "OvershadowTip", "Overshadow: as Phantom, stand next to a person and press {0} to slip inside them and walk around as them. Nobody panics at an ordinary person. It drains your ghost power, and you are thrown out when it runs low. Press {0} again to leave."), Key), 14.f);
			FTimerHandle Clear;
			GI->GetTimerManager().SetTimer(Clear, FTimerDelegate::CreateWeakLambda(Missions, [Missions]() { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }), 5.f, false);
		}
	}
}

int32 UDPProgressSubsystem::GetPowerLevel(EDPPower Power) const
{
	if (!IsPowerUnlocked(Power))
	{
		return 0;
	}
	const int32* Level = Progress.PowerLevels.Find(Power);
	return Level ? FMath::Clamp(*Level, 1, MaxPowerLevel) : 1;
}

int32 UDPProgressSubsystem::GetUpgradeCost(EDPPower Power) const
{
	return FMath::Max(1, GetPowerLevel(Power));
}

bool UDPProgressSubsystem::CanUpgradePower(EDPPower Power) const
{
	return Power != EDPPower::GhostlyWail && IsPowerUnlocked(Power) && GetPowerLevel(Power) < MaxPowerLevel
		&& Progress.UpgradePoints >= GetUpgradeCost(Power);
}

bool UDPProgressSubsystem::UpgradePower(EDPPower Power)
{
	if (!CanUpgradePower(Power))
	{
		return false;
	}
	Progress.UpgradePoints -= GetUpgradeCost(Power);
	Progress.PowerLevels.FindOrAdd(Power) = GetPowerLevel(Power) + 1;
	OnUpgradePointsChanged.Broadcast(Progress.UpgradePoints);
	OnPowerLevelChanged.Broadcast(Power);
	return true;
}

void UDPProgressSubsystem::SetPowersSuppressed(bool bSuppressed)
{
	bPowersSuppressed = bSuppressed;
}

TArray<EDPPower> UDPProgressSubsystem::GetBasePowers()
{
	return { EDPPower::GoingGhost, EDPPower::Flight, EDPPower::FingerZap, EDPPower::Intangibility, EDPPower::Invisibility, EDPPower::Thermos };
}

// ---- Companions ---------------------------------------------------------------

bool UDPProgressSubsystem::IsCompanionUnlocked(EDPCompanion Companion) const
{
	return Companion != EDPCompanion::None && Progress.UnlockedCompanions.Contains(Companion);
}

void UDPProgressSubsystem::UnlockCompanion(EDPCompanion Companion)
{
	if (Companion == EDPCompanion::None || IsCompanionUnlocked(Companion))
	{
		return;
	}
	Progress.UnlockedCompanions.Add(Companion);
	if (Progress.ActiveCompanion == EDPCompanion::None)
	{
		Progress.ActiveCompanion = Companion;
	}
	OnCompanionsChanged.Broadcast();
}

bool UDPProgressSubsystem::SetActiveCompanion(EDPCompanion Companion)
{
	if (Companion != EDPCompanion::None && !IsCompanionUnlocked(Companion))
	{
		return false;
	}
	if (Progress.ActiveCompanion != Companion)
	{
		Progress.ActiveCompanion = Companion;
		OnCompanionsChanged.Broadcast();
	}
	return true;
}

// ---- Zones --------------------------------------------------------------------

EDPZoneState UDPProgressSubsystem::GetZoneState(EDPZone Zone) const
{
	const EDPZoneState* State = Progress.ZoneStates.Find(Zone);
	return State ? *State : EDPZoneState::Locked;
}

void UDPProgressSubsystem::SetZoneState(EDPZone Zone, EDPZoneState NewState)
{
	if (GetZoneState(Zone) == NewState)
	{
		return;
	}
	Progress.ZoneStates.Add(Zone, NewState);
	UE_LOG(LogDannyPhantom, Log, TEXT("Zone %s -> %s"), *UEnum::GetValueAsString(Zone), *UEnum::GetValueAsString(NewState));
	OnZoneStateChanged.Broadcast(Zone, NewState);
}

bool UDPProgressSubsystem::IsZoneHaunted(EDPZone Zone) const
{
	const EDPZoneState State = GetZoneState(Zone);
	return State == EDPZoneState::Infested || State == EDPZoneState::LiberationAvailable;
}

EDPPower UDPProgressSubsystem::GetZoneRewardPower(EDPZone Zone)
{
	switch (Zone)
	{
	case EDPZone::SchoolArea:      return EDPPower::EctoBall;
	case EDPZone::NastyBurgerArea: return EDPPower::EctoShield;
	case EDPZone::Subdivision:     return EDPPower::None;          // the Ecto Beam now comes from the rift (M10b); old saves keep it
	case EDPZone::SamsHouseArea:   return EDPPower::EctoTeleport;
	case EDPZone::Beach:           return EDPPower::IceBeam;
	default:                       return EDPPower::None;
	}
}

void UDPProgressSubsystem::LiberateZone(EDPZone Zone)
{
	SetZoneState(Zone, EDPZoneState::Peaceful);
	UnlockPower(GetZoneRewardPower(Zone));
	if (Zone == EDPZone::Beach)
	{
		UnlockPower(EDPPower::IceSpikes);
	}
}

// ---- Missions and story -------------------------------------------------------

void UDPProgressSubsystem::CompleteMission(FName MissionId)
{
	if (!MissionId.IsNone())
	{
		Progress.CompletedMissions.Add(MissionId);
	}
}

bool UDPProgressSubsystem::IsMissionComplete(FName MissionId) const
{
	return Progress.CompletedMissions.Contains(MissionId);
}

void UDPProgressSubsystem::SetStoryFlag(FName Flag, bool bValue)
{
	if (Flag.IsNone())
	{
		return;
	}
	if (bValue)
	{
		Progress.StoryFlags.Add(Flag);
	}
	else
	{
		Progress.StoryFlags.Remove(Flag);
	}
}

bool UDPProgressSubsystem::HasStoryFlag(FName Flag) const
{
	return Progress.StoryFlags.Contains(Flag);
}

// ---- Upgrade points -------------------------------------------------------------

bool UDPProgressSubsystem::CollectUpgradePoint(FName PointId, int32 Amount)
{
	if (PointId.IsNone() || Progress.CollectedUpgradePoints.Contains(PointId))
	{
		return false;
	}
	Progress.CollectedUpgradePoints.Add(PointId);
	AddUpgradePoints(Amount);
	return true;
}

bool UDPProgressSubsystem::IsUpgradePointCollected(FName PointId) const
{
	return Progress.CollectedUpgradePoints.Contains(PointId);
}

void UDPProgressSubsystem::AddUpgradePoints(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	Progress.UpgradePoints += Amount;
	OnUpgradePointsChanged.Broadcast(Progress.UpgradePoints);
}

void UDPProgressSubsystem::AddHomeworkForTesting(int32 Amount)
{
	Progress.HomeworkBalance += FMath::Max(0, Amount);
	OnHomeworkChanged.Broadcast(Progress.HomeworkBalance);
}

// ---- Homework and modifiers ---------------------------------------------------

bool UDPProgressSubsystem::CollectHomework(FName HomeworkId)
{
	if (HomeworkId.IsNone() || Progress.CollectedHomework.Contains(HomeworkId))
	{
		return false;
	}
	Progress.CollectedHomework.Add(HomeworkId);
	++Progress.HomeworkBalance;
	OnHomeworkChanged.Broadcast(Progress.HomeworkBalance);
	return true;
}

bool UDPProgressSubsystem::IsHomeworkCollected(FName HomeworkId) const
{
	return Progress.CollectedHomework.Contains(HomeworkId);
}

int32 UDPProgressSubsystem::GetModifierPrice(EDPModifier Modifier)
{
	// Placeholder prices until the homework count is decided.
	switch (Modifier)
	{
	case EDPModifier::BigHeads:        return 5;
	case EDPModifier::TinyDanny:       return 5;
	case EDPModifier::DiscoGhosts:     return 5;
	case EDPModifier::FentonToast:     return 8;
	case EDPModifier::EmberRadio:      return 8;
	case EDPModifier::LowGravity:      return 10;
	case EDPModifier::PlayAsEvilDanny: return 15;
	case EDPModifier::PlayAsPlasmius:  return 15;
	case EDPModifier::InfinitePower:   return 25;
	default:                           return 10;
	}
}

bool UDPProgressSubsystem::IsModifierForSale(EDPModifier Modifier) const
{
	const bool bSpoiler = Modifier == EDPModifier::PlayAsEvilDanny || Modifier == EDPModifier::PlayAsPlasmius;
	return !bSpoiler || HasStoryFlag(TEXT("GameComplete"));
}

bool UDPProgressSubsystem::OwnsModifier(EDPModifier Modifier) const
{
	return Progress.OwnedModifiers.Contains(Modifier);
}

bool UDPProgressSubsystem::BuyModifier(EDPModifier Modifier)
{
	const int32 Price = GetModifierPrice(Modifier);
	if (OwnsModifier(Modifier) || !IsModifierForSale(Modifier) || Progress.HomeworkBalance < Price)
	{
		return false;
	}
	Progress.HomeworkBalance -= Price;
	Progress.OwnedModifiers.Add(Modifier);
	OnHomeworkChanged.Broadcast(Progress.HomeworkBalance);
	OnModifiersChanged.Broadcast();
	return true;
}

void UDPProgressSubsystem::SetModifierEnabled(EDPModifier Modifier, bool bEnabled)
{
	if (!OwnsModifier(Modifier) || IsModifierEnabled(Modifier) == bEnabled)
	{
		return;
	}
	if (bEnabled)
	{
		Progress.EnabledModifiers.Add(Modifier);
	}
	else
	{
		Progress.EnabledModifiers.Remove(Modifier);
	}
	OnModifiersChanged.Broadcast();
}

bool UDPProgressSubsystem::IsModifierEnabled(EDPModifier Modifier) const
{
	return Progress.EnabledModifiers.Contains(Modifier);
}

// ---- Save / load ----------------------------------------------------------------

bool UDPProgressSubsystem::SaveProgress(const FString& SlotName)
{
	if (bSavingOff)
	{
		return false;          // the test map was opened in this run: its unlock-everything state must not reach a save
	}
	UDPProgressSaveGame* Save = Cast<UDPProgressSaveGame>(UGameplayStatics::CreateSaveGameObject(UDPProgressSaveGame::StaticClass()));
	if (!Save)
	{
		return false;
	}
	if (const UEcoWalletSubsystem* Wallet = GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>())
	{
		Progress.Wallet = Wallet->GetData();      // the wallet owns the money while the game runs
	}
	if (const UFitOutfitSubsystem* Fit = GetGameInstance()->GetSubsystem<UFitOutfitSubsystem>())
	{
		Progress.Outfits = Fit->GetData();
	}
	if (const URepSubsystem* Rep = GetGameInstance()->GetSubsystem<URepSubsystem>())
	{
		Progress.Reputation = Rep->GetData();
	}
	Save->Progress = Progress;
	return UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
}

bool UDPProgressSubsystem::LoadProgress(const FString& SlotName)
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return false;
	}
	UDPProgressSaveGame* Save = Cast<UDPProgressSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save)
	{
		return false;
	}
	Progress = Save->Progress;
	if (UEcoWalletSubsystem* Wallet = GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>())
	{
		Wallet->SetData(Progress.Wallet);
	}
	if (UFitOutfitSubsystem* Fit = GetGameInstance()->GetSubsystem<UFitOutfitSubsystem>())
	{
		Fit->SetData(Progress.Outfits);
	}
	if (URepSubsystem* Rep = GetGameInstance()->GetSubsystem<URepSubsystem>())
	{
		Rep->SetData(Progress.Reputation);
		if (Progress.Reputation.Version == 0)
		{
			UDPReputationGlue::SeedFromStory(GetGameInstance());       // a save from before reputation: start from the story so far
		}
	}
	OnProgressLoaded.Broadcast();
	return true;
}

void UDPProgressSubsystem::ResetProgress()
{
	Progress = FDPProgressData();
	for (EDPZone Zone : { EDPZone::SchoolArea, EDPZone::NastyBurgerArea, EDPZone::Subdivision, EDPZone::SamsHouseArea, EDPZone::Beach, EDPZone::Park, EDPZone::FentonWorksArea, EDPZone::EastSide })
	{
		Progress.ZoneStates.Add(Zone, EDPZoneState::Locked);
	}
	bPowersSuppressed = false;
	bOvershadowHold = false;
	if (UEcoWalletSubsystem* Wallet = GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>())
	{
		Wallet->SetData(Progress.Wallet);      // a new game starts with an empty wallet
	}
	if (UFitOutfitSubsystem* Fit = GetGameInstance()->GetSubsystem<UFitOutfitSubsystem>())
	{
		Fit->SetData(Progress.Outfits);       // and in the default clothes
	}
	if (URepSubsystem* Rep = GetGameInstance()->GetSubsystem<URepSubsystem>())
	{
		Rep->StartNew();                      // and with the town afraid of the ghost boy
	}
	OnProgressLoaded.Broadcast();
}

FString UDPProgressSubsystem::DescribeProgress() const
{
	FString Out;
	Out += TEXT("Powers:");
	for (EDPPower Power : Progress.UnlockedPowers)
	{
		Out += FString::Printf(TEXT(" %s(L%d)"), *UEnum::GetDisplayValueAsText(Power).ToString(), GetPowerLevel(Power));
	}
	Out += FString::Printf(TEXT("\nActive companion: %s  Unlocked:"), *UEnum::GetDisplayValueAsText(Progress.ActiveCompanion).ToString());
	for (EDPCompanion Companion : Progress.UnlockedCompanions)
	{
		Out += TEXT(" ") + UEnum::GetDisplayValueAsText(Companion).ToString();
	}
	Out += TEXT("\nZones:");
	for (const TPair<EDPZone, EDPZoneState>& Pair : Progress.ZoneStates)
	{
		Out += FString::Printf(TEXT(" %s=%s"), *UEnum::GetDisplayValueAsText(Pair.Key).ToString(), *UEnum::GetDisplayValueAsText(Pair.Value).ToString());
	}
	Out += FString::Printf(TEXT("\nUpgrade points: %d (%d spots found)  Homework: %d found, %d to spend  Modifiers owned: %d  Missions done: %d"),
		Progress.UpgradePoints, Progress.CollectedUpgradePoints.Num(), Progress.CollectedHomework.Num(), Progress.HomeworkBalance,
		Progress.OwnedModifiers.Num(), Progress.CompletedMissions.Num());
	return Out;
}

// ---- Test cheats (type in the console while playing) ------------------------------

namespace DPCheats
{
	static UDPProgressSubsystem* FromWorld(UWorld* World)
	{
		return (World && World->GetGameInstance()) ? World->GetGameInstance()->GetSubsystem<UDPProgressSubsystem>() : nullptr;
	}

	static FAutoConsoleCommandWithWorldAndArgs UnlockAllPowers(
		TEXT("DP.UnlockAllPowers"), TEXT("Unlock every power."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UDPProgressSubsystem* P = FromWorld(World))
			{
				for (int32 i = 1; i <= static_cast<int32>(EDPPower::GhostlyWail); ++i)
				{
					P->UnlockPower(static_cast<EDPPower>(i));
				}
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs SetZone(
		TEXT("DP.SetZone"), TEXT("DP.SetZone <zone 0-4> <state 0=Locked 1=Infested 2=LiberationAvailable 3=Peaceful>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDPProgressSubsystem* P = FromWorld(World);
			if (P && Args.Num() >= 2)
			{
				P->SetZoneState(static_cast<EDPZone>(FMath::Clamp(FCString::Atoi(*Args[0]), 0, 7)),
					static_cast<EDPZoneState>(FMath::Clamp(FCString::Atoi(*Args[1]), 0, 3)));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs Companions(
		TEXT("DP.UnlockCompanions"), TEXT("Unlock Sam, Tucker and Jazz."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UDPProgressSubsystem* P = FromWorld(World))
			{
				P->UnlockCompanion(EDPCompanion::Sam);
				P->UnlockCompanion(EDPCompanion::Tucker);
				P->UnlockCompanion(EDPCompanion::Jazz);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs GivePoints(
		TEXT("DP.GivePoints"), TEXT("DP.GivePoints <n>: add upgrade points."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UDPProgressSubsystem* P = FromWorld(World))
			{
				P->AddUpgradePoints(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 5);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs GiveHomework(
		TEXT("DP.GiveHomework"), TEXT("DP.GiveHomework <n>: add homework pages to spend."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UDPProgressSubsystem* P = FromWorld(World))
			{
				P->AddHomeworkForTesting(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 10);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs StoryFlag(
		TEXT("DP.StoryFlag"), TEXT("DP.StoryFlag <Name> [0|1]: set (1, the default) or clear (0) a story flag, e.g. DP.StoryFlag AssaultVehicleUnlocked 1."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDPProgressSubsystem* P = FromWorld(World);
			if (P && Args.Num() > 0)
			{
				const bool bOn = Args.Num() < 2 || FCString::Atoi(*Args[1]) != 0;
				P->SetStoryFlag(FName(*Args[0]), bOn);
				UE_LOG(LogDannyPhantom, Display, TEXT("Story flag %s is now %s"), *Args[0], bOn ? TEXT("set") : TEXT("clear"));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs Print(
		TEXT("DP.Progress"), TEXT("Print the current progress to the log and the screen."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UDPProgressSubsystem* P = FromWorld(World))
			{
				const FString Text = P->DescribeProgress();
				UE_LOG(LogDannyPhantom, Display, TEXT("%s"), *Text);
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Green, Text);
				}
			}
		}));
}

void UDPProgressSubsystem::StartPowerCooldown(EDPPower Power, float Seconds)
{
	CooldownUntil.Add(Power, FPlatformTime::Seconds() + Seconds);
}

bool UDPProgressSubsystem::IsPowerCoolingDown(EDPPower Power) const
{
	const double* Until = CooldownUntil.Find(Power);
	return Until && FPlatformTime::Seconds() < *Until;
}

bool UDPProgressSubsystem::IsTutorialOver(const UObject* WorldContextObject)
{
	const UDPProgressSubsystem* Progress = Get(WorldContextObject);
	return !Progress || Progress->HasStoryFlag(TEXT("TutorialOver")) || Progress->HasCompletedMission(TEXT("M2"));
}

bool UDPProgressSubsystem::TutorialAllowsMap(const UObject* WorldContextObject, FName Map)
{
	// home, and the town on the way there (the school bus drops Danny in town and he walks home), are always open
	if (Map.IsNone() || Map == TEXT("FentonWorks") || Map == TEXT("OpenWorldMap") || IsTutorialOver(WorldContextObject))
	{
		return true;
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(WorldContextObject);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (Active)
	{
		for (const FDPObjective& O : Active->Objectives)
		{
			if ((O.Type == EDPObjectiveType::ReachMap && O.TargetTag == Map) || O.OpenMapOnComplete == Map)
			{
				return true;
			}
		}
	}
	return false;
}
