#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "DPLunchLadyBoss.generated.h"

class UDPInteractableComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDPLunchPhase : uint8
{
	Hidden,
	Barrage,      // food rises from the tables and drifts at Danny: block it with the shield; she cannot be hurt
	Tired,        // she sits down to catch her breath: the time to attack
	Weakened      // worn out: the thermos can take her
};

/**
 * A glowing ball of food that lifts off a table and drifts slowly toward Danny. The shield pops it; otherwise it hurts.
 */
UCLASS()
class DANNYPHANTOM_API ADPFoodOrb : public AActor
{
	GENERATED_BODY()

public:
	ADPFoodOrb();
	virtual void Tick(float DeltaSeconds) override;

	void Launch(float InSpeed, const FLinearColor& Colour);

	UPROPERTY(VisibleAnywhere, Category = "Orb")
	TObjectPtr<UStaticMeshComponent> Ball;

private:
	FVector Start = FVector::ZeroVector;
	FVector Dir = FVector::ZeroVector;
	float Age = 0.f;
	float Speed = 180.f;
};

/**
 * The Lunch Lady (stand-in look: the generic ghost, bigger, in an apron and cap). Driven by mission M9's steps:
 * Custom FightTag = the fight, Interact CaptureTag = capture her with the thermos. She cycles between a barrage of food
 * (blocked with the shield, each barrage faster and denser) and a tired spell where she can be hurt.
 */
UCLASS(Blueprintable)
class DANNYPHANTOM_API ADPLunchLadyBoss : public ACharacter
{
	GENERATED_BODY()

public:
	ADPLunchLadyBoss();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lunch Lady")
	TObjectPtr<UDPInteractableComponent> Capture;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lunch Lady")
	TObjectPtr<UStaticMeshComponent> Apron;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lunch Lady")
	TObjectPtr<UStaticMeshComponent> Cap;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Mission")
	FName FightTag = TEXT("M9_LunchLady");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Mission")
	FName CaptureTag = TEXT("M9_LunchLadyCapture");

	/** Where food rises from (table and booth tops, in world space). Filled in by the level script. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	TArray<FVector> OrbSpawns;

	/** Health lost to one ecto orb while she is tired (other attacks scale from the balance table). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float DamagePerHit = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float CapturePoint = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float CaptureWindow = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float TiredSeconds = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float FirstOrbSpeed = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float OrbSpeedStep = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lunch Lady|Fight")
	float MaxOrbSpeed = 560.f;

	void ReceiveScaledHit(float Scale);

	/** Older Blueprint hits (BP_LunchLadyBoss wires the DamagePawn interface event to this): one ordinary hit. */
	UFUNCTION(BlueprintCallable, Category = "Lunch Lady")
	void ReceiveDPHit() { ReceiveScaledHit(1.f); }
	bool CanThermosCapture(const AActor* Catcher) const;
	bool TryThermosCapture(AActor* Catcher);

	/** The thermos has started pulling her in: the capture will count, and she can no longer recover. */
	void NotifyCaptureStarted();
	EDPLunchPhase GetPhase() const { return Phase; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);

	UFUNCTION()
	void HandleMissionEvent(class UDPMissionData* Mission);

	void UpdatePhase();
	void SetPhase(EDPLunchPhase NewPhase);
	void StartBarrage();
	void SpawnOrb();
	void Recover();
	void Say(const TCHAR* Scene) const;

	EDPLunchPhase Phase = EDPLunchPhase::Barrage;
	FVector Home = FVector::ZeroVector;
	float FloorZ = 0.f;
	float Health = 100.f;
	int32 Wave = 0;
	int32 OrbsLeft = 0;
	float NextOrb = 0.f;
	float PhaseTime = 0.f;
	float Age = 0.f;
	bool bRecovered = false;
	bool bCaptureStarted = false;
	bool bBarShown = false;
	FTimerHandle RecoverTimer;
	TArray<TWeakObjectPtr<ADPFoodOrb>> Orbs;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Sparkles;
};
