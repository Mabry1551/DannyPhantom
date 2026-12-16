#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DPMissionHudWidget.generated.h"

class UTextBlock;
class UBorder;
class UImage;
class UHorizontalBox;
class UTexture2D;
class UVerticalBox;

/**
 * Top-left mission title + objective, a centered interact prompt, and an objective marker that sits over
 * the current objective's target (or on the screen edge, pointing toward it). Built in code.
 */
UCLASS()
class DANNYPHANTOM_API UDPMissionHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetObjective(const FText& Title, const FText& Objective);
	void SetPrompt(const FText& Prompt);
	void SetSkipKey(const FText& KeyLabel);
	/** A game tip in a dark box at the top of the screen for a while. */
	void ShowTip(const FText& Tip, float Seconds);
	/** Cutscenes: hides the objective and marker, shows "Press E to skip". */
	void SetCutsceneMode(bool bOn);
	/** Full-screen notice (dark overlay, big title, one line). Empty title hides it. */
	void SetCaught(const FText& Title, const FText& Line);
	/** A big pulsing line near the top middle, with a smaller line under it. Empty text hides it. */
	void SetCallout(const FText& Big, const FText& Small, FLinearColor Colour);
	void ShowZoneBanner(const FText& Name, const FText& State, FLinearColor Colour);
	void ShowTimeCard(const FText& Line, float Seconds);
	/** A short line above the money for a few seconds, with an up or down arrow (how people's feelings about Phantom changed). */
	void SetReputationNote(const FText& Line, bool bUp);
	/** Boss bar at the very top middle: name, health 0..1, phase pips. An empty name hides it. */
	void SetBossBar(const FText& Name, float Fraction, int32 PipsLit, int32 PipsTotal);
	/** Ghost Sense: a mark on a ring round the screen centre. Strength 0 hides it. */
	void SetGhostSense(float AngleDegrees, float Strength);
	/** Money at the bottom right. Change (+ earned, - spent) makes it pop, count up or down and float a "+25" line. */
	void SetMoney(int32 Amount, int32 Change, const FText& Reason);
	/** Tracked meter at the top right, 0..1. Below zero hides it. */
	void SetTracked(float Fraction);

	/** A game tip is up and waiting for the player. */
	static bool IsTipUp();
	/** Called for every key before anything else sees it: while a tip is up, its confirm keys close it. True if the key was the tip's. */
	static bool HandleKeyWhileTipUp(const FKeyEvent& Event);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeDestruct() override;

	void OpenModalTip();
	void CloseModalTip();

private:
	static bool IsConfirmKey(const FKey& Key);
	static TWeakObjectPtr<UDPMissionHudWidget> TipOwner;
	void BuildTree();
	void UpdateMarker(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ObjectiveBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ObjectiveText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> MarkerBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DistanceText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkipText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TipBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TipText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> CalloutBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CalloutBig;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CalloutSmall;

	float CalloutAge = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> BossBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossName;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> BossBar;

	UPROPERTY(Transient)
	TObjectPtr<UImage> BossPip[4];

	UPROPERTY(Transient)
	TObjectPtr<UImage> SenseMark;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TrackedBox;

	UPROPERTY(Transient)
	TObjectPtr<UImage> SeenEye;

	float SeenAge = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> TrackedBar;

	float SenseStrength = 0.f;
	float SenseAge = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CaughtBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CaughtTitle;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CaughtLine;
	bool bPowerBesideBar = false;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> MoneyBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyFloat;
	int32 MoneyTarget = 0;
	float MoneyShown = 0.f;
	float MoneyPop = 0.f;
	float MoneyFloatAge = -1.f;
	bool bMoneyKnown = false;
	bool bMoneySeen = false;
	void KeepApart();

	/** Attack mode: the offensive and the defensive power in hand, beside the health bar. */
	void UpdatePowerIcons(float DeltaTime);
	void SetPowerSlot(int32 Index, const FString& PowerName);
	static FString TexturePathFor(const FString& PowerName, bool& bDefensive);

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> PowerBox;

	UPROPERTY(Transient)
	TObjectPtr<UImage> PowerImage[2];

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PowerLabel[2];

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> PowerTextures;

	FString PowerShown[2];
	FString LastOffensive;
	FString LastDefensive = TEXT("Shield");
	float PowerTimer = 0.f;

	float TipTime = 0.f;
	bool bTipModal = false;
	bool bTipPending = false;
	bool bTipPausedGame = false;
	double TipOpenedAt = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TipContinue;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ZoneBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ZoneName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ZoneState;

	UPROPERTY(Transient)
	TObjectPtr<class UBorder> CardBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardText;

	float ZoneTime = 0.f;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RepNote;
	float RepNoteTime = 0.f;
	float CardAge = -1.f;
	float CardHold = 3.f;
	TWeakObjectPtr<AActor> MarkerTarget;
	float ResolveTimer = 0.f;
	bool bCutsceneMode = false;
};
