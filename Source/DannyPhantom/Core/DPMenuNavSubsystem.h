#pragma once

#include "CoreMinimal.h"
#include "Slate/WidgetTransform.h"
#include "Styling/SlateTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "DPMenuNavSubsystem.generated.h"

class UUserWidget;
class UButton;

/**
 * Makes the game's own menus (main menu, pause, saves, settings, game over) usable with a controller without
 * changing them: when one is on screen and a controller is in use it puts the focus on a button (the one used last
 * in that menu, else the top one), so the stick and d-pad move between buttons and A presses. The focused button
 * shows its hover look and runs its hover events, so it is clear which one is picked. B presses the menu's Back /
 * Resume / Close button if it has one, and Start does the same on the pause menu.
 * On the main menu, the game's HUD (health and power bars) stays hidden.
 * Console: DP.MenuNav 0/1.
 */
UCLASS()
class DANNYPHANTOM_API UDPMenuNavSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPMenuNavSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickable() const override { return !IsTemplate(); }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual bool IsTickableInEditor() const override { return false; }
	virtual UWorld* GetTickableGameObjectWorld() const override;

	/** B was pressed: if one of the game's menus is up and has a back button, press it. True if it did. */
	static bool TryBack();

	/** Start was pressed: on the pause menu it works like B (Resume). True if it did. */
	static bool TryStart();

private:
	UUserWidget* FindMenu() const;
	static bool IsMenuClass(const FString& ClassName);
	static void GatherButtons(UUserWidget* Menu, TArray<UButton*>& Out);
	static UButton* TopButton(const TArray<UButton*>& Buttons);
	static UButton* FirstButton(const TArray<UButton*>& Buttons);
	void UpdateFocusLook(bool bGamepad);
	void SetFocusLook(UButton* Button, bool bOn);
	void HideGameHudOnMainMenu();

	TWeakObjectPtr<UUserWidget> Active;
	TArray<TWeakObjectPtr<UButton>> ActiveButtons;
	/** The button wearing the focus look, and its own look to put back. */
	TWeakObjectPtr<UButton> Lit;
	FButtonStyle LitStyle;
	FWidgetTransform LitTransform;
	/** Per menu, the button the controller was on last (so coming back to a menu lands where you left it). */
	TMap<TWeakObjectPtr<UUserWidget>, TWeakObjectPtr<UButton>> LastFocus;
	float Timer = 0.f;
	static TWeakObjectPtr<UDPMenuNavSubsystem> Instance;
};
