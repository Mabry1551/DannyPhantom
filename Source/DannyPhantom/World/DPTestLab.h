#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPTestLab.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class UTextRenderComponent;
class UDPInteractableComponent;
class UAnimSequenceBase;

/**
 * The test map's own actor. While a map with this in it is open: every power is unlocked (the same as DP.GodMode),
 * and nothing is written to the save files for the rest of that run, so testing never touches a real save.
 *
 * Boss fights are started with the console command DP.TestFight <name> [step] (the buttons in the map run it):
 *   DP.TestFight LunchLady | Ember | Skulker | Technus | Plasmius | Ghosts      start that fight (step 0 = its first part)
 *   DP.TestFight Stop                                                             end the fight and go back to the middle
 * A fight uses the real mission's own steps (text, lines, counts), so a change to the mission shows up here too.
 * The player is put at the actor tagged TestLab_<name>. A second fight reloads the map first, so everything is fresh.
 */
UCLASS()
class DANNYPHANTOM_API ADPTestLab : public AActor
{
	GENERATED_BODY()

public:
	ADPTestLab();

	static void RunFight(UWorld* World, const FString& Name, int32 Step);

	/** DP.TestDamageRow: one of each ordinary enemy in a row at the point tagged TestLab_DamageRow, hits shown and logged. */
	static void DamageRow(UWorld* World, bool bClear);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Arrive();
	static void StartNow(UWorld* World, const FString& Name, int32 Step);

	FTimerHandle ArriveTimer;
	bool bArrived = false;
	static FString PendingFight;
	static int32 PendingStep;
	static bool bFightRun;
};

/** A button for the test map: using it runs its console commands, one after the other. */
UCLASS()
class DANNYPHANTOM_API ADPTestButton : public AActor
{
	GENERATED_BODY()

public:
	ADPTestButton();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Shown above the button and in the "Interact:" prompt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	FText ButtonName;

	/** Console commands to run when used, e.g. "DP.TestFight Ember" or "DP.Clock 21". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	TArray<FString> Commands;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);
};

/** One character on show: plays each of its animations in turn, with the character's and the animation's name above it. */
UCLASS()
class DANNYPHANTOM_API ADPAnimShowcase : public AActor
{
	GENERATED_BODY()

public:
	ADPAnimShowcase();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Showcase")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Showcase")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Showcase")
	FText CharacterName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Showcase")
	TArray<TObjectPtr<UAnimSequenceBase>> Animations;

	/** Each animation is shown for at least this long before the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Showcase", meta = (ClampMin = "1"))
	float MinSeconds = 5.f;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

private:
	void PlayNext();

	int32 Index = 0;
	FTimerHandle NextTimer;
};
