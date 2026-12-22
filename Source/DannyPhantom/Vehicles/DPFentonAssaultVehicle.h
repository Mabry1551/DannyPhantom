#pragma once

#include "CoreMinimal.h"
#include "Vehicles/VehDrivableCar.h"
#include "DPFentonAssaultVehicle.generated.h"

class UNiagaraComponent;

/**
 * The Fenton Assault Vehicle: the drivable car with the owner's model as its body, tuned heavy (slow to get going, fast
 * on a straight, wide turns, lots of grip, high ride, camera far back) and four extras, each with its own switch:
 *   horn    (IA_Drive_Horn)    people jump out of the way
 *   ram     (always on)        ghosts and traffic in the way are knocked aside and hurt (balance row CarRam)
 *   boost   (IA_Drive_Boost)   a short jet burst, then a cooldown
 *   shield  (IA_Drive_Shield)  a ghost-proof bubble while held, draining its own meter
 * Shown once the story flag AssaultVehicleUnlocked is set; remembered where it was left (CarId FentonAssaultVehicle).
 */
UCLASS()
class DANNYPHANTOM_API ADPFentonAssaultVehicle : public AVehDrivableCar
{
	GENERATED_BODY()

public:
	ADPFentonAssaultVehicle();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Assault Vehicle")
	TObjectPtr<UStaticMeshComponent> Shell;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Assault Vehicle")
	TObjectPtr<UStaticMeshComponent> Bubble;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Assault Vehicle")
	TObjectPtr<UNiagaraComponent> JetLeft;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Assault Vehicle")
	TObjectPtr<UNiagaraComponent> JetRight;

	/** Turn the model if its nose does not point along +X (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle")
	float MeshYaw = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle")
	/** The model came in small (about 1.9 m long): this brings it to about 3.8 m. */
	float MeshScale = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	bool bHorn = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	bool bRam = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	bool bBoost = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	bool bShield = true;

	/** Below this speed (cm/s) things in the way are braked for as usual; above it they are rammed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	float RamSpeed = 450.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	float BoostSeconds = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	float BoostCooldown = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	float BoostPush = 2600.f;
	/** Shield meter: 100 when full; drains per second while up, refills per second while down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	float ShieldDrain = 22.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assault Vehicle|Extras")
	float ShieldRefill = 9.f;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> HornAction;
	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> BoostAction;
	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> ShieldAction;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	float GetShieldMeter() const { return ShieldMeter; }

protected:
	virtual void BeginPlay() override;
	virtual bool RamThrough(AActor* Other) override;
	virtual void OnBumped(AActor* Other, float IntoSpeed) override;

private:
	void FitToModel();
	void Horn();
	void StartBoost();
	void ShieldOn();
	void ShieldOff();
	void Ram(AActor* Other, float Strength);

	float BoostLeft = 0.f;
	float BoostReadyAt = 0.f;
	float ShieldMeter = 100.f;
	bool bShieldHeld = false;
	bool bShieldUp = false;
	float BaseStraightTop = 0.f;
	float BaseFov = 90.f;
	TMap<TWeakObjectPtr<AActor>, float> RammedAt;
};
