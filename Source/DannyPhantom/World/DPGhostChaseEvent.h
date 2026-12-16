#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPGhostChaseEvent.generated.h"

class ADPCitizenPath;
class USkeletalMeshComponent;

/**
 * An open-world side event: now and then, when Danny is near, a ghost chases a townsperson around here.
 * Beat the ghost to save them (money and the town's thanks); wait too long and they get away on their own.
 * The person's look comes from the Look From route (its people, run and idle animations).
 */
UCLASS()
class DANNYPHANTOM_API ADPGhostChaseEvent : public AActor
{
	GENERATED_BODY()

public:
	ADPGhostChaseEvent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	TObjectPtr<ADPCitizenPath> LookFrom;

	/** The ghost that does the chasing (loaded when play begins). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	TSoftClassPtr<APawn> GhostClass;

	/** The chase starts when Danny is between these distances (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	float StartWithin = 3500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	float NotCloserThan = 1200.f;

	/** How far from this spot they run around (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	float RunRadius = 900.f;

	/** Seconds before it can happen here again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	float Cooldown = 180.f;

	/** Seconds the player has to step in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	float ChaseSeconds = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	int32 RewardMoney = 20;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ghost Chase")
	TObjectPtr<USkeletalMeshComponent> Runner;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void Start();
	void Finish(bool bSaved);
	bool Allowed() const;

	UFUNCTION()
	void HandleGhostGone(AActor* Ghost);

	UPROPERTY(Transient)
	TObjectPtr<APawn> Ghost;

	UPROPERTY(Transient)
	TObjectPtr<UClass> GhostClassLoaded;

	enum class EState : uint8 { Idle, Chase, After };
	EState State = EState::Idle;
	float Left = 0.f;              // seconds left in this state
	float Ready = 20.f;            // seconds until it may start
	float Angle = 0.f;             // where on its loop the runner is
	float CheckTimer = 0.f;
	UPROPERTY(Transient) TObjectPtr<class UAnimationAsset> RunAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimationAsset> IdleAnim;
	float MeshYaw = -90.f;
};
