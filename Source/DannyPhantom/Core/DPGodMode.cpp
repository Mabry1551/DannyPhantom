#include "Core/DPProgressSubsystem.h"
#include "Core/DPTypes.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

// DP.GodMode: every power (Overshadow too), every house door open, and every place named on the town map.
static FAutoConsoleCommandWithWorld GDPGodMode(TEXT("DP.GodMode"), TEXT("Unlocks every power including Overshadow, opens every house, and names every place on the town map (for testing)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(World);
		if (!Progress)
		{
			return;
		}
		for (int32 i = static_cast<int32>(EDPPower::GoingGhost); i <= static_cast<int32>(EDPPower::Overshadow); ++i)
		{
			Progress->UnlockPower(static_cast<EDPPower>(i));
		}
		Progress->SetStoryFlag(TEXT("HousesUnlocked"));
		Progress->SetStoryFlag(TEXT("MapAllPlaces"));
		Progress->SetStoryFlag(TEXT("TutorialOver"));
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			// his own Blueprint keeps these two itself; without the second he cannot go ghost (so no ghost powers and no defence wheel)
			for (const TCHAR* Flag : { TEXT("HasThermos"), TEXT("GhostPowersEngaged") })
			{
				if (const FBoolProperty* P = FindFProperty<FBoolProperty>(Pawn->GetClass(), Flag)) { P->SetPropertyValue_InContainer(Pawn, true); }
			}
		}
		UE_LOG(LogDannyPhantom, Log, TEXT("God Mode: every power, every house and every map place unlocked"));
	}));
