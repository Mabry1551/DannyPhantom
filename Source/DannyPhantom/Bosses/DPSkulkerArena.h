#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPSkulkerArena.generated.h"

class UStaticMeshComponent;
class USpotLightComponent;
class UDPInteractableComponent;
class ADPSkulkerBoss;

/** Runs one of the player Blueprint's damage events ("Damage Minor" / "Damage Medium" / "Damage Major") unless he is in his safe moment. */
DANNYPHANTOM_API void DPHurtPlayer(class ACharacter* Player, const TCHAR* DamageEvent);

/** Shared by the arena pieces: they only exist in the world while one of these missions is running (empty = always). */
UCLASS(Abstract)
class DANNYPHANTOM_API ADPArenaPiece : public AActor
{
	GENERATED_BODY()

public:
	ADPArenaPiece();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	TArray<FName> OnlyDuringMissions;

	/** True while its mission is running (or always, with no missions listed). */
	bool IsInPlay() const { return bInPlay; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void InPlayChanged() {}

	UFUNCTION()
	void HandleMission(class UDPMissionData* Mission);

	UFUNCTION()
	void HandleStep(int32 ObjectiveIndex);

public:
	/** Only present from this step of its mission onward (0 = from the start). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	int32 FromStep = 0;

protected:

	UStaticMeshComponent* AddShape(const TCHAR* Name, const TCHAR* Shape, const FVector& Location, const FVector& Scale, const TCHAR* PlaceholderMaterial, bool bCollide = true);

	bool bInPlay = true;
};

/** Makes the generator the lamps run from. Skulker can knock it out; Danny restarts it by standing at it for a few seconds. */
UCLASS()
class DANNYPHANTOM_API ADPGenerator : public ADPArenaPiece
{
	GENERATED_BODY()

public:
	ADPGenerator();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	int32 HitsToStop = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float RestartSeconds = 3.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arena")
	TObjectPtr<UDPInteractableComponent> Interactable;

	bool IsRunning() const { return bRunning; }
	void TakeHit();
	void ResetForFight();

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);

	bool bRunning = true;
	bool bRestarting = false;
	float RestartTime = 0.f;
	int32 Hits = 0;
};

/** A flood lamp Danny switches on by hand. Its cone shows a cloaked Skulker and dazzles him if he charges through it. */
UCLASS()
class DANNYPHANTOM_API ADPFloodLamp : public ADPArenaPiece
{
	GENERATED_BODY()

public:
	ADPFloodLamp();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float LitSeconds = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float CoolSeconds = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float Range = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float ConeHalfAngle = 28.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	int32 HitsToBreak = 3;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arena")
	TObjectPtr<USpotLightComponent> Light;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arena")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Extra seconds of light for every lamp, e.g. earned by disarming snares before the fight. */
	static float BonusSeconds;

	bool IsLit() const { return State == 1; }
	bool IsDead() const { return State == 3; }
	void TakeHit();
	void ResetForFight();

protected:
	virtual void InPlayChanged() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);
	void SetState(int32 NewState);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cone;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;

	int32 State = 0;      // 0 off, 1 lit, 2 cooling, 3 broken
	float StateTime = 0.f;
	int32 Hits = 0;
};

/** A disc Skulker drops. Once armed it cages Danny if he touches it, and Skulker himself if he charges across it. */
UCLASS()
class DANNYPHANTOM_API ADPSnareTrap : public AActor
{
	GENERATED_BODY()

public:
	ADPSnareTrap();
	virtual void Tick(float DeltaSeconds) override;

	bool IsArmed() const { return Age >= ArmDelay && !bSpent; }
	void Spend();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float ArmDelay = 1.f;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Disc;

	float Age = 0.f;
	bool bSpent = false;
};

/**
 * A thrown net. If it reaches Danny it pins him: he cannot move until he goes intangible, or holds Interact for a
 * few seconds. Jack's net cannon fires the same thing, which also stuns Skulker.
 */
UCLASS()
class DANNYPHANTOM_API ADPNetProjectile : public AActor
{
	GENERATED_BODY()

public:
	ADPNetProjectile();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Throw a net from a point in a direction. */
	static ADPNetProjectile* Throw(UWorld* World, const FVector& From, const FVector& Direction, bool bFromJack, AActor* Thrower);

	/** Pin the player where he stands (used by snares too). */
	static void PinPlayer(UWorld* World);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float Speed = 1700.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float EscapeSeconds = 3.f;

private:
	void StartPin(class ACharacter* Player);
	void Release();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ball;

	FVector Direction = FVector::ForwardVector;
	TWeakObjectPtr<AActor> Thrower;
	TWeakObjectPtr<class ACharacter> Pinned;
	bool bFromJack = false;
	bool bPinning = false;
	uint8 OldMode = 0;
	float Age = 0.f;
	float Escape = 0.f;
	static TWeakObjectPtr<ADPNetProjectile> ActivePin;
};

/** A slow rocket that turns toward Danny. Shoot it, or put a tree between you and it. */
UCLASS()
class DANNYPHANTOM_API ADPSeekerRocket : public AActor
{
	GENERATED_BODY()

public:
	ADPSeekerRocket();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float Speed = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float TurnRate = 70.f;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector Impulse, const FHitResult& Hit);
	void Explode();

	UPROPERTY()
	TObjectPtr<class USphereComponent> Body;

	FVector Direction = FVector::ForwardVector;
	float Age = 0.f;
	bool bGone = false;
};

/** The cage Skulker puts Jack in. Opening it frees him. */
UCLASS()
class DANNYPHANTOM_API ADPJackCage : public AActor
{
	GENERATED_BODY()

public:
	ADPJackCage();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arena")
	TObjectPtr<UDPInteractableComponent> Interactable;

	TWeakObjectPtr<class ADPStakeoutVan> Van;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);
};

/**
 * The Fenton van at the stakeout, with Jack. He sleeps in a chair until the fight wakes him, then fires a net cannon
 * at anything ghostly in front of the van. Skulker can cage him as bait; while caged he must not see Phantom.
 */
UCLASS()
class DANNYPHANTOM_API ADPStakeoutVan : public ADPArenaPiece
{
	GENERATED_BODY()

public:
	ADPStakeoutVan();
	virtual void Tick(float DeltaSeconds) override;

	/** The character Blueprint used for Jack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	TSoftClassPtr<AActor> JackClass;

	/** Where the cage appears for the bait beat (world position). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena", meta = (MakeEditWidget = true))
	FVector CageLocation = FVector(0.f, -1500.f, 90.f);

	/** If true, CageLocation is relative to the van; the placement script sets a world position and turns this off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	bool bCageLocationIsLocal = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float FireEvery = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float CannonRange = 1600.f;

	/** How far a caged Jack can see, and half the angle of his view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float JackSight = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	float JackViewHalfAngle = 70.f;

	/** Just the van to look at (e.g. parked at the house for the ride): no Jack, no cannon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	bool bPropOnly = false;

	void SetAwake(bool bNowAwake);
	void CageJack(ADPSkulkerBoss* By, const FVector& FaceToward);
	void FreeJack();
	bool IsJackCaged() const { return bCaged; }
	void ResetForFight();
	FVector GetCageWorldLocation() const;

protected:
	virtual void BeginPlay() override;
	virtual void InPlayChanged() override;

private:
	FVector ChairSpot() const;

	UPROPERTY()
	TObjectPtr<AActor> Jack;

	UPROPERTY()
	TObjectPtr<ADPJackCage> Cage;

	TWeakObjectPtr<ADPSkulkerBoss> Captor;
	bool bAwake = false;
	bool bCaged = false;
	bool bReturning = false;
	float FireTimer = 0.f;
	float ShoutTimer = -1.f;
	TWeakObjectPtr<AActor> ShoutTarget;
	bool bWasCannonTestStep = false;     // the "test the net cannon" step: a net flies when it is done
	float CagedAt = -100.f;              // world time Jack was caged (the camera shows it first)
	bool bJackSawPhantom = false;        // he shouts at the ghost once per caging
	FTimerHandle CageViewTimer;
	void EndCageView();
	void TestFire();
};

/**
 * Skulker's radar beacon: fired at invisible Danny, it flies to him and sticks (it always lands), blinks red and lets
 * Skulker see him while it lasts. Going intangible shakes it off.
 */
UCLASS()
class DANNYPHANTOM_API ADPRadarBeacon : public AActor
{
	GENERATED_BODY()

public:
	ADPRadarBeacon();
	virtual void Tick(float DeltaSeconds) override;

	void Launch(AActor* InTarget);
	bool IsStuck() const { return bStuck; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float FlightSeconds = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float StuckSeconds = 8.f;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ball;

	UPROPERTY()
	TObjectPtr<class UPointLightComponent> Blinker;

	TWeakObjectPtr<AActor> Target;
	FVector Start = FVector::ZeroVector;
	float Age = 0.f;
	float BlinkTimer = 0.f;
	bool bStuck = false;
	bool bBlinkOn = false;
};
