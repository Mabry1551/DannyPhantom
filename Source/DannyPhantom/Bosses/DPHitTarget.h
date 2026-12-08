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

	UFUNCTION(BlueprintCallable, Category = "Target")
	void ReceiveDPHit();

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
