#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPPowerWheel.generated.h"

class UCanvasPanel;
class UImage;
class UTextBlock;
class UInputAction;

/** One power on a wheel. */
struct FDPWheelEntry
{
	int32 Number = -1;        // the power list's own numbering (0 = ecto orb, 8 = invisibility ...)
	FString PowerName;        // as the power list spells it, for the unlock check
	FText Label;
	bool bLocked = false;
};

/** The wheel picture: a ring of framed power pictures, the chosen one lit, its name in the middle. Built in code. */
UCLASS()
class DANNYPHANTOM_API UDPPowerWheelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowWheel(const FText& Title, FLinearColor Colour, const TArray<FDPWheelEntry>& Entries, int32 InSelected);
	void SetSelected(int32 Index);
	void HideWheel();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();

	static const int32 MaxSlots = 6;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Frames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Icons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Labels;

	TArray<FDPWheelEntry> Shown;
	FLinearColor Accent = FLinearColor::White;
	int32 Selected = -1;
};

/**
 * The two power wheels on the triggers: a quick pull uses the power, a held pull opens that side's wheel.
 *  - Right trigger / left mouse: attack slot and the ATTACK wheel. Left trigger / F: defence slot and the DEFENCE wheel.
 *  - A power that must itself be held (shield, ecto beam, ice beam) starts the instant the trigger is pulled; with one of those
 *    equipped the wheel opens by pulling the trigger and straight away flicking the right stick.
 *  - While a wheel is open time runs slow, the right stick (or the mouse) points at a power, and letting go equips it.
 * The triggers no longer drive the Blueprint's attack and shield inputs directly: this class decides, then feeds those inputs.
 * Console: DP.TriggerWheels 0 makes the triggers act instantly with no wheels, as before.
 */
UCLASS()
class DANNYPHANTOM_API UDPPowerWheelSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDPPowerWheelSubsystem* Get(const UObject* WorldContextObject);

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPPowerWheelSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** A trigger went down or came up. bAttack: the attack one (right trigger / left mouse); otherwise the defence one. */
	void TriggerPressed(bool bAttack);
	void TriggerReleased(bool bAttack);

	/** A key that only opens a wheel (keyboard) went down or came up. */
	void WheelKeyPressed(bool bAttack);
	void WheelKeyReleased(bool bAttack);

	/** True while a wheel is open or a trigger is being decided: other code should leave the right stick alone. */
	static bool IsBusy(const UObject* WorldContextObject);

	/** Puts an open wheel away without picking anything (e.g. the map is opening). */
	void CancelWheel() { CloseWheel(false); }

private:
	enum class EState : uint8 { Idle, Deciding, Using, Pulse };
	struct FSide
	{
		EState State = EState::Idle;
		double PressTime = 0.0;
		bool bFlickOpens = false;      // a hold power is in use and the stick was at rest when the trigger went down
		int32 PulseFrames = 0;
		bool bLatched = false;         // a held power (shield, beam) switched on by a tap and kept on until the next tap
		double LatchTime = 0.0;
		bool bSawActive = false;
	};

	void BuildEntries(int32 Side, class APawn* Player, TArray<FDPWheelEntry>& Out, int32& Current) const;
	bool IsHoldPower(int32 Side, const APawn* Player) const;
	bool WheelsAllowed() const;
	bool OpenWheel(int32 Side, bool bByKey);
	void CloseWheel(bool bEquip);
	void Feed(int32 Side);
	FVector2D ReadStick(class APlayerController* PC);

	FSide Sides[2];
	int32 OpenSide = -1;
	bool bOpenedByKey = false;
	TArray<FDPWheelEntry> Entries;
	int32 Selected = -1;
	FVector2D MouseStick = FVector2D::ZeroVector;
	float SavedDilation = 1.f;
	bool bLookIgnored = false;

	UPROPERTY(Transient)
	TObjectPtr<UDPPowerWheelWidget> Widget;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FeedAction[2];
};
