#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DPInputDeviceSubsystem.generated.h"

class UInputAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnInputDeviceChanged, bool, bUsingGamepad);

/**
 * Knows whether the player is on keyboard and mouse or on a controller (whichever they touched last), and gives
 * the right button name for an action so prompts can say "E" or "X".
 */
UCLASS()
class DANNYPHANTOM_API UDPInputDeviceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Input", meta = (WorldContext = "WorldContextObject"))
	static bool IsUsingGamepad(const UObject* WorldContextObject);

	/** Short name of the key or button for an action on the device in use, e.g. "E" or "X". Empty if nothing is mapped. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Input", meta = (WorldContext = "WorldContextObject"))
	static FText GetKeyLabelForAction(const UObject* WorldContextObject, const UInputAction* Action);

	/** The label for the Interact action ("E" or "X"). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Input", meta = (WorldContext = "WorldContextObject"))
	static FText GetInteractLabel(const UObject* WorldContextObject);

	/** Fires when the player switches between keyboard/mouse and controller. */
	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Input")
	FDPOnInputDeviceChanged OnInputDeviceChanged;

	void Note(bool bGamepad);

	/**
	 * Rewrites the key hints on widgets that are on screen. Which text blocks, and what they should say, comes from
	 * [DannyPhantom.KeyHints] in Config/DefaultGame.ini: WidgetName.TextBlockName=Hold {IA_Interact} to activate
	 */
	void RefreshKeyHints();

private:
	bool bUsingGamepad = false;
	TSharedPtr<class FDPInputWatcher> Watcher;
	FTimerHandle HintTimer;
	TArray<TPair<FString, FString>> Hints;
};
