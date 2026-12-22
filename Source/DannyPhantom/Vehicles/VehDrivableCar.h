#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "VehDrivableCar.generated.h"

class ACharacter;
class UBoxComponent;
class UCameraComponent;
class UDPInteractableComponent;
class UInputAction;
class UInputMappingContext;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USpotLightComponent;
class USpringArmComponent;
class UStaticMeshComponent;

/**
 * A car the player can get into and drive. Simple arcade handling with no physics set-up: it follows the ground by
 * tracing under the wheels, slides a little in turns, and bumps off walls and other cars.
 *
 * Getting in: interact at the car on foot. The player's own character is hidden and carried along; the controller
 * drives this pawn, so none of the character's buttons (attacks, wheels, sprint, lock-on) can fire. Getting out puts
 * the character back beside the door.
 *
 * Tuning is in the "Car|Handling" values. To use a real model see Tools/README_driving.txt.
 */
UCLASS(Blueprintable)
class DANNYPHANTOM_API AVehDrivableCar : public APawn
{
	GENERATED_BODY()

public:
	AVehDrivableCar();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UBoxComponent> Hull;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Cabin;

	/** Front right, front left, rear right, rear left. The pivots steer; the wheels spin. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TArray<TObjectPtr<USceneComponent>> WheelPivots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> HeadLamps;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> BrakeLamps;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<USpotLightComponent> HeadLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<USpringArmComponent> Arm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UDPInteractableComponent> Door;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UInstancedStaticMeshComponent> RouteMarks;

	// ---- Handling (cm and seconds) -------------------------------------------------
	/** Top speed in town, cm per second (1700 is about 60 km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float TopSpeed = 1700.f;

	/** Missions in which the vehicle is out for the story whatever the keys say (Dad drives it), and whose night steps it is away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car")
	TArray<FName> StoryMissions;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Windscreen;

	/** Top speed after a couple of seconds of driving straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float StraightTopSpeed = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float ReverseSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float Acceleration = 950.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float BrakePower = 2400.f;

	/** How fast it slows when neither pedal is pressed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float Drag = 320.f;

	/** Degrees per second it can turn when crawling, and at top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float SteerSlow = 95.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float SteerFast = 40.f;

	/** How quickly the car's travel lines up with where it points. Lower slides more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float Grip = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float HandbrakeGrip = 2.2f;

	/** Height of the car's middle above the road. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Handling")
	float RideHeight = 105.f;

	// ---- Rules ----------------------------------------------------------------------
	/** Name this car is saved under. Give each drivable car its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Rules")
	FName CarId = TEXT("FamilyCar");

	/** The car cannot be driven until this mission is finished (None = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Rules")
	FName RequiredMission = TEXT("M4");

	/** While this story flag is set the car cannot be driven. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car|Rules")
	FName LockFlag = TEXT("CarLocked");

	/** The car is hidden and cannot be used until this story flag is set (empty = always there). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car")
	FName AppearsWithFlag = TEXT("FamilyCarKeys");

	/** True once the story has put the car in the world. */
	bool IsInWorld() const;
	bool HasKeys() const;

	void RefreshInWorld();
	bool bShownInWorld = true;

	/** Paint for the body (a stand-in colour if left empty). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UMaterialInterface> BodyPaint;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputMappingContext> DrivingContext;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> ThrottleAction;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> BrakeAction;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> SteerAction;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> SteerLeftAction;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> SteerRightAction;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> HandbrakeAction;

	UPROPERTY(EditAnywhere, Category = "Car|Input")
	TSoftObjectPtr<UInputAction> ExitAction;

	UFUNCTION(BlueprintPure, Category = "Car")
	bool IsDriven() const { return Driver.IsValid(); }

	/** Speed along the car, cm per second (negative in reverse). */
	UFUNCTION(BlueprintPure, Category = "Car")
	float GetSpeed() const { return Speed; }

	/** True while the player is at the wheel of any car. */
	UFUNCTION(BlueprintPure, Category = "Car", meta = (WorldContext = "WorldContextObject"))
	static bool IsPlayerDriving(const UObject* WorldContextObject);

	/** Puts the car back where it was parked in the level. Does nothing while someone is driving. */
	UFUNCTION(BlueprintCallable, Category = "Car")
	void ReturnHome();

	/** How far the car is from where it was parked in the level. */
	float DistanceFromHome() const;

	/** Can it be driven right now? If not, WhyScene is the dialogue scene that says why. */
	bool IsLocked(FName& WhyScene) const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

protected:
	virtual void BeginPlay() override;

protected:
	/** For heavier vehicles: something in the way that it ploughs through instead of braking for (true: no braking). */
	virtual bool RamThrough(AActor* Other) { return false; }
	/** Something it ran into (a wall, a parked car, a traffic car). */
	virtual void OnBumped(AActor* Other, float IntoSpeed) {}

	UFUNCTION()
	void HandleDoor(AActor* Interactor);

	void BeginDrive();
	void RequestExit();
	void DoExit();
	FVector FindExitSpot(const ACharacter* Who) const;
	bool GroundAt(const FVector& Point, float& OutZ) const;
	void SnapToGround(float DeltaSeconds, bool bInstant);
	void ReadInput(float& Throttle, float& Brake, float& Steer, bool& bHandbrake) const;
	void TurnCamera(float DeltaSeconds);
	void UpdateLooks(float DeltaSeconds, float Brake, bool bHandbrake, float Steer);
	void UpdateRoute();
	void SaveSpot() const;
	void Say(FName Scene) const;

	TWeakObjectPtr<ACharacter> Driver;
	TWeakObjectPtr<ACharacter> PendingDriver;
	TArray<TWeakObjectPtr<AActor>> Riders;
	FTransform Home;
	FVector Velocity = FVector::ZeroVector;      // where it is really going (it can slide)
	float Speed = 0.f;                           // what the engine and brakes are asking for, along the car
	float Yaw = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	float StraightTime = 0.f;
	float WheelSpin = 0.f;
	float SteerLook = 0.f;
	float LookIdle = 10.f;
	float RouteTimer = 0.f;
	float SaveTimer = 0.f;
	float PromptTimer = 0.f;
	bool bWantExit = false;
	bool bHaveActions = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LampGlows;       // head, head, brake, brake
};

/** A marker at the car's parking place: if the car has been left somewhere far away, interacting here brings it back. */
UCLASS()
class DANNYPHANTOM_API AVehCarHomeSpot : public AActor
{
	GENERATED_BODY()

public:
	AVehCarHomeSpot();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Post;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UDPInteractableComponent> Call;

	/** Which car this brings back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car")
	FName CarId = TEXT("FamilyCar");

	/** The car must be at least this far from its parking place before the prompt shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Car")
	float FarEnough = 1800.f;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleCall(AActor* Interactor);

	void Refresh();
	AVehDrivableCar* FindCar() const;

	FTimerHandle RefreshTimer;
};
