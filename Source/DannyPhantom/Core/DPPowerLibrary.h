#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/DPTypes.h"
#include "DPPowerLibrary.generated.h"

/** One-node power checks for Blueprints (no need to fetch the subsystem first). */
UCLASS()
class DANNYPHANTOM_API UDPPowerLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Maps a name from the existing PowerList enum (EctoBall, EctoBeam, IceBeam, IceSpikes, GhostlyWhale,
	 * FingerGun, Thermos, Default, Invis, Intangibility, Shield) to EDPPower. Default -> None.
	 */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers")
	static EDPPower PowerFromPowerListName(const FString& PowerListName);

	/** True if the power is unlocked and not suppressed. "Default" (no power) is always allowed. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers", meta = (WorldContext = "WorldContextObject"))
	static bool CanUsePowerByName(const UObject* WorldContextObject, const FString& PowerListName);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers", meta = (WorldContext = "WorldContextObject"))
	static bool CanUseDPPower(const UObject* WorldContextObject, EDPPower Power);

	/** Upgrade level 0-3 of a PowerList power (0 when locked). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers", meta = (WorldContext = "WorldContextObject"))
	static int32 GetPowerLevelByName(const UObject* WorldContextObject, const FString& PowerListName);
};
