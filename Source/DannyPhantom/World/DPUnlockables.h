#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPUnlockables.generated.h"

/**
 * Swaps what stands somewhere once a story flag is set: the actors in Shown While Locked are there until then, the
 * ones in Shown When Unlocked after (the unbuilt tracks and wheels on the lab's pad, then the finished assault
 * vehicle). Set the flag from a mission, or by hand with the console: DP.StoryFlag <name> 1.
 */
UCLASS()
class DANNYPHANTOM_API ADPUnlockSwap : public AActor
{
	GENERATED_BODY()

public:
	ADPUnlockSwap();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	FName UnlockFlag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	TArray<TObjectPtr<AActor>> ShownWhileLocked;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	TArray<TObjectPtr<AActor>> ShownWhenUnlocked;

protected:
	virtual void BeginPlay() override;

private:
	void Check();
	void Apply(bool bUnlocked);

	FTimerHandle Timer;
	int32 State = -1;
};

/**
 * A sealed pod that opens once a story flag is set. The Blueprint made from this gives its parts tags:
 *   PodCanopy    slides by Canopy Open Offset as the pod opens
 *   PodLocked    seen only while sealed (the red lock lights and text)
 *   PodUnlocked  seen only once open
 *   PodSuit      what is kept inside: floats gently up and down
 *   PodPulse     lights that breathe
 * Console: DP.StoryFlag <Unlock Flag> 1 opens it, 0 seals it again.
 */
UCLASS()
class DANNYPHANTOM_API ADPCryoPod : public AActor
{
	GENERATED_BODY()

public:
	ADPCryoPod();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pod")
	FName UnlockFlag = TEXT("MechSuitUnlocked");

	/** Where the canopy goes when the pod opens, from where it is when sealed (the pod's own directions, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pod")
	FVector CanopyOpenOffset = FVector(0.f, 0.f, 235.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pod", meta = (ClampMin = "0.2"))
	float OpenSeconds = 4.f;

	UFUNCTION(BlueprintPure, Category = "Pod")
	bool IsOpen() const { return bUnlocked; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void Check();
	void ShowState();

	struct FPart
	{
		TWeakObjectPtr<USceneComponent> Component;
		FVector Home = FVector::ZeroVector;
		float Intensity = 0.f;
	};
	TArray<FPart> Canopy, Suit, Pulse;
	FTimerHandle Timer;
	bool bUnlocked = false;
	float Open = 0.f;          // 0 sealed .. 1 open
};
