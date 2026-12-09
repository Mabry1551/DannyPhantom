#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPHitTarget.generated.h"

class UStaticMeshComponent;

/**
 * Something Danny breaks with his powers (e.g. Ember's speaker stacks). Tagged "Enemy" so projectiles damage it.
 * Hits arrive through ReceiveDPHit (a Blueprint child wires the DamagePawn interface event to it).
 * When broken it reports a Custom objective event with ReportTag and disappears.
 */
UCLASS()
class DANNYPHANTOM_API ADPHitTarget : public AActor
{
	GENERATED_BODY()

public:
	ADPHitTarget();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Target")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target", meta = (ClampMin = "1"))
	int32 HitsToBreak = 5;

	/** Custom objective event sent when broken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target")
	FName ReportTag;

	/** Only takes hits while the current objective is Custom with ReportTag (empty = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target")
	bool bOnlyDuringObjective = true;

	/** A coloured light on the target while it can be hit, so the player can see what to shoot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Target")
	TObjectPtr<class UPointLightComponent> Glow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target|Glow")
	bool bGlow = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target|Glow")
	FLinearColor GlowColour = FLinearColor(1.f, 0.05f, 0.03f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target|Glow")
	float GlowIntensity = 60000.f;

	/** A looping sound that comes out of this target (e.g. Ember's song from a loudspeaker) until it is broken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target|Sound")
	TObjectPtr<class USoundBase> LoopSound;

	/** If not empty, the sound only plays while one of these missions is running. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target|Sound")
	TArray<FName> SoundMissions;

	/** How far away it can still be heard (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target|Sound")
	float SoundDistance = 4500.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Target|Sound")
	TObjectPtr<class UAudioComponent> Audio;

	UFUNCTION(BlueprintCallable, Category = "Target")
	void ReceiveDPHit();

protected:
	virtual void BeginPlay() override;
	void UpdateGlow();
	FTimerHandle GlowTimer;
	float GlowTime = 0.f;

public:

	UFUNCTION(BlueprintPure, Category = "Target")
	bool IsBroken() const { return bBroken; }

	/** Play a break effect or sound in a Blueprint child. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Target")
	void OnBroken();

	UFUNCTION(BlueprintImplementableEvent, Category = "Target")
	void OnHit(int32 HitsLeft);

private:
	int32 Hits = 0;
	bool bBroken = false;
};
