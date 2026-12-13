#include "World/DPCarry.h"
#include "Audio/SndGameSound.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

ADPCarryItem::ADPCarryItem()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Mesh->SetStaticMesh(Cube.Object); }
	Mesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 0.5f));
	Mesh->SetMobility(EComponentMobility::Movable);
	RootComponent = Mesh;
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("CarryItem");
	Interactable->PromptText = NSLOCTEXT("DP", "PickUp", "Pick up");
	Interactable->InteractRadius = 220.f;
}

void ADPCarryItem::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPCarryItem::HandleUsed);
}

bool ADPCarryItem::IsCarriedBy(const AActor* Who) const
{
	const AActor* Holder = Carrier.Get();
	return Who != nullptr && Holder == Who;
}

ADPCarryItem* ADPCarryItem::GetCarried(const AActor* Player)
{
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ADPCarryItem> It(World); It; ++It)
	{
		if (It->IsCarriedBy(Player)) { return *It; }
	}
	return nullptr;
}

void ADPCarryItem::HandleUsed(AActor* Interactor)
{
	ACharacter* Who = Cast<ACharacter>(Interactor);
	if (!Who || Carrier.IsValid() || bDelivered || GetCarried(Who))
	{
		return;
	}
	Carrier = Who;
	UGameSoundLibrary::PlayGameSound(this, TEXT("CratePickUp"), GetActorLocation(), true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Interactable->Deactivate();
	if (!bTipShown && !TipOnPickup.IsEmpty())
	{
		bTipShown = true;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this)) { Missions->ShowTip(TipOnPickup, 9.f); }
	}
}

void ADPCarryItem::PutDown()
{
	if (ACharacter* Who = Carrier.Get())
	{
		FVector Spot = Who->GetActorLocation() + Who->GetActorForwardVector() * 90.f;
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPCarryDrop), false, this);
		Query.AddIgnoredActor(Who);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 60.f), Spot - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query))
		{
			Spot = Ground.ImpactPoint + FVector(0.f, 0.f, 26.f);
		}
		SetActorLocation(Spot);
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("CratePutDown"), GetActorLocation(), true);
	Carrier = nullptr;
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Interactable->Activate(true);
}

void ADPCarryItem::Deliver(const FVector& Where, const FRotator& Facing)
{
	Carrier = nullptr;
	bDelivered = true;
	SetActorLocationAndRotation(Where, Facing);
	UGameSoundLibrary::PlayGameSound(this, TEXT("CratePutDown"), Where, true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Interactable->Deactivate();
}

void ADPCarryItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ACharacter* Who = Carrier.Get())
	{
		// rides in front of him at waist height
		SetActorLocationAndRotation(Who->GetActorLocation() + Who->GetActorForwardVector() * 62.f + FVector(0.f, 0.f, 12.f), FRotator(0.f, Who->GetActorRotation().Yaw, 0.f));
		const FBoolProperty* Ghost = FindFProperty<FBoolProperty>(Who->GetClass(), TEXT("GoneGhost?"));
		const bool bGhost = Ghost && Ghost->GetPropertyValue_InContainer(Who);
		const bool bFlying = Who->GetCharacterMovement() && Who->GetCharacterMovement()->MovementMode == MOVE_Flying;
		if (bGhost || bFlying)
		{
			PutDown();      // crates are carried on foot, as Danny
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				Missions->ShowTip(NSLOCTEXT("DP", "CarryDropped", "You put it down. Carrying only works on foot, as Danny Fenton."), 5.f);
			}
		}
		return;
	}
	// twice a second: is it its mission, and is it its step?
	StateTimer -= DeltaSeconds;
	if (StateTimer > 0.f)
	{
		return;
	}
	StateTimer = 0.5f;
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const bool bShow = OnlyDuringMissions.Num() == 0 || (Active && OnlyDuringMissions.Contains(Active->MissionId));
	SetActorHiddenInGame(!bShow);
	SetActorEnableCollision(bShow);
	const bool bStep = bShow && !bDelivered && (ObjectiveTag.IsNone() || (Missions && Missions->IsCurrentObjective(EDPObjectiveType::Custom, ObjectiveTag)));
	if (bStep != Interactable->IsActive()) { Interactable->SetActive(bStep); }
}

// ---- ADPCarrySpot ----------------------------------------------------------------------------------------------

ADPCarrySpot::ADPCarrySpot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(60.f, 120.f, 10.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->ShapeColor = FColor(255, 200, 40);
	RootComponent = Box;
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("CarrySpot");
	Interactable->PromptText = NSLOCTEXT("DP", "PutDown", "Put it down here");
	Interactable->InteractRadius = 260.f;
}

void ADPCarrySpot::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPCarrySpot::HandleUsed);
	Interactable->Deactivate();
}

void ADPCarrySpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const ADPCarryItem* Item = ADPCarryItem::GetCarried(Player);
	const bool bUse = Item && Item->ObjectiveTag == ObjectiveTag;      // only usable with the right thing in hand
	if (bUse != Interactable->IsActive()) { Interactable->SetActive(bUse); }
}

void ADPCarrySpot::HandleUsed(AActor* Interactor)
{
	ADPCarryItem* Item = ADPCarryItem::GetCarried(Interactor);
	if (!Item || Item->ObjectiveTag != ObjectiveTag)
	{
		return;
	}
	const FVector Where = GetActorLocation() + GetActorRightVector() * (Delivered - 1) * 75.f + FVector(0.f, 0.f, 26.f);
	Item->Deliver(Where, GetActorRotation());
	++Delivered;
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ObjectiveTag, 1);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Carried item set down (%d)"), Delivered);
}
