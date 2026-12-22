#include "Vehicles/DPFentonAssaultVehicle.h"

#include "Audio/SndGameSound.h"
#include "Camera/CameraComponent.h"
#include "Combat/DPCombatSubsystem.h"
#include "Combat/DPPlayerGuardSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DannyPhantom.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"
#include "World/DPCitizens.h"

namespace
{
	TSoftObjectPtr<UInputAction> DriveAction(const TCHAR* Name)
	{
		return TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(TEXT("/Game/ThirdPerson/Input/Actions/%s.%s"), Name, Name)));
	}
}

ADPFentonAssaultVehicle::ADPFentonAssaultVehicle()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/Objects/Vehicles/FentonAssaultVehicle/SM_FentonAssaultVehicle.SM_FentonAssaultVehicle"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BubbleMat(TEXT("/Game/Bosses/Technus/FX/MI_Shield_Technus.MI_Shield_Technus"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Jet(TEXT("/Game/FX/Vehicle/NS_CarJet.NS_CarJet"));
	// the drawn-in-code van body is not used: the model is the body (its wheels are part of it)
	for (UStaticMeshComponent* Part : { Body.Get(), Cabin.Get(), Windscreen.Get() }) { if (Part) { Part->SetVisibility(false); Part->SetHiddenInGame(true); } }
	for (UStaticMeshComponent* Wheel : Wheels) { Wheel->SetVisibility(false, true); Wheel->SetHiddenInGame(true, true); }
	for (UStaticMeshComponent* Lamp : HeadLamps) { Lamp->SetVisibility(false); }
	for (UStaticMeshComponent* Lamp : BrakeLamps) { Lamp->SetVisibility(false); }
	Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));
	Shell->SetupAttachment(Hull);
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Model.Succeeded()) { Shell->SetStaticMesh(Model.Object); }
	Bubble = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bubble"));
	Bubble->SetupAttachment(Hull);
	Bubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bubble->SetCastShadow(false);
	Bubble->SetVisibility(false);
	if (Sphere.Succeeded()) { Bubble->SetStaticMesh(Sphere.Object); }
	if (BubbleMat.Succeeded()) { Bubble->SetMaterial(0, BubbleMat.Object); }
	JetLeft = CreateDefaultSubobject<UNiagaraComponent>(TEXT("JetLeft"));
	JetLeft->SetupAttachment(Hull);
	JetLeft->SetAutoActivate(false);
	JetRight = CreateDefaultSubobject<UNiagaraComponent>(TEXT("JetRight"));
	JetRight->SetupAttachment(Hull);
	JetRight->SetAutoActivate(false);
	if (Jet.Succeeded()) { JetLeft->SetAsset(Jet.Object); JetRight->SetAsset(Jet.Object); }
	// heavy: slow to get going, fast on a straight, wide turns, sticks to the road, rides high
	TopSpeed = 1500.f;
	StraightTopSpeed = 2300.f;
	ReverseSpeed = 500.f;
	Acceleration = 620.f;
	BrakePower = 2000.f;
	Drag = 260.f;
	SteerSlow = 70.f;
	SteerFast = 30.f;
	Grip = 10.f;
	HandbrakeGrip = 3.f;
	RideHeight = 125.f;
	Arm->TargetArmLength = 1080.f;
	Arm->SetRelativeLocation(FVector(0.f, 0.f, 170.f));
	CarId = TEXT("FentonAssaultVehicle");
	RequiredMission = NAME_None;
	LockFlag = NAME_None;
	AppearsWithFlag = TEXT("AssaultVehicleUnlocked");
	Door->InteractTag = TEXT("Car_DriveFAV");
	Door->PromptText = NSLOCTEXT("Veh", "DriveFAV", "Drive the Fenton Assault Vehicle");
	Door->InteractRadius = 420.f;
	HornAction = DriveAction(TEXT("IA_Drive_Horn"));
	BoostAction = DriveAction(TEXT("IA_Drive_Boost"));
	ShieldAction = DriveAction(TEXT("IA_Drive_Shield"));
}

void ADPFentonAssaultVehicle::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FitToModel();
}

void ADPFentonAssaultVehicle::FitToModel()
{
	// none of the van drawn in code shows: the model is the whole vehicle
	TInlineComponentArray<UStaticMeshComponent*> Parts(this);
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part != Shell.Get() && Part != Bubble.Get() && Part != Cast<UStaticMeshComponent>(RouteMarks.Get())) { Part->SetVisibility(false); Part->SetHiddenInGame(true); }
	}
	const UStaticMesh* Mesh = Shell ? Shell->GetStaticMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	// the collision box and the model's place follow the model's size, so a new export fits by itself
	const FRotator Turn(0.f, MeshYaw, 0.f);
	const FBox Local = Mesh->GetBoundingBox();
	FBox Turned(ForceInit);
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector Corner((i & 1) ? Local.Max.X : Local.Min.X, (i & 2) ? Local.Max.Y : Local.Min.Y, (i & 4) ? Local.Max.Z : Local.Min.Z);
		Turned += Turn.RotateVector(Corner * MeshScale);
	}
	const FVector Size = Turned.GetSize();
	Hull->SetBoxExtent(FVector(Size.X * 0.46f, Size.Y * 0.46f, FMath::Clamp(Size.Z * 0.22f, 40.f, 70.f)));
	const FVector Middle = Turned.GetCenter();
	Shell->SetRelativeRotation(Turn);
	Shell->SetRelativeScale3D(FVector(MeshScale));
	Shell->SetRelativeLocation(FVector(-Middle.X, -Middle.Y, -RideHeight - Turned.Min.Z));
	const float Radius = FMath::Max3(Size.X, Size.Y, Size.Z) * 0.62f;
	Bubble->SetRelativeLocation(FVector(0.f, 0.f, -RideHeight + Size.Z * 0.45f));
	Bubble->SetRelativeScale3D(FVector(Radius / 50.f));
	const float Back = -Size.X * 0.5f;
	JetLeft->SetRelativeLocation(FVector(Back, Size.Y * 0.25f, -RideHeight + Size.Z * 0.35f));
	JetRight->SetRelativeLocation(FVector(Back, -Size.Y * 0.25f, -RideHeight + Size.Z * 0.35f));
	JetLeft->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	JetRight->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	HeadLight->SetRelativeLocation(FVector(Size.X * 0.5f + 10.f, 0.f, -RideHeight + Size.Z * 0.4f));
}

void ADPFentonAssaultVehicle::BeginPlay()
{
	Super::BeginPlay();
	FitToModel();
	BaseStraightTop = StraightTopSpeed;
	BaseFov = Camera ? Camera->FieldOfView : 90.f;
}

void ADPFentonAssaultVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}
	if (UInputAction* A = HornAction.LoadSynchronous()) { Input->BindAction(A, ETriggerEvent::Started, this, &ADPFentonAssaultVehicle::Horn); }
	if (UInputAction* A = BoostAction.LoadSynchronous()) { Input->BindAction(A, ETriggerEvent::Started, this, &ADPFentonAssaultVehicle::StartBoost); }
	if (UInputAction* A = ShieldAction.LoadSynchronous())
	{
		Input->BindAction(A, ETriggerEvent::Started, this, &ADPFentonAssaultVehicle::ShieldOn);
		Input->BindAction(A, ETriggerEvent::Completed, this, &ADPFentonAssaultVehicle::ShieldOff);
		Input->BindAction(A, ETriggerEvent::Canceled, this, &ADPFentonAssaultVehicle::ShieldOff);
	}
}

void ADPFentonAssaultVehicle::Horn()
{
	if (!bHorn)
	{
		return;
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarHorn"), GetActorLocation(), true);
	for (TActorIterator<ADPCitizen> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) < FMath::Square(1800.f)) { It->Startle(2.5f); }
	}
}

void ADPFentonAssaultVehicle::StartBoost()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bBoost || !IsDriven() || Now < BoostReadyAt)
	{
		return;
	}
	BoostLeft = BoostSeconds;
	BoostReadyAt = Now + BoostSeconds + BoostCooldown;
	JetLeft->Activate(true);
	JetRight->Activate(true);
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarBoost"), GetActorLocation(), true);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(0.35f); }
}

void ADPFentonAssaultVehicle::ShieldOn()
{
	bShieldHeld = true;
}

void ADPFentonAssaultVehicle::ShieldOff()
{
	bShieldHeld = false;
}

void ADPFentonAssaultVehicle::Tick(float DeltaSeconds)
{
	// the boost pushes before the car works out its speed this frame, and lifts its top speed while it lasts
	if (BoostLeft > 0.f)
	{
		BoostLeft -= DeltaSeconds;
		StraightTopSpeed = BaseStraightTop * 1.45f;
		Speed = FMath::Min(Speed + BoostPush * DeltaSeconds, StraightTopSpeed);
		if (BoostLeft <= 0.f)
		{
			JetLeft->Deactivate();
			JetRight->Deactivate();
		}
	}
	else if (BaseStraightTop > 0.f)
	{
		StraightTopSpeed = FMath::FInterpConstantTo(StraightTopSpeed, BaseStraightTop, DeltaSeconds, 600.f);
	}
	Super::Tick(DeltaSeconds);
	if (Camera)
	{
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, BoostLeft > 0.f ? BaseFov + 12.f : BaseFov, DeltaSeconds, 5.f));
	}
	// the shield: up while held and the meter lasts; ghosts can't touch him and are pushed off the bubble
	const bool bWantUp = bShield && bShieldHeld && IsDriven() && ShieldMeter > 0.f;
	if (bWantUp != bShieldUp)
	{
		bShieldUp = bWantUp;
		Bubble->SetVisibility(bShieldUp);
		if (bShieldUp) { UGameSoundLibrary::PlayGameSound(this, TEXT("CarShieldUp"), GetActorLocation(), true); }
	}
	ShieldMeter = FMath::Clamp(ShieldMeter + (bShieldUp ? -ShieldDrain : ShieldRefill) * DeltaSeconds, 0.f, 100.f);
	if (bShieldUp)
	{
		UDPPlayerGuardSubsystem::MakeSafe(this, 0.2f);
		const float Radius = Bubble->GetRelativeScale3D().X * 50.f;
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			ACharacter* Ghost = *It;
			if (Ghost->ActorHasTag(TEXT("Enemy")) && !Ghost->IsHidden() && FVector::Dist(Ghost->GetActorLocation(), GetActorLocation()) < Radius + 60.f)
			{
				const FVector Away = (Ghost->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
				Ghost->LaunchCharacter(Away * 900.f + FVector(0.f, 0.f, 300.f), true, true);
			}
		}
		Bubble->SetRelativeScale3D(Bubble->GetRelativeScale3D() * (1.f + 0.01f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.f)));
	}
	if (bShieldHeld && bShield && ShieldMeter <= 0.f && !bShieldUp)
	{
		bShieldHeld = false;      // ran dry: it drops, and has to be pressed again once it has refilled a little
		UGameSoundLibrary::PlayGameSound(this, TEXT("NoEffect"), GetActorLocation(), true);
	}
}

bool ADPFentonAssaultVehicle::RamThrough(AActor* Other)
{
	if (!bRam || !IsDriven() || FMath::Abs(GetSpeed()) < RamSpeed || !Other || !Other->ActorHasTag(TEXT("Enemy")))
	{
		return false;
	}
	Ram(Other, FMath::Abs(GetSpeed()) / 1500.f);
	return true;
}

void ADPFentonAssaultVehicle::OnBumped(AActor* Other, float IntoSpeed)
{
	if (!bRam || !Other || IntoSpeed < RamSpeed || !Other->GetRootComponent() || Other->GetRootComponent()->Mobility != EComponentMobility::Movable)
	{
		return;      // walls and buildings: just the usual bump
	}
	Ram(Other, IntoSpeed / 1500.f);
}

void ADPFentonAssaultVehicle::Ram(AActor* Other, float Strength)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (const float* Last = RammedAt.Find(Other); Last && Now - *Last < 1.f)
	{
		return;
	}
	RammedAt.Add(Other, Now);
	UDPCombatSubsystem::DealAttack(this, Other, TEXT("CarRam"), this);
	if (ACharacter* Char = Cast<ACharacter>(Other))
	{
		const FVector Side = FVector::CrossProduct(GetActorForwardVector(), FVector::UpVector) * (FVector::DotProduct(Other->GetActorLocation() - GetActorLocation(), FVector::CrossProduct(GetActorForwardVector(), FVector::UpVector)) >= 0.f ? 1.f : -1.f);
		Char->LaunchCharacter((GetActorForwardVector() * 0.6f + Side * 0.8f) * 1300.f * FMath::Clamp(Strength, 0.5f, 1.5f) + FVector(0.f, 0.f, 500.f), true, true);
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarRam"), Other->GetActorLocation(), true);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(FMath::Clamp(Strength, 0.3f, 1.f)); }
	UE_LOG(LogDannyPhantom, Log, TEXT("Assault vehicle rammed %s"), *Other->GetName());
}
