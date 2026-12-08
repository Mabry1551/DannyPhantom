#include "Core/DPPowerLibrary.h"

#include "Core/DPProgressSubsystem.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarDPPowerLocks(
	TEXT("DP.PowerLocks"), 0,
	TEXT("1 = powers must be unlocked through progress before they work. 0 (default during development) = every power works."),
	ECVF_Default);

EDPPower UDPPowerLibrary::PowerFromPowerListName(const FString& PowerListName)
{
	static const TMap<FString, EDPPower> Map = {
		{ TEXT("EctoBall"), EDPPower::EctoBall },
		{ TEXT("EctoBeam"), EDPPower::EctoBeam },
		{ TEXT("IceBeam"), EDPPower::IceBeam },
		{ TEXT("IceSpikes"), EDPPower::IceSpikes },
		{ TEXT("GhostlyWhale"), EDPPower::GhostlyWail },
		{ TEXT("GhostlyWail"), EDPPower::GhostlyWail },
		{ TEXT("FingerGun"), EDPPower::FingerZap },
		{ TEXT("FingerZap"), EDPPower::FingerZap },
		{ TEXT("Thermos"), EDPPower::Thermos },
		{ TEXT("Invis"), EDPPower::Invisibility },
		{ TEXT("Invisibility"), EDPPower::Invisibility },
		{ TEXT("Intangibility"), EDPPower::Intangibility },
		{ TEXT("Shield"), EDPPower::EctoShield },
		{ TEXT("GoingGhost"), EDPPower::GoingGhost },
		{ TEXT("Flight"), EDPPower::Flight },
		{ TEXT("EctoTeleport"), EDPPower::EctoTeleport },
	};
	const EDPPower* Found = Map.Find(PowerListName.TrimStartAndEnd());
	return Found ? *Found : EDPPower::None;
}

bool UDPPowerLibrary::CanUseDPPower(const UObject* WorldContextObject, EDPPower Power)
{
	if (Power == EDPPower::None || CVarDPPowerLocks.GetValueOnGameThread() == 0)
	{
		return true;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(WorldContextObject);
	return Progress && Progress->CanUsePower(Power);
}

bool UDPPowerLibrary::CanUsePowerByName(const UObject* WorldContextObject, const FString& PowerListName)
{
	return CanUseDPPower(WorldContextObject, PowerFromPowerListName(PowerListName));
}

int32 UDPPowerLibrary::GetPowerLevelByName(const UObject* WorldContextObject, const FString& PowerListName)
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(WorldContextObject);
	return Progress ? Progress->GetPowerLevel(PowerFromPowerListName(PowerListName)) : 0;
}
