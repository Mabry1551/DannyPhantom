#include "World/DPTraffic.h"

#include "Powers/DPOvershadowSubsystem.h"
#include "UObject/UnrealType.h"
#include "Reputation/DPReputationGlue.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/DPBusStop.h"
#include "Vehicles/VehDrivableCar.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Audio/SndGameSound.h"
#include "Combat/DPCombatSubsystem.h"
#include "Combat/DPBalanceTypes.h"
#include "World/DPCitizens.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Character.h"

static TAutoConsoleVariable<int32> CVarDPTraffic(TEXT("DP.Traffic"), 1, TEXT("1: cars drive the roads near the player. 0: none."));
static TAutoConsoleVariable<int32> CVarDPTrafficCars(TEXT("DP.TrafficCars"), 12, TEXT("How many cars may be driving at once."));

namespace
{
	const float SpawnNear = 4200.f;            // never pop in closer than this
	const float SpawnInViewBeyond = 8500.f;    // where the player is looking, only this far off
	const float SpawnFar = 11500.f;
	const float RemoveBeyond = 15000.f;
}

// ---- lane ----------------------------------------------------------------------------------------------------

ADPTrafficLane::ADPTrafficLane()
{
	PrimaryActorTick.bCanEverTick = false;
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
}

TArray<TWeakObjectPtr<ADPTrafficLane>>& ADPTrafficLane::All()
{
	static TArray<TWeakObjectPtr<ADPTrafficLane>> Lanes;
	return Lanes;
}

void ADPTrafficLane::BeginPlay()
{
	Super::BeginPlay();
	All().AddUnique(this);
}

void ADPTrafficLane::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	All().Remove(this);
	Super::EndPlay(EndPlayReason);
}

ADPTrafficLane* ADPTrafficLane::FindLaneBeside(const FTransform& Spot, float& OutAlong)
{
	const FVector Where = Spot.GetLocation();
	const FVector Facing = Spot.GetRotation().GetForwardVector().GetSafeNormal2D();
	ADPTrafficLane* Best = nullptr;
	float BestDist = 900.f;           // the kerb is a few metres from the lane, never more
	OutAlong = 0.f;
	for (const TWeakObjectPtr<ADPTrafficLane>& Weak : All())
	{
		ADPTrafficLane* L = Weak.Get();
		if (!L || !L->Spline)
		{
			continue;
		}
		const float Key = L->Spline->FindInputKeyClosestToWorldLocation(Where);
		const FVector P = L->Spline->GetLocationAtSplineInputKey(Key, ESplineCoordinateSpace::World);
		const FVector D = L->Spline->GetDirectionAtSplineInputKey(Key, ESplineCoordinateSpace::World).GetSafeNormal2D();
		const float Dist = FVector::Dist2D(P, Where);
		if (Dist < BestDist && FVector::DotProduct(D, Facing) > 0.7f)        // the lane on the car's own side of the street
		{
			Best = L;
			BestDist = Dist;
			OutAlong = L->Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
		}
	}
	return Best;
}

bool ADPTrafficLane::FindRoute(ADPTrafficLane* From, float FromAlong, ADPTrafficLane* To, float ToAlong, TArray<ADPTrafficLane*>& OutLanes, float MinAhead)
{
	OutLanes.Reset();
	if (!From || !To)
	{
		return false;
	}
	if (From == To && ToAlong > FromAlong + MinAhead)
	{
		OutLanes.Add(From);           // further along the same lane (otherwise: round the block and back to it)
		return true;
	}
	// shortest way round the lanes (a node is "at the end of this lane"); arriving on To costs only the part up to ToAlong
	TMap<ADPTrafficLane*, float> Cost;
	TMap<ADPTrafficLane*, ADPTrafficLane*> Prev;
	TSet<ADPTrafficLane*> Done;
	TArray<ADPTrafficLane*> Open;
	Cost.Add(From, From->Spline->GetSplineLength() - FromAlong);
	Open.Add(From);
	float BestGoal = TNumericLimits<float>::Max();
	ADPTrafficLane* GoalPrev = nullptr;
	while (Open.Num() > 0)
	{
		int32 Pick = 0;
		for (int32 i = 1; i < Open.Num(); ++i) { if (Cost[Open[i]] < Cost[Open[Pick]]) { Pick = i; } }
		ADPTrafficLane* U = Open[Pick];
		Open.RemoveAtSwap(Pick);
		if (Done.Contains(U))
		{
			continue;
		}
		Done.Add(U);
		const float CU = Cost[U];
		if (CU >= BestGoal)
		{
			break;
		}
		for (ADPTrafficLane* N : U->Next)
		{
			if (!N || !N->Spline)
			{
				continue;
			}
			if (N == To && CU + ToAlong < BestGoal)
			{
				BestGoal = CU + ToAlong;
				GoalPrev = U;
			}
			if (N->bEndsInTunnel || Done.Contains(N))
			{
				continue;
			}
			const float CN = CU + N->Spline->GetSplineLength();
			const float* Known = Cost.Find(N);
			if (!Known || CN < *Known)
			{
				Cost.Add(N, CN);
				Prev.Add(N, U);
				Open.Add(N);
			}
		}
	}
	if (!GoalPrev)
	{
		return false;
	}
	TArray<ADPTrafficLane*> Back;
	for (ADPTrafficLane* L = GoalPrev; L; L = (L == From) ? nullptr : Prev.FindRef(L))
	{
		Back.Add(L);
		if (Back.Num() > 256)
		{
			return false;
		}
	}
	if (Back.Num() == 0 || Back.Last() != From)
	{
		return false;
	}
	for (int32 i = Back.Num() - 1; i >= 0; --i)
	{
		OutLanes.Add(Back[i]);
	}
	OutLanes.Add(To);
	return true;
}

// ---- car -----------------------------------------------------------------------------------------------------

ADPTrafficCar::ADPTrafficCar()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(Cube.Object);
	Body->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Body->SetRelativeScale3D(FVector(4.2f, 1.8f, 0.7f));
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetNotifyRigidBodyCollision(true);

	Cabin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabin"));
	Cabin->SetupAttachment(RootComponent);
	Cabin->SetStaticMesh(Cube.Object);
	Cabin->SetRelativeLocation(FVector(-25.f, 0.f, 137.f));
	Cabin->SetRelativeScale3D(FVector(2.2f, 1.62f, 0.6f));
	Cabin->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Cabin->SetNotifyRigidBodyCollision(true);

	const FVector Spots[4] = { FVector(130.f, 92.f, 32.f), FVector(130.f, -92.f, 32.f), FVector(-130.f, 92.f, 32.f), FVector(-130.f, -92.f, 32.f) };
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), i));
		Wheel->SetupAttachment(RootComponent);
		Wheel->SetStaticMesh(Cylinder.Object);
		Wheel->SetRelativeLocation(Spots[i]);
		Wheel->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
		Wheel->SetRelativeScale3D(FVector(0.64f, 0.64f, 0.22f));
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels.Add(Wheel);
	}
}

void ADPTrafficCar::BeginPlay()
{
	Super::BeginPlay();
	static const TCHAR* Paints[6] = { TEXT("Curtain"), TEXT("Yellow"), TEXT("White"), TEXT("Green"), TEXT("Metal"), TEXT("Chalkboard") };
	const int32 Pick = (Paint >= 0 && Paint < 6) ? Paint : FMath::RandRange(0, 5);
	auto Load = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/Placeholder/MI_PH_%s.MI_PH_%s"), Name, Name)); };
	if (UMaterialInterface* M = Load(Paints[Pick])) { Body->SetMaterial(0, M); }
	if (UMaterialInterface* M = Load(TEXT("Glass"))) { Cabin->SetMaterial(0, M); }
	if (UMaterialInterface* M = Load(TEXT("Asphalt"))) { for (UStaticMeshComponent* W : Wheels) { if (W) { W->SetMaterial(0, M); } } }
	Livery = { Body->GetMaterial(0), Cabin->GetMaterial(0) };
	ParkedHome = GetActorTransform();
	if (bParked)
	{
		SetActorTickEnabled(false);
	}
}

void ADPTrafficCar::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ADPJunction* J = TurnJunction.Get()) { J->Leave(this); }
	if (ADPTrafficLane* L = Lane.Get()) { if (L->EndJunction) { L->EndJunction->Leave(this); } }
	for (const TPair<TWeakObjectPtr<AActor>, float>& Puff : Smoke) { if (Puff.Key.IsValid()) { Puff.Key->Destroy(); } }
	Super::EndPlay(EndPlayReason);
}

void ADPTrafficCar::StartOn(ADPTrafficLane* InLane, float Distance)
{
	Lane = InLane;
	NextLane = nullptr;
	TurnJunction = nullptr;
	Along = Distance;
	Speed = InLane ? InLane->SpeedLimit * 0.6f : 0.f;
	bTurning = false;
	bCleared = false;
	Place();
}

// Which way at the end of this lane: one of the ways on the lane lists, chosen at random.
void ADPTrafficCar::ChooseNext()
{
	ADPTrafficLane* L = Lane.Get();
	NextLane = nullptr;
	if (!L)
	{
		return;
	}
	if (L->bEndsInTunnel)
	{
		TurnSpeed = L->SpeedLimit;       // no turn ahead: on into the tunnel at full speed
		return;
	}
	auto SpeedForTurn = [this, L](const ADPTrafficLane* N)
	{
		const FVector A = L->Spline->GetDirectionAtDistanceAlongSpline(L->Spline->GetSplineLength(), ESplineCoordinateSpace::World);
		const FVector B = N->Spline->GetDirectionAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::World);
		const float Dot = FVector::DotProduct(A.GetSafeNormal2D(), B.GetSafeNormal2D());
		TurnSpeed = Dot > 0.9f ? FMath::Min(L->SpeedLimit, 620.f) : (Dot < -0.5f ? 170.f : 320.f);     // straight on, U-turn, or a corner
	};
	if (Route.Num() > 0)
	{
		// a townsperson going somewhere: the next lane of their way
		NextLane = Route.IsValidIndex(RouteAt + 1) ? Route[RouteAt + 1].Get() : nullptr;
		if (const ADPTrafficLane* N = NextLane.Get()) { SpeedForTurn(N); }
		return;
	}
	TArray<ADPTrafficLane*> Ways;
	for (ADPTrafficLane* N : L->Next) { if (N) { Ways.Add(N); } }
	if (Ways.Num() == 0)
	{
		// an older map with no junction data: any lane that begins near where this one ends
		const FVector End = L->Spline->GetLocationAtDistanceAlongSpline(L->Spline->GetSplineLength(), ESplineCoordinateSpace::World);
		for (const TWeakObjectPtr<ADPTrafficLane>& Weak : ADPTrafficLane::All())
		{
			ADPTrafficLane* O = Weak.Get();
			if (O && O != L && FVector::Dist2D(O->Spline->GetLocationAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::World), End) < 3200.f) { Ways.Add(O); }
		}
	}
	if (Ways.Num() > 0)
	{
		NextLane = Ways[FMath::RandRange(0, Ways.Num() - 1)];
		SpeedForTurn(NextLane.Get());
	}
}

// The curve through the junction: leaves the old lane along its line and joins the new one along its line.
void ADPTrafficCar::BeginTurn(float Carry)
{
	ADPTrafficLane* L = Lane.Get();
	ADPTrafficLane* N = NextLane.Get();
	if (!L || !N)
	{
		return;
	}
	const float Length = L->Spline->GetSplineLength();
	const FVector P0 = L->Spline->GetLocationAtDistanceAlongSpline(Length, ESplineCoordinateSpace::World);
	const FVector D0 = L->Spline->GetDirectionAtDistanceAlongSpline(Length, ESplineCoordinateSpace::World);
	const FVector P3 = N->Spline->GetLocationAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::World);
	const FVector D3 = N->Spline->GetDirectionAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::World);
	const float Span = FVector::Dist(P0, P3);
	const float Dot = FVector::DotProduct(D0, D3);
	const float Reach = Dot > 0.9f ? Span / 3.f : (Dot < -0.5f ? FMath::Max(Span * 0.45f, 700.f) : Span * 0.55f);
	MakeCurve(P0, D0, P3, D3, Reach);
	TurnAlong = Carry;
	TurnJunction = L->EndJunction;
	bTurning = true;
}

void ADPTrafficCar::MakeCurve(const FVector& P0, const FVector& D0, const FVector& P3, const FVector& D3, float Reach)
{
	Curve[0] = P0;
	Curve[1] = P0 + D0 * Reach;
	Curve[2] = P3 - D3 * Reach;
	Curve[3] = P3;
	// a table of distance against the curve's own parameter, so the car moves at an even pace round it
	CurveTable[0] = 0.f;
	FVector Prev = P0;
	for (int32 i = 1; i <= 16; ++i)
	{
		const float T = i / 16.f, U = 1.f - T;
		const FVector P = Curve[0] * (U * U * U) + Curve[1] * (3.f * U * U * T) + Curve[2] * (3.f * U * T * T) + Curve[3] * (T * T * T);
		CurveTable[i] = CurveTable[i - 1] + FVector::Dist(Prev, P);
		Prev = P;
	}
	TurnLength = FMath::Max(CurveTable[16], 1.f);
}

// ---- townspeople driving somewhere and parking (DPTownLife) ----

FVector ADPTrafficCar::GetKerbDoor() const
{
	return GetActorLocation() + GetActorRightVector() * 150.f;       // parked on the right, the kerb is on the right
}

void ADPTrafficCar::ParkAt(const FTransform& Spot)
{
	if (ADPJunction* J = TurnJunction.Get()) { J->Leave(this); }
	if (ADPTrafficLane* L = Lane.Get()) { if (L->EndJunction) { L->EndJunction->Leave(this); } }
	Manoeuvre = EManoeuvre::None;
	bTurning = false;
	bCleared = false;
	Route.Reset();
	Lane = nullptr;
	NextLane = nullptr;
	TurnJunction = nullptr;
	Speed = 0.f;
	StillTime = 0.f;
	bParked = true;
	bArrived = true;
	SetActorTransform(Spot);
	ParkedHome = Spot;
	if (UDPTrafficSubsystem* Traffic = GetWorld()->GetSubsystem<UDPTrafficSubsystem>()) { Traffic->Cars.Remove(this); }
	if (!bSmoking && !bWrecked) { SetActorTickEnabled(false); }
}

void ADPTrafficCar::DriveRoute(const TArray<ADPTrafficLane*>& InRoute, float StartAlong, float InStopAt, const FTransform& Spot)
{
	if (InRoute.Num() == 0 || !InRoute[0] || !InRoute[0]->Spline || bWrecked)
	{
		return;
	}
	Route.Reset();
	for (ADPTrafficLane* L : InRoute) { Route.Add(L); }
	RouteAt = 0;
	StopAt = InStopAt;
	ParkSpot = Spot;
	bArrived = false;
	bParked = false;
	Lane = InRoute[0];
	NextLane = nullptr;
	TurnJunction = nullptr;
	bTurning = false;
	bCleared = false;
	PullOutAlong = StartAlong;
	Along = StartAlong;
	Speed = 0.f;
	StillTime = 0.f;
	const USplineComponent* S = InRoute[0]->Spline;
	const FVector P3 = S->GetLocationAtDistanceAlongSpline(StartAlong, ESplineCoordinateSpace::World);
	const FVector D3 = S->GetDirectionAtDistanceAlongSpline(StartAlong, ESplineCoordinateSpace::World);
	MakeCurve(GetActorLocation(), GetActorForwardVector(), P3, D3, FVector::Dist(GetActorLocation(), P3) * 0.45f);
	TurnAlong = 0.f;
	Manoeuvre = EManoeuvre::PullOut;
	SetActorTickEnabled(true);
	if (UDPTrafficSubsystem* Traffic = GetWorld()->GetSubsystem<UDPTrafficSubsystem>()) { Traffic->Cars.AddUnique(this); }
}

void ADPTrafficCar::BeginPullIn()
{
	const ADPTrafficLane* L = Lane.Get();
	if (!L)
	{
		return;
	}
	const FVector P0 = L->Spline->GetLocationAtDistanceAlongSpline(Along, ESplineCoordinateSpace::World);
	const FVector D0 = L->Spline->GetDirectionAtDistanceAlongSpline(Along, ESplineCoordinateSpace::World);
	const FVector P3 = ParkSpot.GetLocation();
	MakeCurve(P0, D0, P3, ParkSpot.GetRotation().GetForwardVector(), FVector::Dist(P0, P3) * 0.45f);
	TurnAlong = 0.f;
	Manoeuvre = EManoeuvre::PullIn;
}

void ADPTrafficCar::FinishPullIn()
{
	ParkAt(ParkSpot);
}

// Pulling out from the kerb onto the lane, or in from the lane to the kerb: slowly, along a short curve.
void ADPTrafficCar::TickManoeuvre(float DeltaSeconds)
{
	LookTimer -= DeltaSeconds;
	if (LookTimer <= 0.f)
	{
		LookTimer = 0.1f;
		Gap = GapAhead();
	}
	float Limit = 260.f;
	if (Manoeuvre == EManoeuvre::PullIn)
	{
		Limit = FMath::Min(Limit, 40.f + FMath::Sqrt(2.f * 300.f * FMath::Max(TurnLength - TurnAlong, 0.f)));
	}
	Limit = FMath::Min(Limit, FMath::Sqrt(2.f * 480.f * FMath::Max(Gap - 160.f, 0.f)));
	Speed = Speed < Limit ? FMath::Min(Limit, Speed + 330.f * DeltaSeconds) : FMath::Max(Limit, Speed - 950.f * DeltaSeconds);
	StillTime = Speed < 5.f ? StillTime + DeltaSeconds : 0.f;
	TurnAlong += Speed * DeltaSeconds;
	if (TurnAlong >= TurnLength)
	{
		if (Manoeuvre == EManoeuvre::PullIn)
		{
			FinishPullIn();
			return;
		}
		Manoeuvre = EManoeuvre::None;              // out on the lane now
		Along = PullOutAlong + (TurnAlong - TurnLength);
		bCleared = false;
	}
	Place();
}

FVector ADPTrafficCar::TurnPoint(float Distance, FVector& OutDirection) const
{
	Distance = FMath::Clamp(Distance, 0.f, TurnLength);
	int32 i = 0;
	while (i < 15 && CurveTable[i + 1] < Distance) { ++i; }
	const float Piece = FMath::Max(CurveTable[i + 1] - CurveTable[i], 0.01f);
	const float T = (i + (Distance - CurveTable[i]) / Piece) / 16.f, U = 1.f - T;
	OutDirection = ((Curve[1] - Curve[0]) * (3.f * U * U) + (Curve[2] - Curve[1]) * (6.f * U * T) + (Curve[3] - Curve[2]) * (3.f * T * T)).GetSafeNormal();
	return Curve[0] * (U * U * U) + Curve[1] * (3.f * U * U * T) + Curve[2] * (3.f * U * T * T) + Curve[3] * (T * T * T);
}

void ADPTrafficCar::Place()
{
	FVector Dir = GetActorForwardVector();
	FVector Pos = GetActorLocation();
	if (bTurning || Manoeuvre != EManoeuvre::None)
	{
		Pos = TurnPoint(TurnAlong, Dir);
	}
	else if (const ADPTrafficLane* L = Lane.Get())
	{
		Pos = L->Spline->GetLocationAtDistanceAlongSpline(Along, ESplineCoordinateSpace::World);
		Dir = L->Spline->GetDirectionAtDistanceAlongSpline(Along, ESplineCoordinateSpace::World);
	}
	if (!Dir.IsNearlyZero())
	{
		Pos += FVector(-Dir.Y, Dir.X, 0.f).GetSafeNormal() * Swerve;      // pulled over toward the kerb
		SetActorLocationAndRotation(Pos, Dir.Rotation(), false, nullptr, ETeleportType::None);
	}
}

// How far the way ahead is clear: other cars, a bus at a stop, and anyone standing in the road.
float ADPTrafficCar::GapAhead() const
{
	float Best = 100000.f;
	const FVector Loc = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();
	const float Look = bTurning ? 650.f : 1500.f;
	if (const UDPTrafficSubsystem* Traffic = GetWorld()->GetSubsystem<UDPTrafficSubsystem>())
	{
		for (const TWeakObjectPtr<ADPTrafficCar>& Weak : Traffic->Cars)
		{
			const ADPTrafficCar* Other = Weak.Get();
			if (!Other || Other == this)
			{
				continue;
			}
			const FVector To = Other->GetActorLocation() - Loc;
			const float Front = FVector::DotProduct(To, Fwd);
			if (Front > 0.f && Front < Look && FMath::Abs(FVector::CrossProduct(To, Fwd).Z) < 190.f)
			{
				Best = FMath::Min(Best, Front - 430.f);
			}
		}
	}
	// a bus pulling in or out at a stop ahead: wait behind it
	for (TActorIterator<ADPBusStop> It(GetWorld()); It; ++It)
	{
		if (It->IsBusComing())
		{
			const FVector To = It->GetActorLocation() - Loc;
			const float Front = FVector::DotProduct(To, Fwd);
			if (Front > -300.f && Front < 2600.f && FMath::Abs(FVector::CrossProduct(To, Fwd).Z) < 1000.f)
			{
				Best = FMath::Min(Best, FMath::Max(Front - 1300.f, 0.f));
			}
		}
	}
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPTraffic), false, this);
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FBoolProperty* Invisible = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isInvisible?"));
		if (Invisible && Invisible->GetPropertyValue_InContainer(Player)) { Query.AddIgnoredActor(Player); }      // nobody can see him to stop for him
	}
	// a drivable car left at the kerb is beside the lane, not in it: do not queue behind it
	for (TActorIterator<AVehDrivableCar> It(GetWorld()); It; ++It)
	{
		if (!It->IsDriven() && FMath::Abs(FVector::CrossProduct(It->GetActorLocation() - Loc, Fwd).Z) > 170.f) { Query.AddIgnoredActor(*It); }
	}
	const FVector From = Loc + Fwd * 250.f + FVector(0.f, 0.f, 95.f);
	if (GetWorld()->SweepSingleByObjectType(Hit, From, From + Fwd * (bTurning ? 450.f : 850.f), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(105.f), Query))
	{
		Best = FMath::Min(Best, Hit.Distance);
	}
	return Best;
}

void ADPTrafficCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bSmoking || bWrecked)
	{
		TickDamage(DeltaSeconds);
	}
	if (bWrecked)
	{
		return;
	}
	ADPTrafficLane* L = Lane.Get();
	if (bParked || !L || DeltaSeconds <= 0.f)
	{
		return;
	}
	if (Manoeuvre != EManoeuvre::None)
	{
		TickManoeuvre(DeltaSeconds);
		return;
	}
	const float Accel = 330.f, Brake = 950.f;
	const float Length = L->Spline->GetSplineLength();
	float Limit = L->SpeedLimit;
	// a townsperson's last lane: they pull in to the kerb at their stop, well before the junction
	const bool bLastLeg = Route.Num() > 0 && RouteAt >= Route.Num() - 1 && StopAt >= 0.f;
	const float PullFrom = StopAt - 700.f;       // (short enough to clear a car parked in the next space back)
	if (bTurning)
	{
		Limit = TurnSpeed;
	}
	else if (bLastLeg)
	{
		Limit = FMath::Min(Limit, FMath::Sqrt(FMath::Square(260.f) + 2.f * 420.f * FMath::Max(PullFrom - Along, 0.f)));
		bCleared = true;
	}
	else
	{
		const float Left = FMath::Max(Length - Along, 0.f);
		if (Left < 2200.f && !NextLane.IsValid())
		{
			ChooseNext();
		}
		if (L->bEndsInTunnel)
		{
			bCleared = true;            // nothing to wait for at the end of a tunnel lane
		}
		// ease down to the pace of the turn ahead
		Limit = FMath::Min(Limit, FMath::Sqrt(FMath::Square(TurnSpeed) + 2.f * 420.f * Left));
		if (!bCleared)
		{
			AskTimer -= DeltaSeconds;
			if (AskTimer <= 0.f && Left < Speed * Speed / (2.f * 520.f) + 380.f)
			{
				AskTimer = 0.2f;
				ADPJunction* J = L->EndJunction;
				if (NextLane.IsValid() && (!J || J->RequestEntry(this, L, Speed < 45.f)))
				{
					bCleared = true;
				}
			}
			if (!bCleared)
			{
				Limit = FMath::Min(Limit, FMath::Sqrt(2.f * 520.f * FMath::Max(Left - 12.f, 0.f)));      // come to rest at the stop line
			}
		}
	}
	LookTimer -= DeltaSeconds;
	if (LookTimer <= 0.f)
	{
		LookTimer = 0.1f;
		Gap = GapAhead();
		// ghost Danny close by, where the town still fears him: the driver swerves off onto the kerb
		const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		const FBoolProperty* GhostProp = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?")) : nullptr;
		const FBoolProperty* InvisibleProp = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isInvisible?")) : nullptr;
		const bool bInvisible = InvisibleProp && InvisibleProp->GetPropertyValue_InContainer(Player);
		// stuck behind Danny standing in the road: a toot of the horn
		if (Player)
		{
			const FVector ToP = Player->GetActorLocation() - GetActorLocation();
			const float Front = FVector::DotProduct(ToP, GetActorForwardVector());
			const bool bBlocked = !bInvisible && Gap < 600.f && Speed < 40.f && Front > 0.f && Front < 900.f && FMath::Abs(FVector::CrossProduct(ToP, GetActorForwardVector()).Z) < 220.f;
			HornWait = bBlocked ? HornWait + 0.1f : 0.f;
			if (!bBlocked) { bHonked = false; }
			else if (HornWait > 1.5f && !bHonked) { bHonked = true; UGameSoundLibrary::PlayGameSound(this, TEXT("CarHorn"), GetActorLocation(), true); }
		}
		if (!bTurning && !bInvisible && GhostProp && GhostProp->GetPropertyValue_InContainer(Player) && !UDPOvershadowSubsystem::IsOvershadowing(this)
			&& FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation()) < FMath::Square(1800.f)
			&& FVector::DotProduct((Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), GetActorForwardVector()) > -0.3f
			&& UDPReputationGlue::FearedAt(this, Player->GetActorLocation()))      // drivers who like him carry on past
		{
			if (ScareLeft <= 0.f)
			{
				// how far it can pull over before something solid (a wall, a fence, a house)
				FHitResult Side;
				FCollisionQueryParams SideParams(SCENE_QUERY_STAT(DPTrafficSwerve), false, this);
				const FVector From = GetActorLocation() + FVector(0.f, 0.f, 60.f);
				SwerveRoom = GetWorld()->LineTraceSingleByChannel(Side, From, From + GetActorRightVector() * 600.f, ECC_WorldStatic, SideParams) ? FMath::Max(Side.Distance - 180.f, 0.f) : 420.f;
				SwerveRoom = FMath::Min(SwerveRoom, 420.f);
			}
			ScareLeft = FMath::Max(ScareLeft, 5.f);
		}
	}
	ScareLeft = FMath::Max(0.f, ScareLeft - DeltaSeconds);
	Swerve = FMath::FInterpTo(Swerve, ScareLeft > 0.f ? SwerveRoom : 0.f, DeltaSeconds, 2.5f);
	if (ScareLeft > 0.f)
	{
		Limit = 0.f;                                    // brake to a stop on the kerb
	}
	else if (Swerve > 40.f)
	{
		Limit = FMath::Min(Limit, 150.f);               // ease back into the lane
	}
	Limit = FMath::Min(Limit, FMath::Sqrt(2.f * 480.f * FMath::Max(Gap - 160.f, 0.f)));
	Speed = Speed < Limit ? FMath::Min(Limit, Speed + Accel * DeltaSeconds) : FMath::Max(Limit, Speed - Brake * DeltaSeconds);
	StillTime = Speed < 5.f ? StillTime + DeltaSeconds : 0.f;

	const float Move = Speed * DeltaSeconds;
	if (bTurning)
	{
		TurnAlong += Move;
		if (TurnAlong >= TurnLength)
		{
			if (ADPJunction* J = TurnJunction.Get()) { J->Leave(this); }
			ADPTrafficLane* N = NextLane.Get();
			const float Carry = TurnAlong - TurnLength;
			bTurning = false;
			bCleared = false;
			NextLane = nullptr;
			TurnJunction = nullptr;
			if (!N)
			{
				Destroy();
				return;
			}
			Lane = N;
			Along = Carry;
			if (Route.Num() > 0) { ++RouteAt; }
		}
	}
	else
	{
		Along += Move;
		if (bLastLeg && Along >= PullFrom)
		{
			BeginPullIn();
			Place();
			return;
		}
		if (Along >= Length)
		{
			if (L->bEndsInTunnel)
			{
				Destroy();                // gone into the dark of the tunnel; the traffic system sends out another car
				return;
			}
			if (bCleared && NextLane.IsValid())
			{
				BeginTurn(Along - Length);
			}
			else
			{
				Along = Length;
				Speed = 0.f;
			}
		}
	}
	Place();
}

// ---- road surface --------------------------------------------------------------------------------------------

namespace
{
	UInstancedStaticMeshComponent* MakePieces(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh, const TCHAR* Material, bool bSolid)
	{
		UInstancedStaticMeshComponent* C = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Static);
		C->SetCastShadow(false);
		C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		ConstructorHelpers::FObjectFinder<UMaterialInterface> Found(*FString::Printf(TEXT("/Game/Materials/Placeholder/MI_PH_%s.MI_PH_%s"), Material, Material));
		if (Found.Succeeded()) { C->SetMaterial(0, Found.Object); }
		return C;
	}
}

ADPRoad::ADPRoad()
{
	PrimaryActorTick.bCanEverTick = false;
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
	Spline->SetMobility(EComponentMobility::Static);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Asphalt = MakePieces(this, TEXT("Asphalt"), Spline, Cube.Object, TEXT("Asphalt"), true);
	Pavement = MakePieces(this, TEXT("Pavement"), Spline, Cube.Object, TEXT("Concrete"), true);
	Lines = MakePieces(this, TEXT("Lines"), Spline, Cube.Object, TEXT("Yellow"), false);
}

void ADPRoad::BeginPlay()
{
	Super::BeginPlay();
	if (Asphalt->GetInstanceCount() == 0)
	{
		Rebuild();
	}
}

void ADPRoad::Rebuild()
{
	Asphalt->ClearInstances();
	Pavement->ClearInstances();
	Lines->ClearInstances();
	const float Length = Spline->GetSplineLength();
	if (Length < 10.f)
	{
		return;
	}
	const int32 Count = FMath::Max(1, FMath::CeilToInt(Length / 400.f));
	const float Step = Length / Count;
	for (int32 i = 0; i < Count; ++i)
	{
		const float Mid = (i + 0.5f) * Step;
		const FVector P = Spline->GetLocationAtDistanceAlongSpline(Mid, ESplineCoordinateSpace::World);
		FRotator R = Spline->GetRotationAtDistanceAlongSpline(Mid, ESplineCoordinateSpace::World);
		R.Roll = 0.f;
		const FVector Right = FRotationMatrix(R).GetScaledAxis(EAxis::Y);
		Asphalt->AddInstance(FTransform(R, P, FVector((Step + 2.f) / 100.f, CarriageHalf * 2.f / 100.f, 0.06f)), true);
		for (const float Side : { -1.f, 1.f })
		{
			Pavement->AddInstance(FTransform(R, P + Right * Side * (CarriageHalf + PavementWidth * 0.5f) + FVector(0.f, 0.f, 6.f), FVector((Step + 2.f) / 100.f, PavementWidth / 100.f, 0.24f)), true);
		}
	}
	if (bCentreLine)
	{
		for (float D = 450.f; D < Length - 300.f; D += 900.f)
		{
			const FVector P = Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			FRotator R = Spline->GetRotationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			R.Roll = 0.f;
			Lines->AddInstance(FTransform(R, P + FVector(0.f, 0.f, 3.6f), FVector(3.f, 0.15f, 0.01f)), true);
		}
	}
}

// ---- junction ------------------------------------------------------------------------------------------------

ADPJunction::ADPJunction()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Asphalt = MakePieces(this, TEXT("Asphalt"), RootComponent, Cube.Object, TEXT("Asphalt"), true);
	Pavement = MakePieces(this, TEXT("Pavement"), RootComponent, Cube.Object, TEXT("Concrete"), true);
	Paint = MakePieces(this, TEXT("Paint"), RootComponent, Cube.Object, TEXT("White"), false);
	Poles = MakePieces(this, TEXT("Poles"), RootComponent, Cylinder.Object, TEXT("Metal"), true);
	Boxes = MakePieces(this, TEXT("Boxes"), RootComponent, Cube.Object, TEXT("Chalkboard"), false);
	Signs = MakePieces(this, TEXT("Signs"), RootComponent, Cube.Object, TEXT("Curtain"), false);
}

void ADPJunction::Rebuild()
{
	for (UInstancedStaticMeshComponent* C : { Asphalt.Get(), Pavement.Get(), Paint.Get(), Poles.Get(), Boxes.Get(), Signs.Get() }) { C->ClearInstances(); }
	const FVector C = GetActorLocation();
	const float P = CarriageHalf, W = PavementWidth, Out = P + W;
	Asphalt->AddInstance(FTransform(FRotator::ZeroRotator, C, FVector(P * 2.f / 100.f, P * 2.f / 100.f, 0.06f)), true);
	const FVector Sides[4] = { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0) };
	for (const FVector& D : Sides)
	{
		bool bArm = false;
		for (const FVector& A : ArmDirections) { if (FVector::DotProduct(A.GetSafeNormal2D(), D) > 0.7f) { bArm = true; } }
		const bool bAlongX = FMath::Abs(D.X) > 0.5f;
		const FVector Mid = C + D * (P + W * 0.5f);
		const FVector Across(-D.Y, D.X, 0.f);
		if (bArm)
		{
			// the street carries on: asphalt, with a striped crossing over it
			Asphalt->AddInstance(FTransform(FRotator::ZeroRotator, Mid, bAlongX ? FVector(W / 100.f, P * 2.f / 100.f, 0.06f) : FVector(P * 2.f / 100.f, W / 100.f, 0.06f)), true);
			for (float Off = -P + 60.f; Off < P - 20.f; Off += 110.f)
			{
				Paint->AddInstance(FTransform(FRotator::ZeroRotator, Mid + Across * Off + FVector(0.f, 0.f, 3.6f), bAlongX ? FVector((W - 50.f) / 100.f, 0.5f, 0.01f) : FVector(0.5f, (W - 50.f) / 100.f, 0.01f)), true);
			}
		}
		else
		{
			// no street this side: the pavement runs across
			Pavement->AddInstance(FTransform(FRotator::ZeroRotator, Mid + FVector(0.f, 0.f, 6.f), bAlongX ? FVector(W / 100.f, P * 2.f / 100.f, 0.24f) : FVector(P * 2.f / 100.f, W / 100.f, 0.24f)), true);
		}
	}
	for (const float SX : { -1.f, 1.f })
	{
		for (const float SY : { -1.f, 1.f })
		{
			Pavement->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(SX * (P + W * 0.5f), SY * (P + W * 0.5f), 6.f), FVector(W / 100.f, W / 100.f, 0.24f)), true);
		}
	}
	// a stop line for every lane that arrives, with its light or stop sign on the driver's right
	for (const ADPTrafficLane* Lane : Incoming)
	{
		if (!Lane || Control == EDPJunctionControl::Free)
		{
			continue;
		}
		const FVector D = Lane->Spline->GetDirectionAtDistanceAlongSpline(Lane->Spline->GetSplineLength(), ESplineCoordinateSpace::World).GetSafeNormal2D();
		const FVector R(-D.Y, D.X, 0.f);
		const bool bAlongX = FMath::Abs(D.X) > 0.5f;
		const FVector Base = C - D * Out;
		const float LineAcross = Lane->bOneWay ? P * 2.f - 40.f : P - 20.f;
		Paint->AddInstance(FTransform(FRotator::ZeroRotator, Base - D * 45.f + R * (Lane->bOneWay ? 0.f : P * 0.5f) + FVector(0.f, 0.f, 3.6f), bAlongX ? FVector(0.4f, LineAcross / 100.f, 0.01f) : FVector(LineAcross / 100.f, 0.4f, 0.01f)), true);
		const FVector Post = Base - D * 70.f + R * (P + W * 0.5f);
		if (Control == EDPJunctionControl::Lights)
		{
			Poles->AddInstance(FTransform(FRotator::ZeroRotator, Post + FVector(0.f, 0.f, 225.f), FVector(0.14f, 0.14f, 4.4f)), true);
			Boxes->AddInstance(FTransform(FRotator::ZeroRotator, Post + FVector(0.f, 0.f, 430.f), bAlongX ? FVector(0.3f, 0.38f, 1.05f) : FVector(0.38f, 0.3f, 1.05f)), true);
		}
		else
		{
			Poles->AddInstance(FTransform(FRotator::ZeroRotator, Post + FVector(0.f, 0.f, 120.f), FVector(0.1f, 0.1f, 2.3f)), true);
			Signs->AddInstance(FTransform(FRotator::ZeroRotator, Post + FVector(0.f, 0.f, 255.f), bAlongX ? FVector(0.08f, 0.62f, 0.62f) : FVector(0.62f, 0.08f, 0.62f)), true);
		}
	}
}

void ADPJunction::BeginPlay()
{
	Super::BeginPlay();
	if (Asphalt->GetInstanceCount() == 0)
	{
		Rebuild();
	}
	if (Control != EDPJunctionControl::Lights)
	{
		SetActorTickEnabled(false);
		return;
	}
	// the lamps: three glowing balls on the face of each light box, toward the cars that wait at it
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Roads/M_RoadLamp.M_RoadLamp"));
	const FVector C = GetActorLocation();
	const float Out = CarriageHalf + PavementWidth;
	for (int32 k = 0; k < Incoming.Num(); ++k)
	{
		const ADPTrafficLane* Lane = Incoming[k];
		FVector D = Lane ? Lane->Spline->GetDirectionAtDistanceAlongSpline(Lane->Spline->GetSplineLength(), ESplineCoordinateSpace::World).GetSafeNormal2D() : FVector::ForwardVector;
		const FVector R(-D.Y, D.X, 0.f);
		const FVector Post = C - D * Out - D * 70.f + R * (CarriageHalf + PavementWidth * 0.5f);
		for (int32 n = 0; n < 3; ++n)
		{
			UStaticMeshComponent* Lamp = NewObject<UStaticMeshComponent>(this);
			Lamp->SetupAttachment(RootComponent);
			Lamp->SetMobility(EComponentMobility::Movable);
			Lamp->SetStaticMesh(Ball);
			Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Lamp->SetCastShadow(false);
			Lamp->RegisterComponent();
			Lamp->SetWorldLocation(Post - D * 22.f + FVector(0.f, 0.f, 462.f - n * 32.f));
			Lamp->SetWorldScale3D(FVector(0.24f));
			UMaterialInstanceDynamic* M = Glow ? UMaterialInstanceDynamic::Create(Glow, this) : nullptr;
			if (M) { Lamp->SetMaterial(0, M); }
			Lamps.Add(Lamp);
			LampGlows.Add(M);
		}
	}
	Phase = Incoming.Num() > 0 ? FMath::RandRange(0, Incoming.Num() - 1) : 0;
	StageTime = FMath::FRandRange(0.f, GreenTime);
	UpdateLamps();
}

void ADPJunction::UpdateLamps()
{
	static const FLinearColor On[3] = { FLinearColor(1.f, 0.05f, 0.03f), FLinearColor(1.f, 0.6f, 0.05f), FLinearColor(0.1f, 1.f, 0.2f) };
	for (int32 k = 0; k < Incoming.Num(); ++k)
	{
		const int32 Lit = (k == Phase && Stage == 0) ? 2 : (k == Phase && Stage == 1) ? 1 : 0;
		for (int32 n = 0; n < 3; ++n)
		{
			if (LampGlows.IsValidIndex(k * 3 + n) && LampGlows[k * 3 + n])
			{
				LampGlows[k * 3 + n]->SetVectorParameterValue(TEXT("Colour"), n == Lit ? On[n] : On[n] * 0.04f);
				LampGlows[k * 3 + n]->SetScalarParameterValue(TEXT("Strength"), n == Lit ? 8.f : 1.f);
			}
		}
	}
}

void ADPJunction::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Control != EDPJunctionControl::Lights || Incoming.Num() == 0)
	{
		return;
	}
	StageTime += DeltaSeconds;
	const float Limit = Stage == 0 ? GreenTime : Stage == 1 ? AmberTime : AllRedTime;
	if (StageTime >= Limit)
	{
		StageTime = 0.f;
		if (++Stage > 2)
		{
			Stage = 0;
			Phase = (Phase + 1) % Incoming.Num();
		}
		UpdateLamps();
	}
}

int32 ADPJunction::GetSignalFor(const ADPTrafficLane* From) const
{
	if (Control != EDPJunctionControl::Lights)
	{
		return 2;
	}
	const int32 k = Incoming.IndexOfByKey(From);
	return (k == Phase && Stage == 0) ? 2 : (k == Phase && Stage == 1) ? 1 : 0;
}

bool ADPJunction::RequestEntry(ADPTrafficCar* Car, ADPTrafficLane* From, bool bStopped)
{
	Inside.RemoveAll([](const TWeakObjectPtr<ADPTrafficCar>& C) { return !C.IsValid(); });
	if (Inside.Contains(Car))
	{
		return true;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Control == EDPJunctionControl::Lights)
	{
		// each approach has its own green, so nothing crosses anything; a car still clearing from the last green is waited for
		if (GetSignalFor(From) != 2 || (Inside.Num() > 0 && InsideFrom.Get() != From) || Inside.Num() >= 3)
		{
			return false;
		}
	}
	else if (Control == EDPJunctionControl::StopSigns)
	{
		// first to arrive goes first, one at a time, after coming to a halt
		Queue.RemoveAll([Now](const FWaiting& Wt) { return !Wt.Car.IsValid() || Now - Wt.Time > 2.f; });
		FWaiting* Mine = Queue.FindByPredicate([Car](const FWaiting& Wt) { return Wt.Car.Get() == Car; });
		if (!Mine)
		{
			Mine = &Queue.AddDefaulted_GetRef();
			Mine->Car = Car;
		}
		Mine->Time = Now;
		if (!bStopped || Queue[0].Car.Get() != Car || Inside.Num() > 0)
		{
			return false;
		}
		Queue.RemoveAt(0);
	}
	Inside.Add(Car);
	InsideFrom = From;
	return true;
}

void ADPJunction::Leave(ADPTrafficCar* Car)
{
	Inside.RemoveAll([Car](const TWeakObjectPtr<ADPTrafficCar>& C) { return !C.IsValid() || C.Get() == Car; });
}

// ---- keeping cars near the player ----------------------------------------------------------------------------

void UDPTrafficSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Timer -= DeltaTime;
	if (Timer > 0.f)
	{
		return;
	}
	Timer = 0.5f;
	UWorld* World = GetWorld();
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const TArray<TWeakObjectPtr<ADPTrafficLane>>& Lanes = ADPTrafficLane::All();
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const bool bOn = CVarDPTraffic.GetValueOnGameThread() != 0 && Player && !(Missions && Missions->IsCutscenePlaying());
	const FVector Here = Player ? Player->GetActorLocation() : FVector::ZeroVector;
	FVector Eye = Here;
	FRotator Look = Player ? Player->GetActorRotation() : FRotator::ZeroRotator;
	if (PC) { PC->GetPlayerViewPoint(Eye, Look); }
	const FVector LookDir = Look.Vector();
	auto InView = [&](const FVector& Spot) { return FVector::DotProduct((Spot - Eye).GetSafeNormal(), LookDir) > 0.45f; };
	for (int32 i = Cars.Num() - 1; i >= 0; --i)
	{
		ADPTrafficCar* Car = Cars[i].Get();
		if (!Car)
		{
			Cars.RemoveAtSwap(i);
			continue;
		}
		if (Car->bResident)
		{
			continue;           // a townsperson's car: their routine looks after it
		}
		const float Away = FVector::Dist2D(Car->GetActorLocation(), Here);
		// far behind, or stuck for a long time where nobody is looking
		const bool bStuck = Car->StillTime > 45.f && (Away > 3500.f && !InView(Car->GetActorLocation()));
		if (CVarDPTraffic.GetValueOnGameThread() == 0 || !Player || Away > RemoveBeyond || bStuck || Car->StillTime > 150.f)
		{
			Car->Destroy();
			Cars.RemoveAtSwap(i);
		}
	}
	if (!bOn || Lanes.Num() == 0 || !World)
	{
		return;
	}
	const int32 Cap = FMath::Clamp(CVarDPTrafficCars.GetValueOnGameThread(), 0, 40);
	int32 Driving = 0;
	for (const TWeakObjectPtr<ADPTrafficCar>& Weak : Cars) { if (Weak.IsValid() && !Weak->bResident) { ++Driving; } }
	for (int32 Try = 0; Try < 10 && Driving < Cap; ++Try)
	{
		ADPTrafficLane* Lane = Lanes[FMath::RandRange(0, Lanes.Num() - 1)].Get();
		if (!Lane || Lane->GetWorld() != World)
		{
			continue;
		}
		const float Length = Lane->Spline->GetSplineLength();
		if (Length < 2600.f)
		{
			continue;
		}
		const float At = FMath::FRandRange(300.f, Length - 1500.f);        // never right at a stop line
		const FVector Spot = Lane->Spline->GetLocationAtDistanceAlongSpline(At, ESplineCoordinateSpace::World);
		const float Away = FVector::Dist2D(Spot, Here);
		// out of sight, or far enough off that popping in cannot be noticed
		if (Away < SpawnNear || Away > SpawnFar || (InView(Spot) && Away < SpawnInViewBeyond))
		{
			continue;
		}
		bool bCrowded = false;
		for (const TWeakObjectPtr<ADPTrafficCar>& Weak : Cars)
		{
			if (Weak.IsValid() && FVector::Dist2D(Weak->GetActorLocation(), Spot) < 1500.f) { bCrowded = true; break; }
		}
		for (TActorIterator<ADPBusStop> It(World); It && !bCrowded; ++It)
		{
			bCrowded = FVector::Dist2D(It->GetActorLocation(), Spot) < 1800.f;
		}
		if (bCrowded)
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADPTrafficCar* Car = World->SpawnActor<ADPTrafficCar>(ADPTrafficCar::StaticClass(), Spot, FRotator::ZeroRotator, Params))
		{
			Car->StartOn(Lane, At);
			Cars.Add(Car);
			++Driving;
		}
	}
}

// ---- cars Danny wrecks ---------------------------------------------------------------------------------------

void ADPTrafficCar::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	if (!Other || Other == this || bWrecked)
	{
		return;
	}
	// Danny's shots (the ghosts' own orbs share a class, so a shot from anyone else is ignored)
	const FString Kind = Other->GetClass()->GetName();
	FName Attack;
	if (Kind.Contains(TEXT("Plasmius"))) { return; }
	if (Kind.Contains(TEXT("FingerOrb"))) { Attack = TEXT("FingerBlast"); }
	else if (Kind.Contains(TEXT("EctoOrb"))) { Attack = TEXT("EctoOrb"); }
	else if (Kind.Contains(TEXT("IceSpike"))) { Attack = TEXT("IceSpikes"); }
	else { return; }
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const AActor* Shooter = Other->GetInstigator() ? Other->GetInstigator() : Other->GetOwner();
	if (Shooter && Shooter != Player)
	{
		return;
	}
	FDPAttackRow Row;
	TakeHit(UDPCombatSubsystem::FindAttack(Attack, Row) ? Row.Damage : 20.f, HitLocation);
}

void ADPTrafficCar::TakeHit(float Damage, const FVector& From)
{
	if (bWrecked || Damage <= 0.f)
	{
		return;
	}
	if (MaxHealth <= 0.f)
	{
		FDPAttackRow Row;
		MaxHealth = (UDPCombatSubsystem::FindAttack(TEXT("CarToughness"), Row) && Row.Damage > 0.f) ? Row.Damage : 100.f;
		Health = MaxHealth;
	}
	Health -= Damage;
	SetActorTickEnabled(true);          // parked cars sleep until something happens to them
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(1.f, 0.6f, 0.25f), 0.1f); }
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarDamage"), From, true);
	if (Health <= MaxHealth * 0.5f && !bSmoking)
	{
		bSmoking = true;
		ScareLeft = FMath::Max(ScareLeft, 600.f);       // the driver brakes, stops and gets out of there
		SwerveRoom = 0.f;
		UDPReputationGlue::Fire(this, TEXT("PropertyDamage"), GetActorLocation());
	}
	if (Health <= 0.f)
	{
		Burst();
	}
}

void ADPTrafficCar::Burst()
{
	bWrecked = true;
	bSmoking = true;
	WreckTime = 0.f;
	Speed = 0.f;
	BeforeBurst = GetActorTransform();
	Tumble = FRotator(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-30.f, 30.f));
	if (ADPJunction* J = TurnJunction.Get()) { J->Leave(this); }
	if (ADPTrafficLane* L = Lane.Get()) { if (L->EndJunction) { L->EndJunction->Leave(this); } }
	const FVector Here = GetActorLocation();
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarExplosion"), Here, true);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this))
	{
		Combat->Flash(this, FLinearColor(1.f, 0.45f, 0.05f), 0.6f);
		if (Player && FVector::Dist(Player->GetActorLocation(), Here) < 2500.f) { Combat->JoltCamera(0.8f); }
	}
	// a blast that shoves everyone near it away and hurts nobody
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const FVector Away = It->GetActorLocation() - Here;
		if (Away.Size() < 700.f) { It->LaunchCharacter(Away.GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 320.f), true, true); }
	}
	UDPReputationGlue::Fire(this, TEXT("CarDestroyed"), Here);
	ADPCitizen::PanicAt(this, Here, 2500.f);          // a ghost sighting for the people nearby, not a "caught"
	if (UMaterialInterface* Burnt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Placeholder/MI_PH_Chalkboard.MI_PH_Chalkboard")))
	{
		Body->SetMaterial(0, Burnt);
		Cabin->SetMaterial(0, Burnt);
	}
	UE_LOG(LogTemp, Log, TEXT("Traffic car %s wrecked"), *GetName());
}

void ADPTrafficCar::TickDamage(float DeltaSeconds)
{
	// smoke from under the bonnet: dark puffs that rise and spread
	SmokeTimer -= DeltaSeconds;
	if (SmokeTimer <= 0.f && Smoke.Num() < 8)
	{
		SmokeTimer = bWrecked ? 0.25f : 0.4f;
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		const FVector Bonnet = GetActorLocation() + GetActorForwardVector() * 120.f + FVector(0.f, 0.f, 150.f);
		if (AStaticMeshActor* Puff = Ball ? GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Bonnet, FRotator::ZeroRotator) : nullptr)
		{
			UStaticMeshComponent* C = Puff->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Ball);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			if (UMaterialInterface* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Placeholder/MI_PH_Chalkboard.MI_PH_Chalkboard"))) { C->SetMaterial(0, Dark); }
			Puff->SetActorScale3D(FVector(0.3f));
			Smoke.Add(TPair<TWeakObjectPtr<AActor>, float>(Puff, 0.f));
		}
	}
	for (int32 i = Smoke.Num() - 1; i >= 0; --i)
	{
		Smoke[i].Value += DeltaSeconds;
		AActor* Puff = Smoke[i].Key.Get();
		if (!Puff || Smoke[i].Value > 1.6f)
		{
			if (Puff) { Puff->Destroy(); }
			Smoke.RemoveAt(i);
			continue;
		}
		Puff->SetActorLocation(Puff->GetActorLocation() + FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), 150.f) * DeltaSeconds);
		Puff->SetActorScale3D(FVector(0.3f + 0.8f * Smoke[i].Value / 1.6f));
	}
	if (!bWrecked)
	{
		return;
	}
	WreckTime += DeltaSeconds;
	if (WreckTime < 1.4f)
	{
		// thrown up by the blast, a tumble, and down again with a lean
		const float A = WreckTime / 1.4f;
		const FVector Loc = BeforeBurst.GetLocation() + FVector(0.f, 0.f, 230.f * FMath::Sin(PI * A));
		const FRotator Rot = BeforeBurst.Rotator() + Tumble * (FMath::Sin(PI * A) + 0.25f * A);
		SetActorLocationAndRotation(Loc, Rot);
	}
	// cleared away later, out of sight: a parked car comes back mended, a moving one makes room for new traffic
	bool bSeen = false;
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		FVector Eye;
		FRotator Look;
		PC->GetPlayerViewPoint(Eye, Look);
		const FVector To = GetActorLocation() - Eye;
		bSeen = To.Size() < 7000.f && FVector::DotProduct(To.GetSafeNormal(), Look.Vector()) > 0.35f;
	}
	if (bParked)
	{
		if (WreckTime > 60.f && !bSeen) { Mend(); }
	}
	else if ((WreckTime > 20.f && !bSeen) || WreckTime > 45.f)
	{
		Destroy();
	}
}

void ADPTrafficCar::Mend()
{
	for (const TPair<TWeakObjectPtr<AActor>, float>& Puff : Smoke) { if (Puff.Key.IsValid()) { Puff.Key->Destroy(); } }
	Smoke.Reset();
	bWrecked = false;
	bSmoking = false;
	WreckTime = 0.f;
	Health = MaxHealth;
	SetActorTransform(ParkedHome);
	if (Livery.Num() >= 2)
	{
		Body->SetMaterial(0, Livery[0]);
		Cabin->SetMaterial(0, Livery[1]);
	}
	if (bParked) { SetActorTickEnabled(false); }
}
