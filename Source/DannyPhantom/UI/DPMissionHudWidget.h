#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DPMissionHudWidget.generated.h"

class UTextBlock;
class UBorder;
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

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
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

	float TipTime = 0.f;
	TWeakObjectPtr<AActor> MarkerTarget;
	float ResolveTimer = 0.f;
	bool bCutsceneMode = false;
};
