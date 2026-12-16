#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DPGameFlowLibrary.generated.h"

/** Starting and continuing the game from the menus. */
UCLASS()
class DANNYPHANTOM_API UDPGameFlowLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Called by the main menu when its start animation is done.
	 * New Game (the game instance's ShouldLoad is false): clears mission progress and opens Casper High, where M1 starts.
	 * Load Game (ShouldLoad is true): opens Fenton Works, where the save is restored, as before.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Game", meta = (WorldContext = "WorldContextObject"))
	static void StartGameFromMainMenu(const UObject* WorldContextObject);

	/**
	 * Loads the save the game instance is holding (the slot picked in the saves menu): reopens the map it was made in,
	 * where Danny's Blueprint restores him, and puts the story progress back to what it was at that save.
	 * Works the same from the pause menu, the game over screen and the main menu.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Game", meta = (WorldContext = "WorldContextObject"))
	static void LoadSavedGame(const UObject* WorldContextObject);

	/** Loads the last quicksave (the AutoSave slot). With no quicksave yet, restarts the current map. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Game", meta = (WorldContext = "WorldContextObject"))
	static void LoadQuickSave(const UObject* WorldContextObject);

	/** True on the main menu map (the game's start-up map in Project Settings > Maps & Modes). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Game", meta = (WorldContext = "WorldContextObject"))
	static bool IsMainMenuMap(const UObject* WorldContextObject);

	/** Shows a widget if there is one (does nothing for an empty reference). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Game")
	static void ShowWidgetIfValid(class UWidget* Widget);
};
