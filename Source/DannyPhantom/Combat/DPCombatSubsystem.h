#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/LatentActionManager.h"
#include "Combat/DPBalanceTypes.h"
#include "DPCombatSubsystem.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMeshComponent;
class USpringArmComponent;

/**
 * Combat feel and fairness, done from outside the character Blueprints by watching what happens:
 *  - when an enemy loses health: a white flash, a shove away from the player, a split-second freeze on big hits, a camera jolt
 *  - when the player loses health: a red flash and a stronger jolt
 *  - a punch steps toward a nearby enemy; a dodge (input IA_Dodge) dashes and is briefly safe
 *  - lock-on moves to the next enemy when the target is gone, or on IA_SwitchTarget
 *  - flying ghosts must ask before firing, so they shoot one at a time, and they glow before each shot
 * Balance multipliers come from Config/DefaultGame.ini, section [DannyPhantom.Balance].
 */
UCLASS()
class DANNYPHANTOM_API UDPCombatSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDPCombatSubsystem* Get(const UObject* WorldContextObject);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPCombatSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** A quick dash the way the player is pushing the stick (backwards if not pushing), safe from hits for a moment. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	void Dodge();

	/** The dash's level, 1 to 3: 1 plus every Dash Booster bought (effect "DashLevel"), or DP.DashLevel when set. */
	static int32 GetDashLevel(const UObject* WorldContextObject);

	/** While locked on: move the lock to the next enemy to the right (wraps round). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	void SwitchTarget(bool bToTheRight = true);

	/** Lock-on off: clears the target, its marker and outline, and gives the free camera back. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	void Unlock();

	/** The defence button was pressed: use whichever defensive power sits in the second slot. */
	void DefencePressed();

	/** The defensive power in the second slot, spelled as the power list spells it: "Shield", "Invis" or "Intangibility". */
	static FString GetDefensiveSlotName();

	/** Puts a power in the attack slot (power list numbering, e.g. 0 = ecto orb) and tells the player Blueprint. */
	static void EquipOffensive(APawn* Player, int32 Number);
	/** Puts shield (10), invisibility (8) or intangibility (9) in the defence slot. */
	static void EquipDefensive(const UObject* WorldContextObject, int32 Number);
	/** What is in the attack slot right now by power list numbering, or -1. */
	static int32 GetOffensiveNumber(const APawn* Player);
	static int32 GetDefensiveNumber() { return DefensiveSlot; }

	/** The attack wheel was closed with nothing picked: no attack power is ready (and the thermos goes away). */
	static void ClearOffensive() { bNoAttackPower = true; }
	static bool HasNoAttackPower() { return bNoAttackPower; }

	/** Called when the lock-on button is pressed: if a lock was already on, it comes off. */
	void LockButtonPressed();

	/** Makes an actor's meshes glow one colour for a moment. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	void Flash(AActor* Actor, FLinearColor Colour, float Seconds = 0.12f);

	/** A short camera shake. 1 = being hit. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	void JoltCamera(float Strength = 1.f);

	/** One damage call for anything with the stat system: takes Amount off its health. Returns false if nothing happened. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (WorldContext = "WorldContextObject"))
	static bool DealDamage(const UObject* WorldContextObject, AActor* Target, float Amount);

	/** Enemies call this before shooting. False = someone else has just fired, wait a moment. */
	bool RequestShot(const AActor* Ghost);

	/**
	 * THE one damage call. Looks the attack up by name in the balance table (/Game/Balance/DT_Attacks) and takes that much
	 * health from the target, with every rule in one place: Danny's safe moment and shield, a ghost's own reactions
	 * (ice, freeze, its health bar and defeat), bosses with their own health, hit feel and the damage numbers overlay.
	 * Causer is whatever did it (a projectile passes itself); an actor tag "Attack:Name" on the causer overrides the name.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (WorldContext = "WorldContextObject", DefaultToSelf = "Causer"))
	static bool DealAttack(const UObject* WorldContextObject, AActor* Target, FName AttackName, AActor* Causer);

	/** The table row for an attack. False if there is no such row. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat")
	static bool FindAttack(FName AttackName, FDPAttackRow& OutRow);

	/** Human Danny threw a punch (his Blueprint only plays a sound): plays the swing, lands the hit and keeps the 1-2-3 count. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (DefaultToSelf = "Puncher"))
	static void NotifyPunch(AActor* Puncher);

	/**
	 * A fair warning before an enemy's attack: waits for a free turn (only a couple of enemies may attack at once),
	 * makes the attacker glow for Seconds, then carries on. Put straight after an attack event.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (Latent, LatentInfo = "LatentInfo", WorldContext = "WorldContextObject", DefaultToSelf = "Attacker"))
	static void AttackWindup(const UObject* WorldContextObject, AActor* Attacker, FLatentActionInfo LatentInfo, float Seconds = 0.4f);

	/** Enemies on foot ask before attacking. False = enough of them are attacking already. */
	bool RequestAttackTurn(const AActor* Attacker);

	/** Floating number over a target (only when DP.ShowDamage is 1). */
	void ShowDamageNumber(const AActor* Target, float Amount, const FString& Label, bool bOnPlayer);

	/** A hit that does nothing on purpose (a boss's shield or protection): a short grey flash and a dull sound. */
	void ShowImmune(AActor* Target);

	/** The Ghostly Wail: hurts every enemy within its reach around Danny (it used to hit only Danny himself). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Combat", meta = (DefaultToSelf = "Danny"))
	static void GhostlyWail(AActor* Danny);

	/** True for the story bosses (they keep their own fights: the Ice Beam only slows them). */
	static bool IsBossActor(const AActor* Actor);

	/** Danny takes this attack even through his shield and his safe moment (Ember's shield burst). */
	static bool HurtPlayerUnblockable(const UObject* WorldContextObject, FName AttackName);

	/** Shield down, visible, solid and human again (what Ember's shield burst does to him). */
	static void StripPlayerPowers(const UObject* WorldContextObject);

	/** World time of Danny's last dash (robot spiders let go when he dashes). */
	static float LastDashTime;

	/** True while the Ice Beam has this enemy frozen solid in a block of ice. */
	static bool IsFrozen(const AActor* Actor);

private:
	struct FTracked
	{
		double Health = -1.0;
		double Max = 1.0;
		float LastHit = -1000.f;
	};
	struct FFlash
	{
		TWeakObjectPtr<AActor> Actor;
		float Time = 0.f;
		TArray<TWeakObjectPtr<UMeshComponent>> Meshes;
		TArray<TWeakObjectPtr<UMaterialInterface>> Before;
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Ours;
	};
	struct FFreeze
	{
		TWeakObjectPtr<AActor> Actor;
		float Time = 0.f;
	};

	/**
	 * The Ice Beam's freeze. Held on an enemy it fills a meter; full, the enemy is frozen solid in a block of ice for a
	 * few seconds (cannot move or attack). A punch, finger blast or Ecto Ball on a frozen enemy shatters the ice for
	 * double damage. Bosses are only slowed. A higher Ice Beam level freezes sooner and for longer.
	 */
	struct FIce
	{
		float Meter = 0.f;
		float LastHit = -10.f;
		float FrozenLeft = 0.f;
		float SlowLeft = 0.f;
		TWeakObjectPtr<class UStaticMeshComponent> Block;
		TWeakObjectPtr<UMaterialInstanceDynamic> BlockMat;
	};
	TMap<TWeakObjectPtr<AActor>, FIce> Ice;
	void AddIce(AActor* Target);
	void TickIce(float DeltaTime);
	void FreezeSolid(AActor* Target, FIce& S);
	void EndIce(AActor* Target, FIce& S, bool bShatter);

	void EnemyHit(APawn* Enemy, APawn* Player, double Lost, FTracked& Track, double& Health);
	void TickTargeting(APawn* Player);
	void TickLunge(APawn* Player);
	void SetLock(APawn* Player, AActor* NewTarget);

	TMap<TWeakObjectPtr<APawn>, FTracked> Enemies;
	TArray<FFlash> Flashes;

	/** Beam ticks add up here before counting as one hit on enemies that count hits (Ember, loudspeakers, targets). */
	TMap<TWeakObjectPtr<AActor>, float> HitCredit;
	/** When each target last showed "no effect", so a held beam does not flash every tick. */
	TMap<TWeakObjectPtr<AActor>, float> ImmuneShownAt;
	TArray<FFreeze> Freezes;
	TWeakObjectPtr<USpringArmComponent> Arm;
	FVector ArmBase = FVector::ZeroVector;
	float JoltTime = 0.f;
	float JoltStrength = 0.f;
	double PlayerHealth = -1.0;
	float DodgeCooldown = 0.f;

	/**
	 * Danny's beams find their target with a trace that a character's capsule ignores, so only enemies whose model has
	 * a collision shape (a physics asset) could be hit: Skulker, Ember, Technus, Plasmius and the rest were missed.
	 * Every half second this makes the capsule of each shown enemy stop the trace, and lets it pass again when the
	 * enemy is hidden or no longer an enemy.
	 */
	void TickEnemyTraceBlock(float DeltaTime);
	float EnemyBlockClock = 0.f;
	TSet<TWeakObjectPtr<class UCapsuleComponent>> EnemyBlockers;
	bool bWasAttacking = false;
	bool bWasLocked = false;
	bool bWasFightMode = false;
	bool bShortened = false;
	float AttackStart = 0.f;
	float UsualAttackTime = 0.f;
	void TickAttackMode(APawn* Player);
	void TickPowerSlots(APawn* Player);
	void TickShieldDrain(APawn* Player, float DeltaTime);
	/** While a beam is on, Danny keeps his beam pose: the looping pose is started again whenever it runs out. */
	void TickBeamPose(APawn* Player);
	UPROPERTY()
	TObjectPtr<class UAnimMontage> BeamPose;
	float ShieldDrain = -1.f;
	static int32 DefensiveSlot;      // 8 invisibility, 9 intangibility, 10 shield (the power list's own numbering)
	static int64 OffensiveSlot;      // the power list value of the last offensive pick, -1 before any
	static bool bNoAttackPower;
	float SlotsAge = 0.f;
	int32 PendingOffensive = -1;     // read from the save; put back once the Blueprint has finished loading
	int32 SavedOffensive = -2;
	int32 SavedDefensive = -2;
	bool bUnlockAsked = false;
	bool bFlickArmed = true;
	float LastShotTime = -100.f;
	float ToEnemies = 1.f;
	float ToBosses = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> FlashMaterial;

	bool bTriedMaterial = false;

	// ---- melee: punch one, two and the finisher ----
	void TickMelee(APawn* Player);
	void StartPunch(APawn* Player, int32 Step, float HitDelay);
	void LandPunch(APawn* Player);
	bool HurtPlayer(APawn* Player, const FDPAttackRow& Row, FName Name, bool bUnblockable = false);
	static bool CallOldDamageEvent(AActor* Target, int32 Size);
	TWeakObjectPtr<class UAnimMontage> LastPunchMontage;
	float LastPunchPosition = 0.f;
	float LastPunchStart = -100.f;
	float PunchHitAt = -1.f;
	int32 ComboStep = 0;
	int32 PendingPunchStep = 0;
	TArray<float> AttackTurns;
};
