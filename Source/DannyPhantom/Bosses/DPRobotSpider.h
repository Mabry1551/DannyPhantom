#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/DPHittable.h"
#include "DPRobotSpider.generated.h"

class UStaticMeshComponent;

/**
 * A piece of school technology Technus has brought to life: a box on six legs that crawls at Danny, crouches,
 * leaps, and if it lands on him latches on (small bites each second, and he is slowed). Shaken off by a dash
 * (the newest one), by going intangible (all of them) or by a punch. Built from simple shapes in code; the legs
 * walk by code too, so no model or skeleton is needed. Three looks: 0 monitor, 1 tower, 2 keyboard.
 */
UCLASS()
class DANNYPHANTOM_API ADPRobotSpider : public ACharacter, public IDPHittable
{
	GENERATED_BODY()

public:
	ADPRobotSpider();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spider")
	int32 Look = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spider")
	float MaxHealth = 50.f;

	/** It leaps when Danny is between these distances (cm) and in plain sight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spider")
	float LeapMin = 380.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spider")
	float LeapMax = 900.f;

	/** Called when it is destroyed (Technus counts them). */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnSpiderGone, ADPRobotSpider*);
	FOnSpiderGone OnGone;

	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual bool TakePlayerHit(float Damage, FName Attack, AActor* Causer) override;

	/** How many spiders are on Danny right now. */
	static int32 NumLatched();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EState : uint8 { Spawning, Crawl, Crouch, Leap, Stuck, Latched, Stunned };
	EState State = EState::Spawning;
	float StateTime = 0.f;
	float Health = 50.f;
	float LeapCooldown = 1.f;
	float BiteClock = 0.f;
	float LatchedAt = 0.f;
	float WalkPhase = 0.f;
	int32 Slot = 0;

	void BuildBody();
	void SetState(EState NewState);
	void TryLatch(ACharacter* Player);
	void Throw(bool bHard);
	void Die();
	void PoseLegs(float DeltaSeconds);
	static void UpdatePlayerSlow(ACharacter* Player);
	static void UpdateCallout(const UObject* Context);

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LegParts;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Glows;
	FVector BodyHalf = FVector(30.f, 30.f, 14.f);

	static TArray<TWeakObjectPtr<ADPRobotSpider>> Latched;
	static TWeakObjectPtr<ADPRobotSpider> Leaper;
	static float NoLatchUntil;
	static float BaseWalk;
	static float BaseFly;
};
