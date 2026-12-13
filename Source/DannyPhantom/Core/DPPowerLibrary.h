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

	/**
	 * Hides the parts of a power wheel whose power is still locked. Which widget belongs to which power is listed in
	 * DefaultGame.ini under [DannyPhantom.WheelLocks] as <widget name>=<power name>. Call from the wheel's Construct.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Powers")
	static void ApplyPowerLocksToWidget(class UUserWidget* Widget);

	/**
	 * Direction from the player's hand to the spot in the middle of the screen (what the camera is looking at).
	 * Use it instead of Get Actor Forward Vector for anything that should go where the player looks.
	 */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers", meta = (WorldContext = "WorldContextObject"))
	static FVector GetAimDirection(const UObject* WorldContextObject);

	/** The line of sight through the crosshair: through the attack-mode crosshair picture where it really is on screen, otherwise the screen centre. */
	static bool GetReticleRay(const APawn* Pawn, FVector& Origin, FVector& Direction);

	/** The middle of an actor's body (not its feet or pivot): what a locked-on shot should hit. */
	static FVector GetAimPointOn(const AActor* Target);

	/** The same aim as Get Aim Direction, as a rotation (for spawning shots). While locked on, both point at the locked target. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers", meta = (WorldContext = "WorldContextObject"))
	static FRotator GetAimRotation(const UObject* WorldContextObject);

	/**
	 * Calls a function on an actor's AC_StatSystem Blueprint component ("Stat Check", "Set Stat Value", "Subtract Value").
	 * Stat is the enumerator name used in the Blueprints (NewEnumerator0 = health, NewEnumerator3 = power).
	 */
	static bool CallStat(const AActor* Owner, const TCHAR* Function, const TCHAR* Stat, double In, double& Out);

	/** Upgrade level 0-3 of a PowerList power (0 when locked). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Powers", meta = (WorldContext = "WorldContextObject"))
	static int32 GetPowerLevelByName(const UObject* WorldContextObject, const FString& PowerListName);
};
