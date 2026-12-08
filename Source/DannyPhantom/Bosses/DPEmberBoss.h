#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DPEmberBoss.generated.h"

class UNiagaraComponent;
class UDPInteractableComponent;
class UAnimationAsset;

UENUM(BlueprintType)
enum class EDPEmberPhase : uint8
{
	Hidden,
	Performing,   // on stage, before the fight
	Shielded,     // phase 1: the crowd's chanting shields her
	Speakers,     // phase 2: still shielded while the speakers stand
	Exposed,      // phase 3: shield down
	Weakened      // ready for the thermos
};

/**
 * Ember, the M5 boss. Her phase follows the M5 objectives. Hits arrive through ReceiveDPHit
 * (BP_EmberBoss wires the DamagePawn interface event to it).
 */
UCLASS()
class DANNYPHANTOM_API ADPEmberBoss : public ACharacter
{
	GENERATED_BODY()

public:
	ADPEmberBoss();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ember")
	TObjectPtr<UNiagaraComponent> Shield;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ember")
	TObjectPtr<UDPInteractableComponent> Capture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember")
	FName MissionId = TEXT("M5");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Objectives")
	FName ShieldPhaseTag = TEXT("M5_EmberPhase1");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Objectives")
	FName SpeakerTag = TEXT("M5_Speaker");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Objectives")
	FName ExposedPhaseTag = TEXT("M5_EmberPhase3");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Objectives")
	FName CaptureTag = TEXT("M5_EmberCapture");

	/** Hits on the shield before Tucker notices the speakers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight", meta = (ClampMin = "1"))
	int32 ShieldHits = 6;

	/** Hits to wear her down once exposed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight", meta = (ClampMin = "1"))
	int32 ExposedHits = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight")
	TSubclassOf<AActor> FireballClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight", meta = (ClampMin = "0.3"))
	float ShieldedFireInterval = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight", meta = (ClampMin = "0.3"))
	float ExposedFireInterval = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Animation")
	TObjectPtr<UAnimationAsset> PerformAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Animation")
	TObjectPtr<UAnimationAsset> FightAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Animation")
	TObjectPtr<UAnimationAsset> WeakenedAnimation;

	UFUNCTION(BlueprintCallable, Category = "Ember")
	void ReceiveDPHit();

	UFUNCTION(BlueprintPure, Category = "Ember")
	EDPEmberPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintImplementableEvent, Category = "Ember")
	void OnPhaseChanged(EDPEmberPhase NewPhase);

	UFUNCTION(BlueprintImplementableEvent, Category = "Ember")
	void OnShieldHit();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);

	UFUNCTION()
	void HandleMissionEvent(class UDPMissionData* Mission);

	void UpdatePhase();
	void SetPhase(EDPEmberPhase NewPhase);
	void Fire();
	void FacePlayer();

	EDPEmberPhase Phase = EDPEmberPhase::Hidden;
	int32 ShieldHitCount = 0;
	int32 ExposedHitCount = 0;
	FTimerHandle FireTimer;
};
