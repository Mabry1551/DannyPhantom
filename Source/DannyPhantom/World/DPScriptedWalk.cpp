#include "World/DPScriptedWalk.h"

#include "Components/CapsuleComponent.h"
#include "Components/SplineComponent.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionActors.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "TimerManager.h"
#include "World/DPBusStop.h"
#include "Kismet/GameplayStatics.h"
#include "World/DPCitizens.h"

ADPScriptedWalk::ADPScriptedWalk()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Route = CreateDefaultSubobject<USplineComponent>(TEXT("Route"));
	RootComponent = Route;
	Walkers = { EDPCompanion::Sam, EDPCompanion::Tucker };
}

void ADPScriptedWalk::BeginPlay()
{
	Super::BeginPlay();
	// the mission picks up a second or two after a level opens, so look a few times before giving up
	GetWorldTimerManager().SetTimer(StartTimer, this, &ADPScriptedWalk::TryStart, 0.5f, true, 0.5f);
}

bool ADPScriptedWalk::StillWanted() const
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	return Active && Active->MissionId == MissionId && Missions->GetCurrentObjectiveIndex() == ObjectiveIndex;
}

void ADPScriptedWalk::TryStart()
{
	if (State != 0)
	{
		GetWorldTimerManager().ClearTimer(StartTimer);
		return;
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const double Since = Missions ? Missions->GetSecondsSinceFriendsLeft() : -1.0;
	if (!StillWanted() || Since < 0.0)
	{
		if (++Tries > 20) { GetWorldTimerManager().ClearTimer(StartTimer); }      // not this time
		return;
	}
	GetWorldTimerManager().ClearTimer(StartTimer);
	const float Length = Route->GetSplineLength();
	if (Since > WindowSeconds || Length < 200.f)
	{
		State = 3;
		return;
	}
	// they have been walking all the while the player was still indoors
	Distance = FMath::Clamp(static_cast<float>(Since) * WalkSpeed, 0.f, FMath::Max(Length - 100.f, 0.f));
	for (int32 i = 0; i < Walkers.Num(); ++i)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector At = Route->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World) + FVector(0.f, 0.f, 100.f);
		if (ADPStoryNPC* Person = GetWorld()->SpawnActor<ADPStoryNPC>(ADPStoryNPC::StaticClass(), At, FRotator::ZeroRotator, Params))
		{
			Person->ApplyCompanionDefaults(Walkers[i]);
			Person->Companion = EDPCompanion::None;             // so the "walk with Danny" code leaves this copy alone
			Person->Interactable->Deactivate();                // nobody to talk to on the way
			Person->SetActorEnableCollision(false);            // they never block the pavement
			Person->GetCharacterMovement()->DisableMovement(); // this actor moves them
			Person->ShowWalking(true);
			People.Add(Person);
		}
	}
	State = 1;
	SetActorTickEnabled(true);
	UE_LOG(LogDannyPhantom, Log, TEXT("Scripted walk: %d friends on their way, %.0f s after leaving, %.0f of %.0f cm along"), People.Num(), Since, Distance, Length);
}

void ADPScriptedWalk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == 0 || State == 3)
	{
		SetActorTickEnabled(false);
		return;
	}
	if (!StillWanted())
	{
		Finish(false);       // the story has moved on
		return;
	}
	const float Length = Route->GetSplineLength();
	if (State == 1 && !bHold)
	{
		Distance = FMath::Min(Distance + WalkSpeed * DeltaSeconds, Length);
	}
	bHold = false;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	Dodges.SetNumZeroed(People.Num());
	for (int32 i = 0; i < People.Num(); ++i)
	{
		ADPStoryNPC* Person = People[i];
		if (!Person)
		{
			continue;
		}
		const float D = FMath::Clamp(Distance - i * Spacing, 0.f, Length);
		FVector At = Route->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		const FVector Ahead = Route->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		// round the player, not through him
		const FVector Flat = FVector(Ahead.X, Ahead.Y, 0.f).GetSafeNormal();
		if (State == 1 && Player && !Flat.IsNearlyZero())
		{
			bool bWait = false;
			Dodges[i] = DPStepAside(Person, Player, At, Flat, Dodges[i], DeltaSeconds, bWait);
			bHold |= bWait;
		}
		else
		{
			Dodges[i] = FMath::FInterpTo(Dodges[i], 0.f, DeltaSeconds, 4.f);
		}
		At += FVector(-Flat.Y, Flat.X, 0.f) * Dodges[i];
		// feet on whatever ground is there
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPScriptedWalk), false, Person);
		for (ADPStoryNPC* Other : People) { Query.AddIgnoredActor(Other); }
		if (GetWorld()->LineTraceSingleByChannel(Ground, At + FVector(0.f, 0.f, 400.f), At - FVector(0.f, 0.f, 1500.f), ECC_WorldStatic, Query))
		{
			At.Z = Ground.ImpactPoint.Z;
		}
		At.Z += Person->GetCapsuleComponent() ? Person->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
		Person->SetActorLocation(At);
		Person->SetActorRotation(FRotator(0.f, Ahead.Rotation().Yaw, 0.f));
	}
	if (State == 1 && Distance >= Length)
	{
		State = 2;
		WaitTime = 0.f;
		for (ADPStoryNPC* Person : People) { if (Person) { Person->ShowWalking(false); } }
	}
	else if (State == 2)
	{
		WaitTime += DeltaSeconds;
		if (WaitTime >= WaitAtStop)
		{
			Finish(true);
		}
	}
}

void ADPScriptedWalk::Finish(bool bWithBus)
{
	State = 3;
	SetActorTickEnabled(false);
	ADPBusStop* Stop = nullptr;
	if (bWithBus)
	{
		for (TActorIterator<ADPBusStop> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(BusStopTag)) { Stop = *It; break; }
		}
	}
	TArray<AActor*> Passengers;
	for (ADPStoryNPC* Person : People) { if (Person) { Passengers.Add(Person); } }
	if (!Stop || !Stop->RunBusForPassengers(Passengers))
	{
		// no stop in reach (or the player is using it): they are simply gone
		for (AActor* P : Passengers) { P->SetActorHiddenInGame(true); }
	}
	for (AActor* P : Passengers) { P->SetLifeSpan(30.f); }
	People.Reset();
}
