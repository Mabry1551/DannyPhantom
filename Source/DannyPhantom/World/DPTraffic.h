#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPTraffic.generated.h"

class USplineComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class ADPJunction;
class ADPTrafficCar;

/**
 * One direction of travel along a street, from one junction to the next. Cars drive from the start of the spline to
 * its end (the stop line), then take one of the lanes in Next. This is the road data a drivable car or a route marker
 * can also use: Street, SpeedLimit, EndJunction and Next describe the whole network.
 */
UCLASS()
class DANNYPHANTOM_API ADPTrafficLane : public AActor
{
	GENERATED_BODY()

public:
	ADPTrafficLane();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traffic")
	TObjectPtr<USplineComponent> Spline;

	/** Cruising speed on this lane, cm per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic", meta = (ClampMin = "100"))
	float SpeedLimit = 750.f;

	/** Name of the street this lane belongs to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	FName Street;

	/** True if the street carries traffic one way only (this lane runs down its middle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	bool bOneWay = false;

	/** The junction at the end of this lane (it decides when a car may go). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	TObjectPtr<ADPJunction> EndJunction;

	/** This lane runs into a tunnel at the edge of town: cars drive on into the dark and are gone (no turning round). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	bool bEndsInTunnel = false;

	/** The lanes a car may take from the end of this one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	TArray<TObjectPtr<ADPTrafficLane>> Next;

	static TArray<TWeakObjectPtr<ADPTrafficLane>>& All();

	/** The lane a car parked at Spot (on the kerb, facing along the street) pulls out onto, and how far along it Spot is. */
	static ADPTrafficLane* FindLaneBeside(const FTransform& Spot, float& OutAlong);

	/**
	 * The shortest way by road from FromAlong on From to ToAlong on To: the lanes in order, starting with From.
	 * False if there is none. Tunnel lanes are never used on the way.
	 */
	static bool FindRoute(ADPTrafficLane* From, float FromAlong, ADPTrafficLane* To, float ToAlong, TArray<ADPTrafficLane*>& OutLanes, float MinAhead = 0.f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};

/** The surface of one stretch of street: asphalt, a pavement each side and a dashed centre line, laid along a spline. */
UCLASS()
class DANNYPHANTOM_API ADPRoad : public AActor
{
	GENERATED_BODY()

public:
	ADPRoad();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
	TObjectPtr<USplineComponent> Spline;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
	TObjectPtr<UInstancedStaticMeshComponent> Asphalt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
	TObjectPtr<UInstancedStaticMeshComponent> Pavement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
	TObjectPtr<UInstancedStaticMeshComponent> Lines;

	/** Centre line to the kerb, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	float CarriageHalf = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	float PavementWidth = 300.f;

	/** A dashed line down the middle (two-way streets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	bool bCentreLine = true;

	/** Lays the pieces again from the spline. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Road")
	void Rebuild();

protected:
	virtual void BeginPlay() override;
};

UENUM(BlueprintType)
enum class EDPJunctionControl : uint8
{
	/** A bend or a dead end: nothing to wait for. */
	Free,
	/** Stop signs: first to arrive goes first, one at a time. */
	StopSigns,
	/** Traffic lights: each approach gets a green in turn. */
	Lights
};

/** Where streets meet: the junction's surface, crossings, stop lines and its lights or stop signs, and the rule for who goes. */
UCLASS()
class DANNYPHANTOM_API ADPJunction : public AActor
{
	GENERATED_BODY()

public:
	ADPJunction();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction")
	EDPJunctionControl Control = EDPJunctionControl::Free;

	/** The lanes that end here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction")
	TArray<TObjectPtr<ADPTrafficLane>> Incoming;

	/** One for each street that meets here: the way it leads off from the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction")
	TArray<FVector> ArmDirections;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction")
	float CarriageHalf = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction")
	float PavementWidth = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction|Lights")
	float GreenTime = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction|Lights")
	float AmberTime = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junction|Lights")
	float AllRedTime = 1.2f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Junction")
	TObjectPtr<UInstancedStaticMeshComponent> Asphalt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Junction")
	TObjectPtr<UInstancedStaticMeshComponent> Pavement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Junction")
	TObjectPtr<UInstancedStaticMeshComponent> Paint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Junction")
	TObjectPtr<UInstancedStaticMeshComponent> Poles;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Junction")
	TObjectPtr<UInstancedStaticMeshComponent> Boxes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Junction")
	TObjectPtr<UInstancedStaticMeshComponent> Signs;

	/** Lays the surface, crossings, stop lines, poles and signs again. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Junction")
	void Rebuild();

	/** A car at the stop line asks to go. bStopped: it has come to a halt (stop signs need that). */
	bool RequestEntry(ADPTrafficCar* Car, ADPTrafficLane* From, bool bStopped);
	void Leave(ADPTrafficCar* Car);

	/** 0 red, 1 amber, 2 green for the lane arriving here. Junctions without lights answer 2. */
	UFUNCTION(BlueprintPure, Category = "Junction")
	int32 GetSignalFor(const ADPTrafficLane* From) const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FWaiting
	{
		TWeakObjectPtr<ADPTrafficCar> Car;
		float Time = 0.f;
	};
	void UpdateLamps();

	TArray<FWaiting> Queue;
	TArray<TWeakObjectPtr<ADPTrafficCar>> Inside;
	TWeakObjectPtr<ADPTrafficLane> InsideFrom;
	int32 Phase = 0;
	int32 Stage = 0;          // 0 green, 1 amber, 2 all red
	float StageTime = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Lamps;        // three for each incoming lane: red, amber, green

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LampGlows;
};

/** A stand-in car: a body, a cabin and four wheels. Drives the lanes, or sits parked. Solid to Danny; ghost Danny can phase through. */
UCLASS()
class DANNYPHANTOM_API ADPTrafficCar : public AActor
{
	GENERATED_BODY()

public:
	ADPTrafficCar();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traffic")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traffic")
	TObjectPtr<UStaticMeshComponent> Cabin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traffic")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	/** Parked cars never move. Place them by hand or by script. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	bool bParked = false;

	/** Which paint (0-5); -1 picks one at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic")
	int32 Paint = -1;

	void StartOn(ADPTrafficLane* Lane, float Distance);
	virtual void Tick(float DeltaSeconds) override;

	/** Belongs to a townsperson (DPTownLife): the traffic system never clears it away and it does not count as traffic. */
	bool bResident = false;

	/**
	 * A townsperson drives off from where the car is parked: pulls out onto Route[0] at StartAlong, follows the lanes in
	 * Route, and on the last one pulls in to Spot (StopAt along it) and parks there.
	 */
	void DriveRoute(const TArray<ADPTrafficLane*>& Route, float StartAlong, float StopAt, const FTransform& Spot);

	/** Parked here (moved straight there; also where it comes back to once mended). */
	void ParkAt(const FTransform& Spot);

	/** It has pulled in at the end of its route and stopped. */
	bool HasArrived() const { return bArrived; }

	/** The kerb-side door, where its driver gets in and out. */
	FVector GetKerbDoor() const;

	/** Danny's shots wreck it: takes this much off its toughness (row CarToughness in the balance table). */
	void TakeHit(float Damage, const FVector& From);

	virtual void NotifyHit(class UPrimitiveComponent* MyComp, AActor* Other, class UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

	bool IsWrecked() const { return bWrecked; }

	/** Seconds this car has been standing still (the traffic system clears away cars that are stuck). */
	float StillTime = 0.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ChooseNext();
	void BeginTurn(float Carry);
	void MakeCurve(const FVector& P0, const FVector& D0, const FVector& P3, const FVector& D3, float Reach);
	void BeginPullIn();
	void FinishPullIn();
	void TickManoeuvre(float DeltaSeconds);

	enum class EManoeuvre : uint8 { None, PullOut, PullIn };
	EManoeuvre Manoeuvre = EManoeuvre::None;
	TArray<TWeakObjectPtr<ADPTrafficLane>> Route;
	int32 RouteAt = 0;
	float StopAt = -1.f;
	float PullOutAlong = 0.f;
	FTransform ParkSpot;
	bool bArrived = false;
	FVector TurnPoint(float Distance, FVector& OutDirection) const;
	void Place();
	float GapAhead() const;

	TWeakObjectPtr<ADPTrafficLane> Lane;
	TWeakObjectPtr<ADPTrafficLane> NextLane;
	TWeakObjectPtr<ADPJunction> TurnJunction;
	float Along = 0.f;
	float Speed = 0.f;
	bool bCleared = false;          // the junction ahead has said go
	bool bTurning = false;          // on the curve through a junction
	FVector Curve[4];
	float CurveTable[17];
	float TurnLength = 0.f;
	float TurnAlong = 0.f;
	float TurnSpeed = 330.f;
	float AskTimer = 0.f;
	float LookTimer = 0.f;
	float Gap = 100000.f;
	float Swerve = 0.f;            // sideways out of the lane, toward the kerb
	float SwerveRoom = 0.f;
	float ScareLeft = 0.f;         // drivers who saw ghost Danny pull over and stop

	void Burst();
	void TickDamage(float DeltaSeconds);
	void Mend();
	float Health = -1.f;
	float MaxHealth = 0.f;
	bool bSmoking = false;
	bool bWrecked = false;
	float WreckTime = 0.f;
	float SmokeTimer = 0.f;
	FTransform BeforeBurst;
	FTransform ParkedHome;
	FRotator Tumble = FRotator::ZeroRotator;
	float HornWait = 0.f;
	bool bHonked = false;
	TArray<TPair<TWeakObjectPtr<AActor>, float>> Smoke;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInterface>> Livery;      // body and cabin paint, for mending a parked car
};

/** Keeps a handful of cars driving near the player and removes the ones left far behind. Console: DP.Traffic 0/1, DP.TrafficCars <number>. */
UCLASS()
class DANNYPHANTOM_API UDPTrafficSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPTrafficSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	TArray<TWeakObjectPtr<ADPTrafficCar>> Cars;

private:
	float Timer = 0.f;
};
