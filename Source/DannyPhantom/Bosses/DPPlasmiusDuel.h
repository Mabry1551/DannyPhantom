#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPPlasmiusDuel.generated.h"

class APawn;
class ACharacter;
class UDPMissionSubsystem;

/**
 * Runs the two Plasmius fights of the road trip mission (M12) in Vlad's mansion. One of these is placed in the map.
 * It does nothing until one of its mission steps is the current one, and it only talks to the mission through step tags:
 *
 *  LossTag     (Custom step)  Fight 1, the scripted loss. Plasmius splits into copies that cannot be beaten. The step is
 *                             completed after LossSeconds, or as soon as Danny's health is low. Danny is healed afterwards.
 *  ProtectTag  (Custom step)  Fight 2, part 1. Plasmius hovers in the ballroom and fires at Jack. A shot that Danny gets in
 *                             the way of counts as blocked; enough blocks complete the step. Too many hits on Jack start it again.
 *  ArmourTag   (Custom step)  Fight 2, part 2. Plasmius waits behind his shield while Danny overshadows the hunter armour.
 *                             (The overshadow itself completes that step; this actor only keeps Plasmius in place.)
 *  ShieldTag   (Custom step)  Fight 2, part 3. Each hit Danny lands counts; enough hits complete the step.
 *
 * Places are found by tag: HallPointTag (centre of fight 1), BallroomPointTag (where Plasmius hovers), JackTag (Jack).
 * Numbers can be changed without code in GameEdits/Settings.txt: DP.VladCopies, DP.VladLossSeconds, DP.VladLossHealth,
 * DP.VladShotEvery, DP.VladShotsToBlock, DP.VladJackHits, DP.VladShieldHits.
 */
UCLASS()
class DANNYPHANTOM_API ADPPlasmiusDuel : public AActor
{
	GENERATED_BODY()

public:
	ADPPlasmiusDuel();
	virtual void Tick(float DeltaSeconds) override;

	/** The mission these fights belong to. Outside it this actor does nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName MissionId = TEXT("M12");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName LossTag = TEXT("M12_VladLoss");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName ProtectTag = TEXT("M12_ProtectJack");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName ArmourTag = TEXT("M12_Armor");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName ShieldTag = TEXT("M12_CrackShield");

	/** The dialogue step right after the last hit. Plasmius stays in the room until it is over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName TruceTag = TEXT("RT_Truce");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName HallPointTag = TEXT("M12_DuelHall");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName BallroomPointTag = TEXT("M12_DuelBallroom");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	FName JackTag = TEXT("M12_Jack");

	/** The enemy to spawn as Plasmius (BP_Plasmius is loaded when the fight first needs it, if this is left empty). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	TSubclassOf<APawn> PlasmiusClass;

	/** What he fires at Jack (set in the constructor to BP_PlasmiusOrb). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	TSubclassOf<AActor> ShotClass;

	/** How far from the hall point the copies appear in fight 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	float CopyRingRadius = 520.f;

	/** A shot this close to Jack has hit him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	float JackHitRadius = 170.f;

	/** A shot that ends this close to Danny was blocked by him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Duel")
	float BlockRadius = 420.f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EStage : uint8 { Idle, Loss, Protect, Armour, Shield, Truce };

	EStage WantedStage(const UDPMissionSubsystem* Missions) const;
	void EnterStage(EStage NewStage);
	void TickLoss(float DeltaSeconds, UDPMissionSubsystem* Missions, ACharacter* Player);
	void TickProtect(float DeltaSeconds, UDPMissionSubsystem* Missions, ACharacter* Player);
	void TickShield(float DeltaSeconds, UDPMissionSubsystem* Missions);

	APawn* SpawnPlasmius(const FVector& Location, float Yaw, bool bWithBrain);
	void EnsureBallroomPlasmius();
	void RemovePlasmius();
	void KeepUnbeaten(bool bCountHits);
	void FireAtJack(AActor* Jack);
	void HidePlacedPlasmius();
	AActor* FindTagged(FName Tag) const;
	FVector PointOrHere(FName Tag) const;

	EStage Stage = EStage::Idle;
	float StageTime = 0.f;
	float ShotTime = 0.f;
	float HitPause = 0.f;
	int32 Blocks = 0;
	int32 JackHits = 0;
	int32 ShieldHits = 0;
	bool bPlacedHidden = false;
	/** This step's result has been sent to the mission; nothing more happens until the step changes. */
	bool bReported = false;

	/** Plasmius and his copies, with the health each one is kept at. */
	TArray<TWeakObjectPtr<APawn>> Copies;
	TMap<TWeakObjectPtr<APawn>, double> FullHealth;

	struct FShot
	{
		TWeakObjectPtr<AActor> Actor;
		FVector LastLocation = FVector::ZeroVector;
		float Age = 0.f;
	};
	TArray<FShot> Shots;
};
