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

	/** Played (looping) from where she stands while she is on stage: performing, and through the fight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Sound")
	TObjectPtr<class USoundBase> PerformSound;

	/** How far away the song can still be heard (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Sound")
	float SongDistance = 7000.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ember|Sound")
	TObjectPtr<class UAudioComponent> Song;

	/** Her shield is a pulse: when a shot reaches her and the pulse is ready, it bursts out this far (cm) and stops the shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Shield")
	float ShieldPulseRadius = 1500.f;

	/** Seconds after a pulse before she can pulse again. Shots in that gap get through. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Shield")
	float ShieldPulseInterval = 3.5f;

	/** How hard the pulse shoves Danny back if he is inside it. 0 = no shove. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Shield")
	float ShieldPulsePush = 900.f;

	/** Seconds she stays helpless before she shakes it off and has to be worn down again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember", meta = (ClampMin = "3"))
	float CaptureWindow = 10.f;

	/** What she says when Danny turns invisible during the fight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight")
	FName InvisibleDialogue = TEXT("Ember_Invisible");

	/** Seconds Danny cannot turn invisible again after her pulse shows him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight")
	float InvisibleCooldown = 6.f;

	/** For sound and extra effects when the blue pulse goes off. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Ember")
	void OnDisruptPulse();

	/** Her guitar strum: a wall of energy that rolls across the floor towards Danny. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Strum")
	TSubclassOf<class ADPEnergyWave> WaveClass;

	/** Seconds between strums while her shield is up. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Strum")
	float ShieldedStrumInterval = 7.f;

	/** Seconds between strums once the shield is down. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Strum")
	float ExposedStrumInterval = 4.5f;

	/** Waves per strum once the shield is down (they follow each other). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Strum", meta = (ClampMin = "1", ClampMax = "4"))
	int32 ExposedWaves = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Animation")
	TObjectPtr<UAnimationAsset> StrumAnimation;

	/** For sound and extra effects in BP_EmberBoss. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Ember")
	void OnStrum();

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

	/** The thermos only takes her once she is worn down (the capture step). True if she was captured. */
	bool TryThermosCapture(AActor* Catcher);

	/** The thermos has started pulling her in: the capture will count, and she can no longer recover. */
	void NotifyCaptureStarted();

	/** Would the thermos take her right now? (asks only; changes nothing) */
	bool CanThermosCapture(const AActor* Catcher) const;

	UFUNCTION(BlueprintImplementableEvent, Category = "Ember")
	void OnPhaseChanged(EDPEmberPhase NewPhase);

	UFUNCTION(BlueprintImplementableEvent, Category = "Ember")
	void OnShieldHit();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Shown when Danny attacks her on stage before the crowd's trance is broken (the mission restarts from the checkpoint). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ember|Fight")
	FText TooSoonLine = NSLOCTEXT("DP", "EmberTooSoon", "The crowd's trance needs to be broken first");

private:
	/** Attacked on stage too soon: the mission fails and starts over from the last checkpoint. */
	void FailTooSoon();
	void FinishFail();
	bool bFailing = false;
	FTimerHandle FailTimer;

	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);

	UFUNCTION()
	void HandleMissionEvent(class UDPMissionData* Mission);

	void UpdatePhase();
	void SetPhase(EDPEmberPhase NewPhase);
	void Fire();
	void Strum();
	void WatchForInvisible();
	void FirePulse();
	void GrowPulse();
	void StartPulse(const FLinearColor& Colour, float RadiusCm, bool bShowsDanny);
	void ShieldOff();
	void SendWave();
	void BackToLoop();
	void FacePlayer();

	void UpdateLooks();
	void TickLooks();
	void Recover();

	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> Bubble;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UStaticMeshComponent>> Sparkles;

	FTimerHandle LooksTimer;
	FTimerHandle RecoverTimer;
	float LooksAge = 0.f;
	bool bRecovered = false;
	bool bCaptureStarted = false;

	EDPEmberPhase Phase = EDPEmberPhase::Hidden;
	int32 ShieldHitCount = 0;
	int32 ExposedHitCount = 0;
	FTimerHandle FireTimer;
	FTimerHandle StrumTimer;
	FTimerHandle StealthTimer;
	FTimerHandle PulseTimer;
	FTimerHandle PulseGrowTimer;
	bool bPulsePending = false;
	float PulseAge = 0.f;
	float PulseTargetScale = 70.f;
	bool bPulseShowsDanny = false;
	double NextShieldPulse = 0.0;
	FTimerHandle ShieldOffTimer;
	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> Pulse;

	UPROPERTY(Transient)
	TObjectPtr<class UNiagaraComponent> PulseFX;
	FTimerHandle WaveTimer;
	FTimerHandle LoopTimer;
	int32 WavesLeft = 0;
	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> LoopAnimation;
};
