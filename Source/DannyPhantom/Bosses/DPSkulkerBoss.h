#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DPSkulkerBoss.generated.h"

class UDPInteractableComponent;
class UStaticMeshComponent;
class ADPStakeoutVan;

UENUM(BlueprintType)
enum class EDPSkulkerPhase : uint8
{
	Hidden,
	Skirmish,     // the afternoon ambush: he tests Danny and leaves
	Hunt,         // 100% to 65%
	Camouflage,   // 65% to 35%: he cloaks
	Bait,         // scripted, at 45%: Jack is caged
	Overclock,    // 35% to 20%
	Weakened,     // ready for the thermos (no longer used: he escapes instead)
	Escaping      // at 20%: he breaks off and flies away, too fast to follow
};

/**
 * Skulker, the hunter. He follows the mission steps the way Ember does:
 *   Custom step SkirmishTag  -> the first skirmish (cannot be beaten; he reports the tag when he leaves)
 *   Custom step FightTag     -> the boss fight (he reports the tag when he is down to the capture point)
 *   Interact step CaptureTag -> he is helpless; the thermos captures him
 * Hits arrive through ReceiveDPHit (BP_SkulkerBoss wires the DamagePawn interface event to it), and from Danny's
 * shots striking him while he is cloaked. Console: DP.SkulkerPhase 1/2/3/4 jumps to a phase during the fight.
 */
UCLASS()
class DANNYPHANTOM_API ADPSkulkerBoss : public ACharacter
{
	GENERATED_BODY()

public:
	ADPSkulkerBoss();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skulker")
	TObjectPtr<UDPInteractableComponent> Capture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Mission")
	FName SkirmishTag = TEXT("M10_Skirmish");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Mission")
	FName FightTag = TEXT("M10_Skulker");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Mission")
	FName CaptureTag = TEXT("M10_SkulkerCapture");

	/** Reported (Custom) when Jack is caged and when he is freed, for mission steps, checkpoints or dialogue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Mission")
	FName BaitStartedTag = TEXT("M10_JackCaged");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Mission")
	FName BaitEndedTag = TEXT("M10_JackFreed");

	/** Health taken by one ordinary hit, out of 100. 2.5 = forty hits for the whole fight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Fight")
	float DamagePerHit = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Fight")
	float CapturePoint = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Fight")
	float CaptureWindow = 10.f;

	/** He stays within this distance of where he was placed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Fight")
	float LeashRadius = 2600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Fight")
	float SkirmishSeconds = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Fight")
	TSubclassOf<AActor> ShotClass;

	/**
	 * Points with this tag are the route of his getaway chase: he flies them once, in the order of their ChaseNN tags, and
	 * gets away at the last one. They are placed by GameEdits/Maps/OpenWorldMap/Skulker chase route.txt. With fewer than
	 * two such points he loops round the yard as before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Chase")
	FName ChaseRouteTag = TEXT("SkulkerRoute");

	/** On a route he gets away after this many seconds even if he has not reached its last point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Chase")
	float ChaseRouteMaxSeconds = 300.f;

	UFUNCTION(BlueprintCallable, Category = "Skulker")
	void ReceiveDPHit();

	/** A hit worth Scale ordinary hits (the balance table sends stronger and weaker attacks this way). */
	void ReceiveScaledHit(float Scale) { TakeDamageAmount(DamagePerHit * FMath::Max(Scale, 0.f)); }

	UFUNCTION(BlueprintPure, Category = "Skulker")
	EDPSkulkerPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "Skulker")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintImplementableEvent, Category = "Skulker")
	void OnPhaseChanged(EDPSkulkerPhase NewPhase);

	/** Caught by a snare, dazzled by a lamp or netted by Jack: he hangs helpless and hits count double. */
	UFUNCTION(BlueprintCallable, Category = "Skulker")
	void Stun(float Seconds);

	/** A lit lamp is on him: no cloak while this keeps being called. */
	void RevealFor(float Seconds);

	bool IsCloaked() const { return bCloaked; }
	bool IsCharging() const { return Move == 4 && MoveStep == 1; }
	bool IsInFight() const { return Phase == EDPSkulkerPhase::Hunt || Phase == EDPSkulkerPhase::Camouflage || Phase == EDPSkulkerPhase::Overclock || Phase == EDPSkulkerPhase::Bait; }

	/** The thermos was used on him. True if he was ready and is now captured. */
	bool TryThermosCapture(AActor* Catcher);

	/** Would the thermos take him right now? (asks only; changes nothing) */
	bool CanThermosCapture(const AActor* Catcher) const;

	/** Jack is out of the cage: the fight goes on. */
	void EndBait();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);

	UFUNCTION()
	void HandleMissionEvent(class UDPMissionData* Mission);

	UFUNCTION()
	void HandleBodyHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector Impulse, const FHitResult& Hit);

	void UpdatePhase();
	void SetPhase(EDPSkulkerPhase NewPhase);
	void TakeDamageAmount(float Amount);
	void CheckHealthSteps();
	void Recover();
	void StartFight();
	void SetCloaked(bool bNow);
	void ChooseMove();
	void TickMove(float DeltaSeconds, class ACharacter* Player);
	void TickFlight(float DeltaSeconds, class ACharacter* Player);
	void FireShotAt(const FVector& Target);
	void HurtPlayer(class ACharacter* Player, const TCHAR* DamageEvent);
	ADPStakeoutVan* FindVan() const;

	EDPSkulkerPhase Phase = EDPSkulkerPhase::Hidden;
	float Health = 100.f;
	float SkirmishLost = 0.f;
	float SkirmishTime = 0.f;
	bool bRecovered = false;
	bool bBarShown = false;
	bool bBaitDone = false;
	bool bCloaked = false;
	float CloakBlocked = 0.f;      // seconds before he may cloak again
	float StunTime = 0.f;
	float NextMove = 2.f;
	int32 Move = 0;                // 0 none, 1 blaster, 2 net, 3 snare, 4 charge, 5 rockets, 6 sniper
	int32 MoveStep = 0;
	float MoveTime = 0.f;
	int32 ShotsLeft = 0;
	int32 ChargesLeft = 0;
	FVector ChargeDir = FVector::ForwardVector;
	bool bChargeHit = false;
	FVector Home = FVector::ZeroVector;
	float OrbitAngle = 0.f;
	TWeakObjectPtr<AActor> ShotTarget;
	int32 LastCheat = 0;
	FTimerHandle RecoverTimer;
	float EscapeTime = 0.f;
	FVector EscapeDir = FVector::UpVector;
	bool bEscapeReported = false;

	// end of the first meeting: he jets off up and away before vanishing
	bool bSkirmishExit = false;
	float SkirmishExitTime = 0.f;
	void BeginSkirmishExit();

	// animation: his idle most of the time, the shooting loop only around a shot
	UPROPERTY(Transient)
	TObjectPtr<class UAnimationAsset> IdleAnim;
	UPROPERTY(Transient)
	TObjectPtr<class UAnimationAsset> ShootAnim;
	UPROPERTY(Transient)
	TObjectPtr<class UAnimationAsset> PlayingAnim;
	float LastShotTime = -100.f;
	void TickAnimation();
	// the chase before he gets away
	bool bChasing = false;
	float ChaseTime = 0.f;
	float ChaseMeter = 0.f;
	float ChaseShot = 0.f;
	int32 ChasePoint = 0;
	TArray<FVector> ChasePoints;
	bool bChaseRoute = false;      // true: a route across town, flown once; false: the loop round the yard
	void BuildChasePoints();
	void TickChase(float DeltaSeconds, ACharacter* Player);
	void Launch();
	/** His own shots must not hit him: shot and body ignore each other. */
	void IgnoreEachOther(AActor* Shot);
	/** Distance from his centre that is clear of his body. */
	float ClearOfBody() const;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Shimmer;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Dot;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UNiagaraComponent>> JetFlames;

	UPROPERTY(Transient)
	TObjectPtr<class UNiagaraComponent> EscapeTrail;

	TWeakObjectPtr<class ADPRadarBeacon> Beacon;
	float BeaconCooldown = 0.f;
	float LostTime = 0.f;
	bool bSaidBeaconLine = false;
	float JetFlare = -1.f;
	void MakeJets();
	void SetJetFlare(float Amount);
	/** Invisible Danny: he loses him, says a line and fires a radar beacon. True while he cannot see him. */
	bool TickBeacon(float DeltaSeconds, class ACharacter* Player);

	// the sniper, at the start of the first meeting (move 6)
	bool bSnipeStance = false;
	float SnipeFarTime = 0.f;
	float SnipeLock = 0.f;
	bool bSaidLockSound = false;
	FVector AimPoint = FVector::ZeroVector;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SnipeLaser;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SnipeDot;
	bool TickSnipe(float DeltaSeconds, class ACharacter* Player);
	void ShowSnipeLaser(const FVector& From, const FVector& To, float Charge, float Thickness = 1.f);
	void HideSnipeLaser();
	void FireSnipe(class ACharacter* Player, bool bOnTarget);
public:
	/** First meeting: while Danny is farther than this (cm) Skulker snipes from a distance; closer, he switches to his blaster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Sniper")
	float SnipeRange = 1800.f;
	/** Seconds the red dot must stay on Danny before the shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Sniper")
	float SnipeLockSeconds = 3.f;
	/** How far away he hangs back while sniping, and how high. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Sniper")
	float SnipePerchDistance = 2400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Sniper")
	float SnipeHeight = 700.f;
	/** How quickly the dot catches up with Danny (higher = harder to shake off). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Sniper")
	float SnipeAimFollow = 2.6f;
	/** Ghost power a raised shield loses when it stops the shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skulker|Sniper")
	float SnipeShieldPowerCost = 25.f;
};
