#include "World/DPTownLife.h"

#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPTownClock.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPMissionSubsystem.h"
#include "Powers/DPOvershadowSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "Reputation/RepTypes.h"
#include "World/DPCitizens.h"
#include "World/DPTraffic.h"

static TAutoConsoleVariable<int32> CVarDPTownLife(TEXT("DP.TownLife"), 1, TEXT("1: townspeople follow their routines. 0: they stop where they are."));
static TAutoConsoleVariable<int32> CVarDPTownLifeLog(TEXT("DP.TownLifeLog"), 0, TEXT("1: log every step each townsperson starts."));

namespace
{
	constexpr float BodyHalfHeight = 88.f;
	constexpr float PullLead = 700.f;          // how far before its spot a car starts to pull in (and after, pulling out)

	bool IsNightHour(float Hour) { return Hour >= 20.f || Hour < 7.f; }

	/** The first solid thing from A to B: static things (and cars, if asked) that stop a walker; never a trigger or a zone box. */
	bool SolidTrace(const UWorld* World, FHitResult& Hit, const FVector& A, const FVector& B, bool bCarsToo, const AActor* Ignore, const AActor* AlsoIgnore = nullptr)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPTownLifeTrace), false, Ignore);
		if (AlsoIgnore) { Query.AddIgnoredActor(AlsoIgnore); }
		FCollisionObjectQueryParams What(ECC_WorldStatic);
		if (bCarsToo) { What.AddObjectTypesToQuery(ECC_WorldDynamic); }
		for (int32 Try = 0; Try < 6; ++Try)
		{
			if (!World->LineTraceSingleByObjectType(Hit, A, B, What, Query))
			{
				return false;
			}
			const UPrimitiveComponent* C = Hit.GetComponent();
			if (!C || C->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
			{
				return true;
			}
			Query.AddIgnoredComponent(C);          // something walkers pass through: look past it
		}
		return false;
	}

	/** Height of the ground (or a step, a porch) under Where: static things only, so never a car roof or a person. */
	bool GroundAt(const UWorld* World, const FVector& Where, float Up, float Down, float& OutZ, const AActor* Ignore)
	{
		FHitResult Hit;
		if (SolidTrace(World, Hit, Where + FVector(0.f, 0.f, Up), Where - FVector(0.f, 0.f, Down), false, Ignore))
		{
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
		return false;
	}
}

ADPTownLife::ADPTownLife()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPTownLife::BeginPlay()
{
	Super::BeginPlay();
	FoodMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	SpawnPeople();
}

void ADPTownLife::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (AActor* A : Spawned)
	{
		if (IsValid(A)) { A->Destroy(); }
	}
	Spawned.Reset();
	Live.Reset();
	Super::EndPlay(EndPlayReason);
}

double ADPTownLife::DaytimeNow(const UObject* Context)
{
	// the day runs 7:00 to 20:00: count hours of daytime, so "until 7 tomorrow" works across the jump to the next morning
	const UDPTownClockSubsystem* Clock = UDPTownClockSubsystem::Get(Context);
	if (!Clock)
	{
		return 0.0;
	}
	const double T = Clock->Hours >= 7.0 ? FMath::Min(Clock->Hours - 7.0, 13.0) : 13.0;
	return Clock->Day * 13.0 + T;
}

double ADPTownLife::WaitUntil(float Hour) const
{
	const float Now = UDPTownClockSubsystem::GetHour(this);
	const double T = FMath::Clamp(static_cast<double>(Hour) - 7.0, 0.0, 13.0);
	const double TNow = Now >= 7.f ? FMath::Min(static_cast<double>(Now) - 7.0, 13.0) : 13.0;
	double Wait = FMath::Fmod(T - TNow + 13.0, 13.0);
	if (Wait > 11.0)
	{
		Wait = 0.0;          // that time is just gone: they are late, go now
	}
	return DaytimeNow(this) + Wait;
}

void ADPTownLife::SpawnPeople()
{
	UWorld* World = GetWorld();
	Live.SetNum(Residents.Num());
	for (int32 i = 0; i < Residents.Num(); ++i)
	{
		const FDPResident& R = Residents[i];
		FLive& L = Live[i];
		UClass* Kind = R.Look.Get();
		if (!Kind)
		{
			Kind = ADPCitizen::StaticClass();
		}
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AActor* Body = World->SpawnActor<AActor>(Kind, R.HomeDoor + FVector(0.f, 0.f, BodyHalfHeight), FRotator(0.f, R.HomeYaw, 0.f), Params))
		{
			Body->Tags.Add(TEXT("TownResident"));
			if (ADPCitizen* Citizen = Cast<ADPCitizen>(Body))
			{
				Citizen->SetOwnLoops(WalkAnimation, IdleAnimation);
			}
			Spawned.Add(Body);
			L.Body = Body;
			L.RoutePos = Body->GetActorLocation();
		}
		L.CarSpot = R.CarHome;
		if (R.bHasCar)
		{
			if (ADPTrafficCar* Car = World->SpawnActorDeferred<ADPTrafficCar>(ADPTrafficCar::StaticClass(), R.CarHome, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Car->bParked = true;
				Car->Paint = R.CarPaint;
				Car->bResident = true;
				Car->FinishSpawning(R.CarHome);
				Spawned.Add(Car);
				L.Car = Car;
			}
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Town life: %d townspeople"), Residents.Num());
}

FTransform ADPTownLife::LastParkBefore(int32 Index, int32 Step) const
{
	const FDPResident& R = Residents[Index];
	for (int32 k = 1; k <= R.Steps.Num(); ++k)
	{
		const FDPRoutineStep& S = R.Steps[(Step - k + R.Steps.Num() * 4) % R.Steps.Num()];
		if (S.Act == EDPRoutineAct::DriveTo)
		{
			return S.ParkSpot;
		}
	}
	return R.CarHome;
}

// Where everyone is when the level starts, or when the clock jumps (a new day, night falling, DP.Clock).
void ADPTownLife::CatchUpToClock(bool bAtStart)
{
	const float Hour = UDPTownClockSubsystem::GetHour(this);
	const bool bNight = IsNightHour(Hour);
	const float H = bNight ? 20.f : Hour;
	for (int32 i = 0; i < Residents.Num(); ++i)
	{
		const FDPResident& R = Residents[i];
		FLive& L = Live[i];
		if (R.Steps.Num() == 0 || UDPOvershadowSubsystem::IsHost(L.Body.Get()))
		{
			continue;                       // (Danny is inside them: left as they are)
		}
		// the latest starting point at or before now; before the first one of the day, the last one (from yesterday)
		int32 Anchor = INDEX_NONE, Latest = INDEX_NONE;
		float AnchorHour = -1.f, LatestHour = -1.f;
		for (int32 s = 0; s < R.Steps.Num(); ++s)
		{
			const FDPRoutineStep& S = R.Steps[s];
			if (S.StartHour < 0.f || S.Act != EDPRoutineAct::GoInside)
			{
				continue;
			}
			if (S.StartHour <= H && S.StartHour > AnchorHour) { Anchor = s; AnchorHour = S.StartHour; }
			if (S.StartHour > LatestHour) { Latest = s; LatestHour = S.StartHour; }
		}
		if (Anchor == INDEX_NONE)
		{
			Anchor = Latest;
		}
		if (Anchor == INDEX_NONE)
		{
			// a routine that does not follow the clock: it carries on, except that everyone is at home at night
			if (!bAtStart && !bNight)
			{
				continue;
			}
			Anchor = 0;
			for (int32 s = 0; s < R.Steps.Num(); ++s)
			{
				if (R.Steps[s].Act == EDPRoutineAct::GoInside && FVector::Dist2D(R.Steps[s].Location, R.HomeDoor) < 300.f) { Anchor = s; break; }
			}
			if (R.Steps[Anchor].Act != EDPRoutineAct::GoInside)
			{
				L.Step = 0;
				L.Phase = EPhase::Begin;
				PutBodyAt(i, R.HomeDoor, R.HomeYaw);
				Show(i, true, false);
				continue;
			}
		}
		const FDPRoutineStep& S = R.Steps[Anchor];
		L.Step = Anchor;
		if (ADPTrafficCar* Car = L.Car.Get())
		{
			if (!Car->IsWrecked())
			{
				L.CarSpot = LastParkBefore(i, Anchor);
				Car->ParkAt(L.CarSpot);
			}
		}
		SetFood(i, false);
		PutBodyAt(i, S.Location, S.Yaw);
		Show(i, false, false);
		L.Phase = EPhase::Inside;
		L.ExitAt = S.UntilHour >= 0.f ? WaitUntil(S.UntilHour) + FMath::FRandRange(0.0, 0.08) : -1.0;
		// people who do not follow the clock come out at different moments
		L.Timer = S.UntilHour >= 0.f ? 0.f : (bAtStart ? FMath::FRandRange(3.f, FMath::Max(4.f, S.Seconds)) : S.Seconds);
	}
}

void ADPTownLife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (CVarDPTownLife.GetValueOnGameThread() == 0 || Live.Num() == 0)
	{
		return;
	}
	const UDPTownClockSubsystem* Clock = UDPTownClockSubsystem::Get(this);
	if (!bStarted)
	{
		bStarted = true;
		SeenJump = Clock ? Clock->JumpCount : 0;
		UE_LOG(LogDannyPhantom, Log, TEXT("Town life starts at %s (%d road lanes)"), *UDPTownClockSubsystem::GetTimeText(this).ToString(), ADPTrafficLane::All().Num());
		CatchUpToClock(true);
	}
	if (Clock && Clock->JumpCount != SeenJump)
	{
		SeenJump = Clock->JumpCount;
		CatchUpToClock(false);
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const bool bHideAll = Missions && Missions->IsCutscenePlaying();       // nobody strolls through a cutscene
	for (int32 i = 0; i < Live.Num(); ++i)
	{
		UpdateOne(i, DeltaSeconds, bHideAll);
	}
}

void ADPTownLife::Show(int32 Index, bool bShow, bool bHideAll)
{
	FLive& L = Live[Index];
	L.bShown = bShow;
	if (AActor* Body = L.Body.Get())
	{
		const bool bVisible = bShow && !bHideAll;
		if (Body->IsHidden() == bVisible)
		{
			Body->SetActorHiddenInGame(!bVisible);
		}
		if (Body->GetActorEnableCollision() != bShow)
		{
			Body->SetActorEnableCollision(bShow);
		}
	}
}

void ADPTownLife::PutBodyAt(int32 Index, const FVector& Where, float Yaw)
{
	FLive& L = Live[Index];
	AActor* Body = L.Body.Get();
	if (!Body)
	{
		return;
	}
	FVector Pos = Where;          // (a spot at ground level: a door, the kerb beside a car)
	float Z = 0.f;
	if (GroundAt(GetWorld(), Pos, 150.f, 600.f, Z, Body))
	{
		Pos.Z = Z;
	}
	Pos.Z += BodyHalfHeight * Body->GetActorScale3D().Z;
	Body->SetActorLocationAndRotation(Pos, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	L.RoutePos = Pos;
	L.Dodge = 0.f;
}

void ADPTownLife::PlayAnim(int32 Index, bool bMoving)
{
	FLive& L = Live[Index];
	UAnimationAsset* Want = bMoving ? WalkAnimation.Get() : IdleAnimation.Get();
	AActor* Body = L.Body.Get();
	if (!Want || !Body || L.Playing.Get() == Want)
	{
		return;
	}
	if (USkeletalMeshComponent* Mesh = Body->FindComponentByClass<USkeletalMeshComponent>())
	{
		Mesh->PlayAnimation(Want, true);
		L.Playing = Want;
	}
}

bool ADPTownLife::WalkToward(int32 Index, const FVector& Goal, float DeltaSeconds)
{
	FLive& L = Live[Index];
	AActor* Body = L.Body.Get();
	if (!Body)
	{
		return true;
	}
	FVector Flat = Goal - L.RoutePos;
	Flat.Z = 0.f;
	const float Dist = Flat.Size();
	if (Dist < 25.f)
	{
		PlayAnim(Index, false);
		return true;
	}
	const FVector ToGoal = Flat / Dist;
	FVector Dir = ToGoal;
	const float Half = BodyHalfHeight * Body->GetActorScale3D().Z;
	bool bMustWait = false;
	// a fence, a hedge, a wall, a tree or a car in the way: round it, keeping to one side
	{
		const FVector Knee = L.RoutePos - FVector(0.f, 0.f, Half - 45.f);
		const float Reach = FMath::Min(110.f, Dist);
		auto Blocked = [&](const FVector& D)
		{
			FHitResult Hit;
			return SolidTrace(GetWorld(), Hit, Knee, Knee + D * Reach, true, Body, L.Car.Get());
		};
		if (Blocked(ToGoal))
		{
			L.StuckFor += DeltaSeconds;
			bMustWait = true;
			for (const float Turn : { 40.f, 75.f, 105.f, 140.f })
			{
				for (const float Side : { L.Veer, -L.Veer })
				{
					const FVector Try = ToGoal.RotateAngleAxis(Turn * Side, FVector::UpVector);
					if (bMustWait && !Blocked(Try))
					{
						Dir = Try;
						L.Veer = Side;
						bMustWait = false;
					}
				}
			}
			// no way round found for a long time: once nobody is looking, they are simply there
			if (L.StuckFor > 25.f && !SeenByPlayer(L.RoutePos) && !SeenByPlayer(Goal))
			{
				L.StuckFor = 0.f;
				PutBodyAt(Index, Goal, Body->GetActorRotation().Yaw);
				return true;
			}
		}
		else
		{
			L.StuckFor = FMath::Max(0.f, L.StuckFor - DeltaSeconds * 0.5f);
		}
	}
	if (!bMustWait)
	{
		L.Dodge = DPStepAside(Body, UGameplayStatics::GetPlayerPawn(this, 0), L.RoutePos, Dir, L.Dodge, DeltaSeconds, bMustWait);      // round Danny
	}
	if (!bMustWait)
	{
		const float Pace = Residents[Index].WalkSpeed * (L.ScaredFor > 0.f ? 2.3f : 1.f);       // hurrying away from the ghost boy
		L.RoutePos += Dir * FMath::Min(Pace * DeltaSeconds, Dist);
	}
	FVector Pos = L.RoutePos + FVector(-Dir.Y, Dir.X, 0.f) * L.Dodge;
	float Z = 0.f;
	// from about head height down: up a kerb or a step, but never onto a porch roof or into a tree above them
	if (GroundAt(GetWorld(), Pos - FVector(0.f, 0.f, Half), 190.f, 400.f, Z, Body))
	{
		Pos.Z = Z + Half;
		L.RoutePos.Z = Pos.Z;
	}
	const FRotator Want(0.f, Dir.Rotation().Yaw, 0.f);
	Body->SetActorLocationAndRotation(Pos, FMath::RInterpTo(Body->GetActorRotation(), Want, DeltaSeconds, 6.f), false, nullptr, ETeleportType::TeleportPhysics);
	PlayAnim(Index, !bMustWait);
	return false;
}

bool ADPTownLife::SeenByPlayer(const FVector& Where) const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return false;
	}
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	const FVector To = Where - Eye;
	return To.Size() < 9000.f && FVector::DotProduct(To.GetSafeNormal(), Look.Vector()) > 0.3f;
}

void ADPTownLife::SetFood(int32 Index, bool bOn)
{
	FLive& L = Live[Index];
	AActor* Body = L.Body.Get();
	UStaticMeshComponent* Food = L.Food.Get();
	if (bOn && !Food && Body && FoodMesh)
	{
		USkeletalMeshComponent* Mesh = Body->FindComponentByClass<USkeletalMeshComponent>();
		// the right hand, whatever the rig calls it
		static const FName Hands[] = { TEXT("hand_r"), TEXT("mixamorig:RightHand"), TEXT("RightHand"), TEXT("Hand_R"), TEXT("r_hand"), TEXT("hand_R") };
		FName Hand = NAME_None;
		for (const FName& H : Hands) { if (Mesh && Mesh->DoesSocketExist(H)) { Hand = H; break; } }
		if (Hand != NAME_None)
		{
			// a burger in a paper wrap
			Food = NewObject<UStaticMeshComponent>(Body);
			Food->SetStaticMesh(FoodMesh);
			Food->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Food->SetCastShadow(false);
			Food->SetRelativeScale3D(FVector(0.13f, 0.13f, 0.09f));
			if (UMaterialInterface* Bun = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Props/Materials/MI_Prop_Beige.MI_Prop_Beige"))) { Food->SetMaterial(0, Bun); }
			Food->SetupAttachment(Mesh, Hand);
			Food->RegisterComponent();
			L.Food = Food;
		}
	}
	if (Food)
	{
		Food->SetVisibility(bOn);
	}
}

// Ghost Danny close by and in plain sight: a word from them, by what they think of him; the frightened hurry on their way.
void ADPTownLife::ReactToGhost(int32 Index)
{
	FLive& L = Live[Index];
	ADPCitizen* Person = Cast<ADPCitizen>(L.Body.Get());
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Person || !Player || Now < L.NextSay || FVector::DistSquared(Player->GetActorLocation(), Person->GetActorLocation()) > FMath::Square(1400.f))
	{
		return;
	}
	const FBoolProperty* Ghost = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?"));
	const FBoolProperty* Unseen = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isInvisible?"));
	if (!Ghost || !Ghost->GetPropertyValue_InContainer(Player) || (Unseen && Unseen->GetPropertyValue_InContainer(Player)) || UDPOvershadowSubsystem::IsOvershadowing(this))
	{
		return;
	}
	FHitResult Hit;
	if (SolidTrace(GetWorld(), Hit, Person->GetActorLocation() + FVector(0.f, 0.f, 60.f), Player->GetActorLocation() + FVector(0.f, 0.f, 40.f), false, Person, Player))
	{
		return;          // a wall between them
	}
	static const FText Scared[] = { NSLOCTEXT("DPTown", "Scared1", "A ghost! Not near my house!"), NSLOCTEXT("DPTown", "Scared2", "Keep away from me!"), NSLOCTEXT("DPTown", "Scared3", "I'm going, I'm going!") };
	static const FText Wary[] = { NSLOCTEXT("DPTown", "Wary1", "I'm watching you, ghost."), NSLOCTEXT("DPTown", "Wary2", "Don't follow me home."), NSLOCTEXT("DPTown", "Wary3", "Stay off my lawn.") };
	static const FText Glad[] = { NSLOCTEXT("DPTown", "Glad1", "Hey, it's the ghost kid!"), NSLOCTEXT("DPTown", "Glad2", "Good to see you out here!"), NSLOCTEXT("DPTown", "Glad3", "Thanks for looking after us!") };
	switch (UDPReputationGlue::ReactionOf(Person))
	{
	case ERepReaction::Flee:
		Person->Say(Scared[FMath::RandRange(0, 2)], FColor(255, 70, 60));
		L.ScaredFor = 7.f;
		L.PauseLeft = 0.f;
		L.NextSay = Now + 10.0;
		UDPReputationGlue::Fire(this, TEXT("SeenAsGhost"), Person->GetActorLocation(), Person);
		break;
	case ERepReaction::Wary:
		Person->Say(Wary[FMath::RandRange(0, 2)], FColor(255, 200, 90));
		L.NextSay = Now + 14.0;
		break;
	case ERepReaction::Friendly:
	case ERepReaction::Fan:
		Person->Say(Glad[FMath::RandRange(0, 2)], FColor(120, 220, 255));
		L.NextSay = Now + 16.0;
		break;
	default:
		L.NextSay = Now + 3.0;
		break;
	}
}

void ADPTownLife::Strand(int32 Index)
{
	FLive& L = Live[Index];
	const ADPTrafficCar* Car = L.Car.Get();
	if (!L.bShown)
	{
		// they were in it: out they get, beside it
		PutBodyAt(Index, Car ? Car->GetKerbDoor() : L.RoutePos, Car ? Car->GetActorRotation().Yaw + 90.f : 0.f);
		Show(Index, true, false);
	}
	PlayAnim(Index, false);
	L.Phase = EPhase::Stranded;
	L.Timer = 20.f;
	UE_LOG(LogDannyPhantom, Log, TEXT("Town life: %s's car is wrecked; they wait by it, then go home"), *Residents[Index].Name);
}

bool ADPTownLife::StartDrive(int32 Index)
{
	FLive& L = Live[Index];
	const FDPRoutineStep& S = Residents[Index].Steps[L.Step];
	ADPTrafficCar* Car = L.Car.Get();
	if (!Car || Car->IsWrecked())
	{
		return false;
	}
	float FromAlong = 0.f, ToAlong = 0.f;
	L.CarSpot = Car->GetActorTransform();
	ADPTrafficLane* From = ADPTrafficLane::FindLaneBeside(L.CarSpot, FromAlong);
	ADPTrafficLane* To = ADPTrafficLane::FindLaneBeside(S.ParkSpot, ToAlong);
	if (!From || !To)
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("Town life: %s has no road %s"), *Residents[Index].Name, From ? TEXT("to their stop") : TEXT("by their car"));
		return false;
	}
	// a car coming along the lane right behind: let it pass first
	if (const UDPTrafficSubsystem* Traffic = GetWorld()->GetSubsystem<UDPTrafficSubsystem>())
	{
		for (const TWeakObjectPtr<ADPTrafficCar>& Weak : Traffic->Cars)
		{
			const ADPTrafficCar* Other = Weak.Get();
			if (!Other || Other == Car)
			{
				continue;
			}
			const FVector To2 = L.CarSpot.GetLocation() - Other->GetActorLocation();
			const float Ahead = FVector::DotProduct(To2, Other->GetActorForwardVector());
			if (Ahead > -300.f && Ahead < 2000.f && FMath::Abs(FVector::CrossProduct(To2, Other->GetActorForwardVector()).Z) < 450.f)
			{
				L.Timer = 0.5f;
				return true;        // not yet, but nothing is wrong
			}
		}
	}
	const float StartAlong = FMath::Min(FromAlong + PullLead, From->Spline->GetSplineLength() - 150.f);
	TArray<ADPTrafficLane*> Way;
	if (!ADPTrafficLane::FindRoute(From, StartAlong, To, ToAlong, Way, PullLead + 200.f))
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("Town life: no way by road for %s (%s)"), *Residents[Index].Name, *S.Note);
		return false;
	}
	Car->DriveRoute(Way, StartAlong, ToAlong, S.ParkSpot);
	L.Phase = EPhase::Driving;
	L.Timer = 0.f;
	if (CVarDPTownLifeLog.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Town life: %s drives off (%d lanes) - %s"), *Residents[Index].Name, Way.Num(), *S.Note);
	}
	return true;
}

void ADPTownLife::StartStep(int32 Index)
{
	FLive& L = Live[Index];
	const FDPResident& R = Residents[Index];
	const FDPRoutineStep& S = R.Steps[L.Step];
	if (CVarDPTownLifeLog.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Town life: %s step %d (%s) at %s"), *R.Name, L.Step, *S.Note, *UDPTownClockSubsystem::GetTimeText(this).ToString());
	}
	switch (S.Act)
	{
	case EDPRoutineAct::WalkTo:
	case EDPRoutineAct::GoInside:
		L.Phase = EPhase::Walk;
		break;
	case EDPRoutineAct::DriveTo:
		L.Phase = L.Car.IsValid() ? EPhase::ToCar : EPhase::Walk;      // no car: they walk there
		break;
	case EDPRoutineAct::Wander:
		L.Phase = EPhase::Wander;
		L.Timer = S.Seconds;
		L.WanderGoal = L.RoutePos;
		L.ExitAt = -1.0;
		break;
	case EDPRoutineAct::Wait:
		L.Phase = EPhase::Wait;
		L.Timer = S.Seconds;
		L.ExitAt = S.UntilHour >= 0.f ? WaitUntil(S.UntilHour) : -1.0;
		break;
	}
}

void ADPTownLife::FinishStep(int32 Index)
{
	FLive& L = Live[Index];
	L.Step = (L.Step + 1) % Residents[Index].Steps.Num();
	L.Phase = EPhase::Begin;
}

void ADPTownLife::UpdateOne(int32 Index, float DeltaSeconds, bool bHideAll)
{
	FLive& L = Live[Index];
	const FDPResident& R = Residents[Index];
	AActor* Body = L.Body.Get();
	if (!Body || R.Steps.Num() == 0)
	{
		return;
	}
	if (UDPOvershadowSubsystem::IsHost(Body))
	{
		L.bWasHost = true;          // Danny is inside them: he does the walking
		return;
	}
	if (L.bWasHost)
	{
		L.bWasHost = false;
		L.RoutePos = Body->GetActorLocation();
		L.Dodge = 0.f;
		L.Playing = nullptr;            // the overshadow code changed their loop
	}
	if (Body->IsHidden() != (!L.bShown || bHideAll))
	{
		Show(Index, L.bShown, bHideAll);
	}
	L.ScaredFor = FMath::Max(0.f, L.ScaredFor - DeltaSeconds);
	L.GhostCheck -= DeltaSeconds;
	if (L.bShown && !bHideAll && L.GhostCheck <= 0.f)
	{
		L.GhostCheck = 0.5f;
		ReactToGhost(Index);
	}
	const FDPRoutineStep& S = R.Steps[FMath::Clamp(L.Step, 0, R.Steps.Num() - 1)];
	const bool bNight = IsNightHour(UDPTownClockSubsystem::GetHour(this));
	switch (L.Phase)
	{
	case EPhase::Begin:
		StartStep(Index);
		break;

	case EPhase::Walk:
	{
		const FVector Goal = S.Act == EDPRoutineAct::DriveTo ? S.ParkSpot.GetLocation() : S.Location;
		if (WalkToward(Index, Goal, DeltaSeconds))
		{
			if (S.Act == EDPRoutineAct::GoInside)
			{
				// in through the door
				Show(Index, false, bHideAll);
				if (FVector::Dist2D(S.Location, R.HomeDoor) < 300.f) { SetFood(Index, false); }      // home with the burger
				L.Phase = EPhase::Inside;
				L.ExitAt = S.UntilHour >= 0.f ? WaitUntil(S.UntilHour) : -1.0;
				L.Timer = S.Seconds;
			}
			else
			{
				FinishStep(Index);
			}
		}
		break;
	}

	case EPhase::Inside:
	{
		L.Timer -= DeltaSeconds;
		const bool bDone = L.ExitAt >= 0.0 ? DaytimeNow(this) >= L.ExitAt : L.Timer <= 0.f;
		if (bDone && !bNight)                  // nobody comes out at night
		{
			PutBodyAt(Index, S.Location, S.Yaw);
			Show(Index, true, bHideAll);
			if (S.bBuysFood) { SetFood(Index, true); }
			PlayAnim(Index, false);
			L.Phase = EPhase::ComeOut;
			L.Timer = 0.8f;
		}
		break;
	}

	case EPhase::ComeOut:
		L.Timer -= DeltaSeconds;
		if (L.Timer <= 0.f) { FinishStep(Index); }
		break;

	case EPhase::ToCar:
	{
		ADPTrafficCar* Car = L.Car.Get();
		if (!Car)
		{
			L.Phase = EPhase::Walk;            // the car is gone: walk there
			break;
		}
		if (Car->IsWrecked())
		{
			Strand(Index);                     // someone blew it up while they were away from it
			break;
		}
		const FVector Door = Car->GetKerbDoor();
		// far from their car and nobody watching (after the clock jumped, say): they are simply there
		if (FVector::Dist2D(Door, L.RoutePos) > 4000.f && !SeenByPlayer(Door) && !SeenByPlayer(L.RoutePos))
		{
			PutBodyAt(Index, Door, Car->GetActorRotation().Yaw - 90.f);
		}
		if (WalkToward(Index, Door, DeltaSeconds))
		{
			Show(Index, false, bHideAll);         // in the car
			L.Phase = EPhase::Boarding;
			L.Timer = 1.f;
		}
		break;
	}

	case EPhase::Boarding:
		L.Timer -= DeltaSeconds;
		if (L.Car.IsValid() && L.Car->IsWrecked())
		{
			Strand(Index);
			break;
		}
		if (L.Timer <= 0.f && !StartDrive(Index))
		{
			// no way by road: the car is moved there while nobody is looking
			ADPTrafficCar* Car = L.Car.Get();
			if (Car && !SeenByPlayer(Car->GetActorLocation()) && !SeenByPlayer(S.ParkSpot.GetLocation()))
			{
				Car->ParkAt(S.ParkSpot);
				L.CarSpot = S.ParkSpot;
				L.Phase = EPhase::Alighting;
				L.Timer = 0.5f;
			}
			else
			{
				L.Timer = 2.f;
			}
		}
		break;

	case EPhase::Driving:
	{
		ADPTrafficCar* Car = L.Car.Get();
		if (!Car || Car->IsWrecked())
		{
			Strand(Index);
			break;
		}
		if (Car->HasArrived())
		{
			L.CarSpot = S.ParkSpot;
			L.Phase = EPhase::Alighting;
			L.Timer = 0.8f;
		}
		else if (Car->StillTime > 60.f && !SeenByPlayer(Car->GetActorLocation()) && !SeenByPlayer(S.ParkSpot.GetLocation()))
		{
			Car->ParkAt(S.ParkSpot);           // stuck for a long time somewhere out of sight
		}
		break;
	}

	case EPhase::Alighting:
		L.Timer -= DeltaSeconds;
		if (L.Timer <= 0.f)
		{
			const ADPTrafficCar* Car = L.Car.Get();
			if (Car) { PutBodyAt(Index, Car->GetKerbDoor(), Car->GetActorRotation().Yaw + 90.f); }
			Show(Index, true, bHideAll);
			PlayAnim(Index, false);
			FinishStep(Index);
		}
		break;

	case EPhase::Wander:
	{
		L.Timer -= DeltaSeconds;
		if (L.Timer <= 0.f)
		{
			FinishStep(Index);
			break;
		}
		if (WalkToward(Index, L.WanderGoal, DeltaSeconds))
		{
			// a look round, then somewhere else in the area (on open ground, with nothing in the way)
			L.Phase = EPhase::Pause;
			L.ExitAt = -1.0;
			L.Dodge = 0.f;
			L.PauseLeft = FMath::FRandRange(2.f, 5.f);
			L.WanderGoal = L.RoutePos;
			for (int32 Try = 0; Try < 8; ++Try)
			{
				const FVector2D Off = FMath::RandPointInCircle(S.Radius);
				FVector Cand = S.Location + FVector(Off.X, Off.Y, 0.f);
				float Z = 0.f;
				if (!GroundAt(GetWorld(), Cand, 250.f, 600.f, Z, Body) || FMath::Abs(Z - S.Location.Z) > 250.f)
				{
					continue;      // no ground there, or up on something (a roof, a wall)
				}
				Cand.Z = Z + BodyHalfHeight;
				FHitResult Hit;
				const FVector Chest = L.RoutePos + FVector(0.f, 0.f, 40.f);
				if (SolidTrace(GetWorld(), Hit, Chest, Cand + FVector(0.f, 0.f, 40.f), false, Body))
				{
					continue;      // a wall, a fence or a tree between
				}
				L.WanderGoal = Cand;
				break;
			}
		}
		break;
	}

	case EPhase::Pause:
		L.Timer -= DeltaSeconds;
		L.PauseLeft -= DeltaSeconds;
		PlayAnim(Index, false);
		if (L.Timer <= 0.f) { FinishStep(Index); }
		else if (L.PauseLeft <= 0.f) { L.Phase = EPhase::Wander; }
		break;

	case EPhase::Wait:
	{
		L.Timer -= DeltaSeconds;
		PlayAnim(Index, false);
		const bool bDone = L.ExitAt >= 0.0 ? DaytimeNow(this) >= L.ExitAt : L.Timer <= 0.f;
		if (bDone) { FinishStep(Index); }
		break;
	}

	case EPhase::Stranded:
	{
		// the car was wrecked: they stand by it a while, then (when nobody is looking) they are home and the car is back
		L.Timer -= DeltaSeconds;
		PlayAnim(Index, false);
		if (L.Timer > 0.f || SeenByPlayer(L.RoutePos))
		{
			break;
		}
		ADPTrafficCar* Car = L.Car.Get();
		if (Car && Car->IsWrecked())
		{
			break;             // still smoking where it was left: wait for it to be cleared away
		}
		if (!Car && R.bHasCar)
		{
			if ((Car = GetWorld()->SpawnActorDeferred<ADPTrafficCar>(ADPTrafficCar::StaticClass(), R.CarHome, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn)) != nullptr)
			{
				Car->bParked = true;
				Car->Paint = R.CarPaint;
				Car->bResident = true;
				Car->FinishSpawning(R.CarHome);
				Spawned.Add(Car);
				L.Car = Car;
			}
		}
		if (Car) { Car->ParkAt(R.CarHome); }
		L.CarSpot = R.CarHome;
		int32 Home = 0;
		for (int32 s = 0; s < R.Steps.Num(); ++s)
		{
			if (R.Steps[s].Act == EDPRoutineAct::GoInside && FVector::Dist2D(R.Steps[s].Location, R.HomeDoor) < 300.f) { Home = s; break; }
		}
		L.Step = Home;
		SetFood(Index, false);
		PutBodyAt(Index, R.HomeDoor, R.HomeYaw);
		Show(Index, false, bHideAll);
		L.Phase = EPhase::Inside;
		L.ExitAt = R.Steps[Home].UntilHour >= 0.f ? WaitUntil(R.Steps[Home].UntilHour) : -1.0;
		L.Timer = 30.f;
		break;
	}
	}
}
