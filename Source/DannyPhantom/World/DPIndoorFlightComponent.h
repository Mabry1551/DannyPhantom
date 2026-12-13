#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DPIndoorFlightComponent.generated.h"

class ACharacter;

/**
 * Makes a ghost fight like it is indoors: it floats at about head height, keeps a few metres from Danny, slides
 * sideways around him, turns back when it meets a wall, and shoots when it can see him.
 * Add it to a ghost (a DPGhostWave with Indoor Flight ticked adds it for you). The ghost's own behaviour tree is
 * paused while this is in charge; its health, stun and thermos capture keep working as before.
 */
UCLASS(ClassGroup = (DannyPhantom), meta = (BlueprintSpawnableComponent))
class DANNYPHANTOM_API UDPIndoorFlightComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDPIndoorFlightComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	float FlySpeed = 330.f;

	/** How far from Danny it likes to be (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	float PreferredDistance = 430.f;

	/** How far above Danny's middle it floats (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	float HoverHeight = 70.f;

	/** It only wakes up when Danny is this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	float NoticeDistance = 2600.f;

	/** Seconds between shots (picked at random between these). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	FVector2D ShotEvery = FVector2D(1.8f, 3.2f);

	/** The ghost Blueprint's own event that fires its shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	FName FireEvent = TEXT("Spawn EctoBall");

	/** If Leash Radius is above 0 the ghost stays within that distance of Leash Centre (e.g. it keeps to a field). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	FVector LeashCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	float LeashRadius = 0.f;

	/** Never floats lower than this above the ground (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight")
	float MinHeightAboveGround = 90.f;

	/** Runs away when its health drops below Flee Below (a share of the health it started with). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight|Weak")
	bool bFleeWhenWeak = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight|Weak", meta = (ClampMin = "0", ClampMax = "1"))
	float FleeBelow = 0.4f;

	/** At or below this share of its health it stops fighting and slowly fades away on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight|Weak", meta = (ClampMin = "0", ClampMax = "1"))
	float FadeBelow = 0.2f;

	/** Seconds it takes to fade away once it is that weak. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Indoor Flight|Weak", meta = (ClampMin = "1"))
	float FadeSeconds = 9.f;

	/** Sets the numbers for a fight out in the open: fast, close, shoots often, runs when weak. */
	UFUNCTION(BlueprintCallable, Category = "Indoor Flight")
	void UseOutdoorSettings();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	float StrafeSign = 1.f;
	float NextShot = 0.f;
	float FireAt = 0.f;
	bool bWindingUp = false;
	float NextFlip = 0.f;
	float Bob = 0.f;
	FVector SearchSpot = FVector::ZeroVector;
	float StartHealth = -1.f;
	float HealthCheckIn = 0.f;
	float HealthShare = 1.f;

	bool StatCall(const TCHAR* Function, double In, double& Out) const;
};
