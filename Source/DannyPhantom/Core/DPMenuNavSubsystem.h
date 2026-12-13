#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "DPMenuNavSubsystem.generated.h"

class UUserWidget;
class UButton;

/**
 * Makes the game's own menus (main menu, pause, saves, settings, game over) usable with a controller without
 * changing them: when one is on screen and a controller is in use it puts the focus on the top button, so the
 * stick and d-pad move between buttons and A presses; B presses the menu's Back / Resume / Close button if it has one.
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

private:
	UUserWidget* FindMenu() const;
	static bool IsMenuClass(const FString& ClassName);
	static void GatherButtons(UUserWidget* Menu, TArray<UButton*>& Out);

	TWeakObjectPtr<UUserWidget> Active;
	float Timer = 0.f;
	static TWeakObjectPtr<UDPMenuNavSubsystem> Instance;
};
