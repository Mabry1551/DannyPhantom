#include "Core/DPGameFlowLibrary.h"

#include "Combat/DPPlayerGuardSubsystem.h"

#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/UnrealType.h"
#include "Components/Widget.h"
#include "GameFramework/PlayerController.h"
#include "GameMapsSettings.h"

void UDPGameFlowLibrary::StartGameFromMainMenu(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI)
	{
		return;
	}
	bool bLoad = false;
	if (const FBoolProperty* Prop = FindFProperty<FBoolProperty>(GI->GetClass(), TEXT("ShouldLoad")))
	{
		bLoad = Prop->GetPropertyValue_InContainer(GI);
	}
	if (bLoad)
	{
		LoadSavedGame(WorldContextObject);
		return;
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Main menu: new game (Casper High)"));
	if (UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>())
	{
		Missions->AbandonMission();
	}
	if (UDPProgressSubsystem* Progress = GI->GetSubsystem<UDPProgressSubsystem>())
	{
		Progress->ResetProgress();
		Progress->SaveProgress();
	}
	UGameplayStatics::OpenLevel(World, TEXT("Casper_High"));
}

// Menus switch input to "menu only" with the mouse showing, and that outlives a map load. Hand it back to the game,
// now and again once the next map is up.
static void GiveInputBackToGame(UWorld* World)
{
	if (APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	if (UGameInstance* GI = World ? World->GetGameInstance() : nullptr)
	{
		if (UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>())
		{
			Missions->RequestGameInputAfterLoad();
		}
	}
}

bool UDPGameFlowLibrary::IsMainMenuMap(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return false;
	}
	const FString Menu = FSoftObjectPath(UGameMapsSettings::GetGameDefaultMap()).GetLongPackageName();
	return !Menu.IsEmpty() && UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()).Equals(Menu, ESearchCase::IgnoreCase);
}

void UDPGameFlowLibrary::ShowWidgetIfValid(UWidget* Widget)
{
	if (IsValid(Widget))
	{
		Widget->SetVisibility(ESlateVisibility::Visible);
	}
}

void UDPGameFlowLibrary::LoadSavedGame(const UObject* WorldContextObject)
{
	UDPPlayerGuardSubsystem::RestoreHealthAfterNextLoad();
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI)
	{
		return;
	}
	// which map was the save made in? (SaveGameREF.Player.MapSegment, written by Danny's Create Save Data)
	FString Map;
	const FObjectProperty* SaveProp = FindFProperty<FObjectProperty>(GI->GetClass(), TEXT("SaveGameREF"));
	UObject* Save = SaveProp ? SaveProp->GetObjectPropertyValue_InContainer(GI) : nullptr;
	if (Save)
	{
		if (const FStructProperty* PlayerProp = FindFProperty<FStructProperty>(Save->GetClass(), TEXT("Player")))
		{
			const void* PlayerData = PlayerProp->ContainerPtrToValuePtr<void>(Save);
			for (TFieldIterator<FProperty> It(PlayerProp->Struct); It; ++It)
			{
				if (It->GetName().StartsWith(TEXT("MapSegment")))
				{
					It->ExportTextItem_Direct(Map, It->ContainerPtrToValuePtr<void>(PlayerData), nullptr, nullptr, PPF_None);
					Map = Map.TrimQuotes();
					break;
				}
			}
		}
	}
	if (Map.IsEmpty() || Map == TEXT("None"))
	{
		Map = UGameplayStatics::GetCurrentLevelName(World, true);
	}
	FString Slot;
	if (const FStrProperty* SlotProp = FindFProperty<FStrProperty>(GI->GetClass(), TEXT("GameSlotName")))
	{
		Slot = SlotProp->GetPropertyValue_InContainer(GI);
	}
	if (UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>())
	{
		Missions->AbandonMission();
	}
	if (UDPProgressSubsystem* Progress = GI->GetSubsystem<UDPProgressSubsystem>())
	{
		const FString Side = UDPProgressSubsystem::StorySlotFor(Slot);
		if (!Slot.IsEmpty() && UGameplayStatics::DoesSaveGameExist(Side, 0))
		{
			Progress->LoadProgress(Side);
		}
		if (UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>())
		{
			Missions->SetPendingResume(Progress->GetCheckpointMission(), Progress->GetCheckpointMission().IsValid() ? Progress->GetCheckpointObjective() : -1);
		}
	}
	// Danny's Blueprint finishes the job in the new map: Check Pending Load -> Load Save Data
	if (const FBoolProperty* Pending = FindFProperty<FBoolProperty>(GI->GetClass(), TEXT("PendingLoad")))
	{
		Pending->SetPropertyValue_InContainer(GI, true);
	}
	UGameplayStatics::SetGamePaused(World, false);
	GiveInputBackToGame(World);
	UE_LOG(LogDannyPhantom, Log, TEXT("Loading save '%s': opening %s"), *Slot, *Map);
	UGameplayStatics::OpenLevel(World, FName(*Map));
}

void UDPGameFlowLibrary::LoadQuickSave(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI)
	{
		return;
	}
	static const FString QuickSlot(TEXT("AutoSave"));
	UDPPlayerGuardSubsystem::RestoreHealthAfterNextLoad();       // he comes back with full health, not the sliver the save had
	if (UGameplayStatics::DoesSaveGameExist(QuickSlot, 0))
	{
		if (const FStrProperty* SlotProp = FindFProperty<FStrProperty>(GI->GetClass(), TEXT("GameSlotName")))
		{
			SlotProp->SetPropertyValue_InContainer(GI, QuickSlot);
		}
		if (UFunction* Load = GI->FindFunction(TEXT("LoadGameData")))
		{
			if (Load->NumParms == 0)
			{
				GI->ProcessEvent(Load, nullptr);          // reads the slot into SaveGameREF
			}
		}
		LoadSavedGame(WorldContextObject);
		return;
	}
	// nothing saved yet: start this map again, at the mission step he was on
	UDPMissionSubsystem* Missions = GI->GetSubsystem<UDPMissionSubsystem>();
	const UDPProgressSubsystem* Progress = GI->GetSubsystem<UDPProgressSubsystem>();
	if (Missions && Progress)
	{
		Missions->AbandonMission();
		Missions->SetPendingResume(Progress->GetCheckpointMission(), Progress->GetCheckpointMission().IsValid() ? Progress->GetCheckpointObjective() : -1);
	}
	UGameplayStatics::SetGamePaused(World, false);
	GiveInputBackToGame(World);
	UE_LOG(LogDannyPhantom, Log, TEXT("No quicksave yet: restarting the map"));
	UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, true)));
}
