#include "World/DPGhostSpawnArea.h"

#include "Components/BoxComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMathLibrary.h"
#include "TimerManager.h"

ADPGhostSpawnArea::ADPGhostSpawnArea()
{
	PrimaryActorTick.bCanEverTick = false;
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(1500.f, 1500.f, 500.f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->ShapeColor = FColor(80, 255, 120);
	RootComponent = Area;
}

void ADPGhostSpawnArea::BeginPlay()
{
	Super::BeginPlay();
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->OnZoneStateChanged.AddDynamic(this, &ADPGhostSpawnArea::HandleZoneStateChanged);
		Progress->OnProgressLoaded.AddDynamic(this, &ADPGhostSpawnArea::HandleProgressLoaded);
	}
	Refresh();
}

void ADPGhostSpawnArea::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->OnZoneStateChanged.RemoveDynamic(this, &ADPGhostSpawnArea::HandleZoneStateChanged);
		Progress->OnProgressLoaded.RemoveDynamic(this, &ADPGhostSpawnArea::HandleProgressLoaded);
	}
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	Super::EndPlay(EndPlayReason);
}

bool ADPGhostSpawnArea::IsActive() const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && Progress->IsZoneHaunted(Zone) && GhostClass != nullptr;
}

int32 ADPGhostSpawnArea::GetAliveGhostCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<APawn>& Ghost : Alive)
	{
		Count += Ghost.IsValid() ? 1 : 0;
	}
	return Count;
}

void ADPGhostSpawnArea::HandleZoneStateChanged(EDPZone ChangedZone, EDPZoneState NewState)
{
	if (ChangedZone == Zone)
	{
		Refresh();
	}
}

void ADPGhostSpawnArea::HandleProgressLoaded()
{
	Refresh();
}

void ADPGhostSpawnArea::Refresh()
{
	if (IsActive())
	{
		TopUp();
	}
	else
	{
		GetWorldTimerManager().ClearTimer(RespawnTimer);
		ClearGhosts();
	}
}

void ADPGhostSpawnArea::TopUp()
{
	Alive.RemoveAll([](const TWeakObjectPtr<APawn>& Ghost) { return !Ghost.IsValid(); });
	int32 Attempts = MaxGhosts * 3;
	while (Alive.Num() < MaxGhosts && Attempts-- > 0)
	{
		SpawnOne();
	}
}

bool ADPGhostSpawnArea::SpawnOne()
{
	UWorld* World = GetWorld();
	if (!World || !GhostClass || !UDPProgressSubsystem::IsTutorialOver(this))
	{
		return false;      // (no ghosts in town during the tutorial)
	}
	const FVector Point = UKismetMathLibrary::RandomPointInBoundingBox(Area->GetComponentLocation(), Area->GetScaledBoxExtent());
	FVector Location = Point;
	FHitResult Hit;
	const FVector Top(Point.X, Point.Y, Area->GetComponentLocation().Z + Area->GetScaledBoxExtent().Z);
	const FVector Bottom(Point.X, Point.Y, Area->GetComponentLocation().Z - Area->GetScaledBoxExtent().Z - 5000.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DPGhostSpawn), false, this);
	if (World->LineTraceSingleByChannel(Hit, Top, Bottom, ECC_Visibility, Params))
	{
		Location = Hit.ImpactPoint + FVector(0.f, 0.f, SpawnHeightAboveGround);
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	APawn* Ghost = World->SpawnActor<APawn>(GhostClass, Location, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), SpawnParams);
	if (!Ghost)
	{
		return false;
	}
	if (!Ghost->GetController())
	{
		Ghost->SpawnDefaultController();
	}
	Ghost->OnDestroyed.AddDynamic(this, &ADPGhostSpawnArea::HandleGhostDestroyed);
	Alive.Add(Ghost);
	return true;
}

void ADPGhostSpawnArea::HandleGhostDestroyed(AActor* DestroyedActor)
{
	Alive.RemoveAll([DestroyedActor](const TWeakObjectPtr<APawn>& Ghost) { return !Ghost.IsValid() || Ghost.Get() == DestroyedActor; });
	if (IsActive() && !GetWorldTimerManager().IsTimerActive(RespawnTimer))
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &ADPGhostSpawnArea::TopUp, RespawnDelay, false);
	}
}

void ADPGhostSpawnArea::ClearGhosts()
{
	TArray<TWeakObjectPtr<APawn>> ToRemove = MoveTemp(Alive);
	Alive.Reset();
	for (TWeakObjectPtr<APawn>& Ghost : ToRemove)
	{
		if (APawn* Pawn = Ghost.Get())
		{
			Pawn->OnDestroyed.RemoveDynamic(this, &ADPGhostSpawnArea::HandleGhostDestroyed);
			if (AController* Controller = Pawn->GetController())
			{
				Controller->Destroy();
			}
			Pawn->Destroy();
		}
	}
}
