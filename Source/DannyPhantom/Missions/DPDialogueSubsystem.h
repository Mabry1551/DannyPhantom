#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DPDialogueSubsystem.generated.h"

class UDPDialogueWidget;
class UTexture2D;
class UAudioComponent;

USTRUCT(BlueprintType)
struct FDPDialogueLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FText Speaker;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FText Line;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<UTexture2D> Portrait = nullptr;

	/** Seconds on screen; 0 = based on line length. */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	float Duration = 0.f;

	/** Camera looks at the actor with this tag while the line plays (optional). */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FName CameraTag;

	/** The DT_Dialogue row this came from. A sound at /Game/Audio/Dialogue/Voice/<RowName> plays with the line. */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FName RowName;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDPOnDialogueFinished, FName, Scene);
DECLARE_MULTICAST_DELEGATE_OneParam(FDPOnDialogueFinishedNative, FName);

/**
 * Plays dialogue scenes from DT_Dialogue. A scene named "M1_Lockers" plays rows M1_Lockers_1, M1_Lockers_2, ...
 * (or _01, _02 ...); a scene can also be a single row name. Lines auto-advance; Interact skips ahead.
 */
UCLASS()
class DANNYPHANTOM_API UDPDialogueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Starts a scene. Returns false if no rows were found (nothing plays). Replaces any scene already playing. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Dialogue")
	bool PlayDialogue(FName Scene);

	/** Skips to the next line (or ends the scene). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Dialogue")
	void AdvanceLine();

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Dialogue")
	void StopDialogue();

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Dialogue")
	bool IsPlaying() const { return Lines.Num() > 0; }

	/** The rows a scene would play, in order. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Dialogue")
	static TArray<FDPDialogueLine> LoadScene(FName Scene);

	UPROPERTY(BlueprintAssignable, Category = "Danny Phantom|Dialogue")
	FDPOnDialogueFinished OnDialogueFinished;

	FDPOnDialogueFinishedNative OnDialogueFinishedNative;

private:
	void ShowLine(int32 Index);
	void Finish();
	APlayerController* GetPlayer() const;

	UPROPERTY(Transient)
	TArray<FDPDialogueLine> Lines;

	UPROPERTY(Transient)
	TObjectPtr<UDPDialogueWidget> Widget;

	TWeakObjectPtr<AActor> OriginalViewTarget;
	int32 LineIndex = 0;
	FName CurrentScene;
	FTimerHandle LineTimer;

	/** Voice clip for the current line, if one exists. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;

	void StopVoice();
};
