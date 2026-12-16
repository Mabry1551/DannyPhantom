#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPTownLife.generated.h"

class ADPTrafficCar;
class UAnimationAsset;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDPRoutineAct : uint8
{
	/** Walk to Location. */
	WalkTo,
	/** Walk to the door at Location, go in, stay a while, come back out facing Yaw. */
	GoInside,
	/** Walk to the car, get in, drive by the roads to Park Spot, park and get out. */
	DriveTo,
	/** Stroll about within Radius of Location, stopping now and then. */
	Wander,
	/** Stand where they are. */
	Wait
};

/** One thing a townsperson does. Their routine is a list of these, done in order and then from the top again. */
USTRUCT(BlueprintType)
struct FDPRoutineStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	EDPRoutineAct Act = EDPRoutineAct::Wait;

	/** WalkTo: where to. GoInside: the door. Wander: the middle of the area. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	FVector Location = FVector::ZeroVector;

	/** GoInside: which way they face when they come back out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	float Yaw = 0.f;

	/** DriveTo: where the car parks, on the kerb facing along the street (right-hand side). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	FTransform ParkSpot;

	/** GoInside, Wander, Wait: how long, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	float Seconds = 30.f;

	/** GoInside, Wait: stay until this time of day instead (17.0 = 5 PM). Below 0: use Seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	float UntilHour = -1.f;

	/** Wander: how far from Location they stroll (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	float Radius = 800.f;

	/** GoInside: they come back out with food in their hand (the burger place). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	bool bBuysFood = false;

	/**
	 * Where the routine picks up when the level starts or the clock is set: from this hour of the day on, the person
	 * is inside at this step's door (a GoInside step), with their car where they last parked it. Below 0: not used.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	float StartHour = -1.f;

	/** For people reading the routine (and the log). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Routine")
	FString Note;
};

/** A townsperson with a home, maybe a car, and a routine. */
USTRUCT(BlueprintType)
struct FDPResident
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	FString Name;

	/** What they look like: a townsperson Blueprint (a child of DP Citizen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	TSubclassOf<AActor> Look;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	bool bHasCar = true;

	/** Where their car is parked at the start (on the kerb by their house). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	FTransform CarHome;

	/** The car's paint (0-5); -1 picks one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	int32 CarPaint = -1;

	/** Their front door, and which way they face coming out of it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	FVector HomeDoor = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	float HomeYaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident")
	TArray<FDPRoutineStep> Steps;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident", meta = (ClampMin = "60"))
	float WalkSpeed = 140.f;
};

/**
 * The town going about its day: people come out of their houses, walk to their cars, drive by the real roads (with
 * the other traffic, waiting at lights) to the park or the burger place, park, walk about or go inside, and drive
 * home again. Teachers drive to Casper High in the morning and all leave at about 5, which jams the roads round the
 * school. Routines follow the town clock (DP.Clock). One of these in the open world (placed by the town life
 * script); it runs whether the player is near or not. Console: DP.TownLife 0/1, DP.TownLifeLog 1.
 */
UCLASS()
class DANNYPHANTOM_API ADPTownLife : public AActor
{
	GENERATED_BODY()

public:
	ADPTownLife();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town Life")
	TArray<FDPResident> Residents;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town Life")
	TObjectPtr<UAnimationAsset> WalkAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town Life")
	TObjectPtr<UAnimationAsset> IdleAnimation;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EPhase : uint8 { Begin, Walk, Inside, ComeOut, ToCar, Boarding, Driving, Alighting, Wander, Pause, Wait, Stranded };

	struct FLive
	{
		TWeakObjectPtr<AActor> Body;
		TWeakObjectPtr<ADPTrafficCar> Car;
		FTransform CarSpot;             // where the car is parked now
		int32 Step = 0;
		EPhase Phase = EPhase::Begin;
		float Timer = 0.f;
		double ExitAt = -1.0;           // inside/waiting until the town clock's daytime reaches this
		FVector RoutePos = FVector::ZeroVector;
		float Dodge = 0.f;
		FVector WanderGoal = FVector::ZeroVector;
		bool bShown = true;
		bool bWasHost = false;
		TWeakObjectPtr<UStaticMeshComponent> Food;
		TWeakObjectPtr<UAnimationAsset> Playing;
		float PauseLeft = 0.f;          // wandering: how long this look round lasts
		float Veer = 1.f;               // which side they go round things in their way
		float StuckFor = 0.f;           // seconds spent finding a way round something
		float GhostCheck = 0.f;
		float ScaredFor = 0.f;          // hurrying away from ghost Danny
		double NextSay = 0.0;
	};

	void SpawnPeople();
	void CatchUpToClock(bool bAtStart);
	void UpdateOne(int32 Index, float DeltaSeconds, bool bHideAll);
	void StartStep(int32 Index);
	void FinishStep(int32 Index);
	bool WalkToward(int32 Index, const FVector& Goal, float DeltaSeconds);
	void Show(int32 Index, bool bShow, bool bHideAll);
	void PutBodyAt(int32 Index, const FVector& Where, float Yaw);
	void PlayAnim(int32 Index, bool bMoving);
	bool StartDrive(int32 Index);
	void SetFood(int32 Index, bool bOn);
	void Strand(int32 Index);
	void ReactToGhost(int32 Index);
	FTransform LastParkBefore(int32 Index, int32 Step) const;
	bool SeenByPlayer(const FVector& Where) const;
	double WaitUntil(float Hour) const;
	static double DaytimeNow(const UObject* Context);

	TArray<FLive> Live;
	int32 SeenJump = -1;
	bool bStarted = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Spawned;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> FoodMesh;
};
