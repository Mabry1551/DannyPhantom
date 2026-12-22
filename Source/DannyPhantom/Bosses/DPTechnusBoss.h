#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/DPHittable.h"
#include "DPTechnusBoss.generated.h"

class UDPInteractableComponent;
class ADPRobotSpider;

UENUM(BlueprintType)
enum class EDPTechnusPhase : uint8
{
	Hidden,
	Taunting,    // he keeps his distance and blinks away; the school's technology fights for him as robot spiders
	Fighting,    // all spiders gone: he fights himself
	Weakened,    // worn down: the thermos can take him (or more Ecto Beam destroys him)
	Destroyed    // blown apart: green smoke, nothing to catch, nothing to upload
};

/**
 * Technus (mission M11). Follows the mission like the other bosses:
 *   Custom step FightTag    -> taunting with spiders, then the fight; reports the tag when he is worn down
 *   Interact step CaptureTag -> worn down: the thermos takes him (the interactable reports the step)
 * Only the Ecto Beam really hurts him. Beamed past zero he is destroyed: the flag TechnusDestroyed is set, the capture
 * step is reported done, and later steps marked SkipIfStoryFlag=TechnusDestroyed (the upload) are passed over.
 * Places by tag: TechnusSpot01.. (where he stands and blinks to), TechnusSpawn (the computers that turn into spiders).
 */
UCLASS()
class DANNYPHANTOM_API ADPTechnusBoss : public ACharacter, public IDPHittable
{
	GENERATED_BODY()

public:
	ADPTechnusBoss();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Technus")
	TObjectPtr<UDPInteractableComponent> Capture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Mission")
	FName MissionId = TEXT("M11");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Mission")
	FName FightTag = TEXT("M11_Technus");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Mission")
	FName CaptureTag = TEXT("M11_TechnusCapture");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Spiders")
	int32 SpiderTotal = 10;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Spiders")
	int32 MaxSpidersAlive = 4;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Spiders")
	float SpiderEvery = 1.6f;

	/** He blinks away when Danny comes this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Fight")
	float BlinkDistance = 600.f;
	/** Health 100. At this much he is worn down and can be caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Fight")
	float WeakenAt = 25.f;
	/** Share of an attack's damage that is not the Ecto Beam (the beam does it all). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Fight")
	float OtherDamageScale = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Fight")
	float AttackEvery = 2.6f;
	/** Seconds he stays worn down before he shakes it off and has to be worn down again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Fight")
	float CaptureWindow = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Animation")
	TObjectPtr<class UAnimationAsset> IdleAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technus|Animation")
	TObjectPtr<class UAnimationAsset> CastAnimation;

	virtual bool TakePlayerHit(float Damage, FName Attack, AActor* Causer) override;
	virtual bool IsBossForHits() const override { return true; }
	virtual void Tick(float DeltaSeconds) override;

	bool CanThermosCapture(const AActor* Catcher) const;
	bool TryThermosCapture(AActor* Catcher);
	void NotifyCaptureStarted();

	EDPTechnusPhase GetPhase() const { return Phase; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);
	UFUNCTION()
	void HandleMissionEvent(class UDPMissionData* Mission);
	void UpdatePhase();
	void SetPhase(EDPTechnusPhase NewPhase);
	void UpdateBar();
	TArray<FVector> FindSpots() const;
	void BlinkAway();
	void FinishBlink();
	void SpawnSpider();
	void SpiderGone(ADPRobotSpider* Spider);
	void Attack();
	void FireBolt();
	void StartShock();
	void Recover();
	void Explode();
	void Say(const TCHAR* Scene);
	void PlayLoop();

	EDPTechnusPhase Phase = EDPTechnusPhase::Hidden;
	float Health = 100.f;
	float HurtSinceBlink = 0.f;
	int32 SpidersSpawned = 0;
	int32 SpidersBeaten = 0;
	int32 SpawnIndex = 0;
	int32 BoltsLeft = 0;
	bool bCaptureStarted = false;
	bool bSaidBeamTip = false;
	bool bBlinking = false;
	float BlinkClock = 0.f;
	FVector BlinkTo = FVector::ZeroVector;
	FVector Home = FVector::ZeroVector;
	TArray<TWeakObjectPtr<ADPRobotSpider>> Alive;
	// the floor shock
	float ShockRadius = -1.f;
	float ShockWindup = 0.f;
	bool bShockHit = false;
	FVector ShockOrigin = FVector::ZeroVector;
	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> ShockRing;
	FTimerHandle SpawnTimer;
	FTimerHandle AttackTimer;
	FTimerHandle BoltTimer;
	FTimerHandle RecoverTimer;
	FTimerHandle LoopTimer;
};
