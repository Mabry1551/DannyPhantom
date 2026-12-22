#include "Vehicles/VehDrivableCar.h"
#include "Audio/SndGameSound.h"

#include "Camera/CameraComponent.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionActors.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPPlayerInteractComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"
#include "World/DPCitizens.h"
#include "World/DPEpisodeSystems.h"
#include "World/DPTraffic.h"

namespace
{
	const float WheelBase = 130.f;      // middle of the car to an axle
	const float Track = 92.f;           // middle of the car to a wheel, sideways
	const float WheelRadius = 32.f;

	bool ReadBool(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}

	void CallIfThere(UObject* Object, const TCHAR* Name)
	{
		UFunction* Fn = Object ? Object->FindFunction(Name) : nullptr;
		if (Fn && Fn->NumParms == 0) { Object->ProcessEvent(Fn, nullptr); }
	}

	TSoftObjectPtr<UInputAction> ActionAt(const TCHAR* Name)
	{
		return TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(TEXT("/Game/ThirdPerson/Input/Actions/%s.%s"), Name, Name)));
	}
}

AVehDrivableCar::AVehDrivableCar()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	AutoPossessAI = EAutoPossessAI::Disabled;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// what the car bumps into things with: raised off the road so kerbs and slopes pass under it
	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	Hull->SetBoxExtent(FVector(215.f, 92.f, 45.f));
	Hull->SetCollisionProfileName(TEXT("Pawn"));
	Hull->SetGenerateOverlapEvents(true);
	Hull->SetCanEverAffectNavigation(false);
	RootComponent = Hull;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Hull);
	Body->SetStaticMesh(Cube.Object);
	Body->SetRelativeLocation(FVector(-15.f, 0.f, 8.f));          // a tall van body
	Body->SetRelativeScale3D(FVector(3.9f, 1.84f, 1.55f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Cabin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabin"));
	Cabin->SetupAttachment(Hull);
	Cabin->SetStaticMesh(Cube.Object);
	Cabin->SetRelativeLocation(FVector(178.f, 0.f, -18.f));        // the green cab at the front, like the stakeout van
	Cabin->SetRelativeScale3D(FVector(0.8f, 1.8f, 1.05f));
	Cabin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Windscreen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Windscreen"));
	Windscreen->SetupAttachment(Hull);
	Windscreen->SetStaticMesh(Cube.Object);
	Windscreen->SetRelativeLocation(FVector(176.f, 0.f, 48.f));
	Windscreen->SetRelativeScale3D(FVector(0.7f, 1.7f, 0.42f));
	Windscreen->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const FVector Spots[4] = { FVector(WheelBase, Track, -73.f), FVector(WheelBase, -Track, -73.f), FVector(-WheelBase, Track, -73.f), FVector(-WheelBase, -Track, -73.f) };
	for (int32 i = 0; i < 4; ++i)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("WheelPivot%d"), i));
		Pivot->SetupAttachment(Hull);
		Pivot->SetRelativeLocation(Spots[i]);
		WheelPivots.Add(Pivot);
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), i));
		Wheel->SetupAttachment(Pivot);
		Wheel->SetStaticMesh(Cylinder.Object);
		Wheel->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
		Wheel->SetRelativeScale3D(FVector(0.64f, 0.64f, 0.22f));
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels.Add(Wheel);
		// a pale block through each wheel, so you can see it spin
		UStaticMeshComponent* Spoke = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Spoke%d"), i));
		Spoke->SetupAttachment(Wheel);
		Spoke->SetStaticMesh(Cube.Object);
		Spoke->SetRelativeLocation(FVector(24.f, 0.f, 0.f));
		Spoke->SetRelativeScale3D(FVector(0.3f, 0.3f, 1.12f));
		Spoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? 62.f : -62.f;
		UStaticMeshComponent* Head = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("HeadLamp%d"), i));
		Head->SetupAttachment(Hull);
		Head->SetStaticMesh(Cube.Object);
		Head->SetRelativeLocation(FVector(211.f, Side, -25.f));
		Head->SetRelativeScale3D(FVector(0.04f, 0.36f, 0.2f));
		Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Head->SetCastShadow(false);
		HeadLamps.Add(Head);
		UStaticMeshComponent* Tail = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("BrakeLamp%d"), i));
		Tail->SetupAttachment(Hull);
		Tail->SetStaticMesh(Cube.Object);
		Tail->SetRelativeLocation(FVector(-211.f, Side, -25.f));
		Tail->SetRelativeScale3D(FVector(0.04f, 0.36f, 0.16f));
		Tail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tail->SetCastShadow(false);
		BrakeLamps.Add(Tail);
	}
	HeadLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadLight"));
	HeadLight->SetupAttachment(Hull);
	HeadLight->SetRelativeLocation(FVector(220.f, 0.f, -10.f));
	HeadLight->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
	HeadLight->SetIntensity(90000.f);
	HeadLight->SetOuterConeAngle(38.f);
	HeadLight->SetInnerConeAngle(22.f);
	HeadLight->SetAttenuationRadius(3200.f);
	HeadLight->SetCastShadows(false);
	HeadLight->SetVisibility(false);

	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(Hull);
	Arm->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Arm->TargetArmLength = 780.f;
	Arm->bUsePawnControlRotation = true;
	Arm->bInheritPitch = true;
	Arm->bInheritYaw = true;
	Arm->bInheritRoll = false;
	Arm->bEnableCameraLag = true;
	Arm->CameraLagSpeed = 9.f;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Arm);

	Door = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Door"));
	Door->InteractTag = TEXT("Car_Drive");
	Door->PromptText = NSLOCTEXT("Veh", "Drive", "Drive");
	Door->InteractRadius = 340.f;

	RouteMarks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RouteMarks"));
	RouteMarks->SetupAttachment(Hull);
	RouteMarks->SetUsingAbsoluteLocation(true);
	RouteMarks->SetUsingAbsoluteRotation(true);
	RouteMarks->SetUsingAbsoluteScale(true);
	RouteMarks->SetStaticMesh(Cube.Object);
	RouteMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RouteMarks->SetCastShadow(false);

	DrivingContext = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/IMC_Driving.IMC_Driving")));
	ThrottleAction = ActionAt(TEXT("IA_Drive_Throttle"));
	BrakeAction = ActionAt(TEXT("IA_Drive_Brake"));
	SteerAction = ActionAt(TEXT("IA_Drive_Steer"));
	SteerLeftAction = ActionAt(TEXT("IA_Drive_SteerLeft"));
	SteerRightAction = ActionAt(TEXT("IA_Drive_SteerRight"));
	HandbrakeAction = ActionAt(TEXT("IA_Drive_Handbrake"));
	ExitAction = ActionAt(TEXT("IA_Interact"));
}

bool AVehDrivableCar::IsPlayerDriving(const UObject* WorldContextObject)
{
	return Cast<AVehDrivableCar>(UGameplayStatics::GetPlayerPawn(WorldContextObject, 0)) != nullptr;
}

void AVehDrivableCar::BeginPlay()
{
	Super::BeginPlay();
	auto Load = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/Placeholder/MI_PH_%s.MI_PH_%s"), Name, Name)); };
	if (UMaterialInterface* M = BodyPaint ? BodyPaint.Get() : Load(TEXT("White"))) { Body->SetMaterial(0, M); }
	if (UMaterialInterface* M = Load(TEXT("Green"))) { Cabin->SetMaterial(0, M); }
	if (UMaterialInterface* M = Load(TEXT("Glass"))) { Windscreen->SetMaterial(0, M); }
	UMaterialInterface* Tyre = Load(TEXT("Asphalt"));
	UMaterialInterface* Pale = Load(TEXT("White"));
	for (UStaticMeshComponent* W : Wheels)
	{
		if (!W) { continue; }
		if (Tyre) { W->SetMaterial(0, Tyre); }
		TArray<USceneComponent*> Kids;
		W->GetChildrenComponents(false, Kids);
		for (USceneComponent* K : Kids) { if (UStaticMeshComponent* S = Cast<UStaticMeshComponent>(K)) { if (Pale) { S->SetMaterial(0, Pale); } } }
	}
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash"));
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Lamp = i < 2 ? HeadLamps[i].Get() : BrakeLamps[i - 2].Get();
		UMaterialInstanceDynamic* D = (Glow && Lamp) ? UMaterialInstanceDynamic::Create(Glow, this) : nullptr;
		if (D)
		{
			D->SetVectorParameterValue(TEXT("Colour"), i < 2 ? FLinearColor(1.f, 0.95f, 0.75f) : FLinearColor(1.f, 0.05f, 0.03f));
			D->SetScalarParameterValue(TEXT("Strength"), 0.5f);
			Lamp->SetMaterial(0, D);
		}
		LampGlows.Add(D);
	}
	if (Glow)
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, this);
		D->SetVectorParameterValue(TEXT("Colour"), FLinearColor(0.15f, 1.f, 0.55f));
		D->SetScalarParameterValue(TEXT("Strength"), 4.f);
		RouteMarks->SetMaterial(0, D);
	}
	RouteMarks->SetWorldTransform(FTransform::Identity);
	Door->OnInteracted.AddDynamic(this, &AVehDrivableCar::HandleDoor);

	Home = GetActorTransform();
	if (const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		FTransform Saved;
		if (Progress->GetVehicleSpot(CarId, Saved))
		{
			SetActorTransform(Saved, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	Yaw = GetActorRotation().Yaw;
	SnapToGround(0.f, true);
	RefreshInWorld();
	FTimerHandle Watch;
	GetWorldTimerManager().SetTimer(Watch, this, &AVehDrivableCar::RefreshInWorld, 0.5f, true);
}

bool AVehDrivableCar::IsInWorld() const
{
	if (Driver.IsValid())
	{
		return true;
	}
	// in its story missions Dad has the van: it is at the kerb by day and away at the stakeout on the night steps
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (Active && StoryMissions.Contains(Active->MissionId))
	{
		FDPObjective Step;
		return !(Missions->GetCurrentObjective(Step) && Step.bNight);
	}
	return HasKeys();
}

bool AVehDrivableCar::HasKeys() const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return AppearsWithFlag.IsNone() || (Progress && Progress->HasStoryFlag(AppearsWithFlag));
}

// Hidden, untouchable and unusable until Dad has handed over the keys.
void AVehDrivableCar::RefreshInWorld()
{
	const bool bThere = IsInWorld();
	if (Door && Door->IsActive() != (bThere && HasKeys())) { Door->SetActive(bThere && HasKeys()); }
	if (bThere == bShownInWorld)
	{
		return;
	}
	bShownInWorld = bThere;
	UE_LOG(LogTemp, Log, TEXT("Drivable car %s: %s (needs story flag %s)"), *CarId.ToString(), bThere ? TEXT("in the world") : TEXT("hidden"), *AppearsWithFlag.ToString());
	SetActorHiddenInGame(!bThere);
	SetActorEnableCollision(bThere);
	Door->SetActive(bThere && HasKeys());        // seen in a story mission before the keys: there, but not drivable
	if (bThere) { SnapToGround(0.f, true); }
}

float AVehDrivableCar::DistanceFromHome() const
{
	return FVector::Dist2D(GetActorLocation(), Home.GetLocation());
}

void AVehDrivableCar::ReturnHome()
{
	if (Driver.IsValid())
	{
		return;
	}
	SetActorTransform(Home, false, nullptr, ETeleportType::TeleportPhysics);
	Yaw = Home.Rotator().Yaw;
	Speed = 0.f;
	Velocity = FVector::ZeroVector;
	SnapToGround(0.f, true);
	SaveSpot();
	UE_LOG(LogDannyPhantom, Log, TEXT("Car %s brought home"), *CarId.ToString());
}

void AVehDrivableCar::SaveSpot() const
{
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->SetVehicleSpot(CarId, GetActorTransform());
	}
}

void AVehDrivableCar::Say(FName Scene) const
{
	const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr)
	{
		Dialogue->PlayDialogue(Scene);
	}
}

bool AVehDrivableCar::IsLocked(FName& WhyScene) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (Progress && !RequiredMission.IsNone() && !Progress->IsMissionComplete(RequiredMission))
	{
		WhyScene = TEXT("Car_NotYet");
		return true;
	}
	WhyScene = TEXT("Car_Locked");
	if (Progress && !LockFlag.IsNone() && Progress->HasStoryFlag(LockFlag))
	{
		return true;
	}
	if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		if (Missions->IsCutscenePlaying())
		{
			return true;
		}
		FDPObjective Objective;
		if (Missions->GetCurrentObjective(Objective) && (Objective.bNoDriving || Objective.Type == EDPObjectiveType::DefeatGhosts))
		{
			return true;       // this step is to be done on foot or in the air, or it is a fight
		}
	}
	return false;
}

// ---- Getting in and out ----------------------------------------------------------------------------------------

void AVehDrivableCar::HandleDoor(AActor* Interactor)
{
	ACharacter* Who = Cast<ACharacter>(Interactor);
	if (Driver.IsValid() || !Who || !Cast<APlayerController>(Who->GetController()))
	{
		return;
	}
	if (ReadBool(Who, TEXT("GoneGhost?")))
	{
		Say(TEXT("Car_Ghost"));
		return;
	}
	FName Why;
	if (IsLocked(Why))
	{
		Say(Why);
		return;
	}
	PendingDriver = Who;
	GetWorldTimerManager().SetTimerForNextTick(this, &AVehDrivableCar::BeginDrive);      // not from inside his own button press
}

void AVehDrivableCar::BeginDrive()
{
	ACharacter* Who = PendingDriver.Get();
	APlayerController* PC = Who ? Cast<APlayerController>(Who->GetController()) : nullptr;
	PendingDriver = nullptr;
	if (!PC || Driver.IsValid())
	{
		return;
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarDoorIn"), GetActorLocation(), true);
	Driver = Who;
	if (UDPPlayerInteractComponent* Hands = Who->FindComponentByClass<UDPPlayerInteractComponent>())
	{
		Hands->SetSuspended(true);
	}
	if (UCharacterMovementComponent* Move = Who->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	Who->SetActorEnableCollision(false);
	Who->SetActorHiddenInGame(true);
	Who->AttachToActor(this, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Who->SetActorRelativeLocation(FVector(-20.f, 0.f, 30.f));
	// friends who are walking with him ride along
	Riders.Reset();
	for (TActorIterator<ADPStoryNPC> It(GetWorld()); It; ++It)
	{
		if (It->IsFollowingPlayer() && !It->IsHidden())
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
			Riders.Add(*It);
		}
	}
	Yaw = GetActorRotation().Yaw;
	Speed = 0.f;
	Velocity = FVector::ZeroVector;
	bWantExit = false;
	LookIdle = 10.f;
	Door->Deactivate();
	PC->Possess(this);
	PC->SetControlRotation(FRotator(-12.f, Yaw, 0.f));
	UE_LOG(LogDannyPhantom, Log, TEXT("Driving %s (%d riding along)"), *CarId.ToString(), Riders.Num());
}

void AVehDrivableCar::RequestExit()
{
	if (Driver.IsValid())
	{
		bWantExit = true;      // it brakes first; he steps out once it has all but stopped
	}
}

bool AVehDrivableCar::GroundAt(const FVector& Point, float& OutZ) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(VehGround), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Point + FVector(0.f, 0.f, 260.f), Point - FVector(0.f, 0.f, 600.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

FVector AVehDrivableCar::FindExitSpot(const ACharacter* Who) const
{
	const FVector Loc = GetActorLocation();
	const FRotator Flat(0.f, Yaw, 0.f);
	const FVector F = Flat.Vector();
	const FVector R = FRotationMatrix(Flat).GetUnitAxis(EAxis::Y);
	const float Half = Who ? Who->GetSimpleCollisionHalfHeight() : 90.f;
	const float Radius = Who ? Who->GetSimpleCollisionRadius() : 40.f;
	// the driver's door first, then the other side, then behind, then further out
	const FVector Tries[8] = { -R * 190.f, R * 190.f, -F * 340.f, F * 340.f, -R * 300.f, R * 300.f, -F * 460.f - R * 120.f, F * 460.f + R * 120.f };
	FCollisionQueryParams Query(SCENE_QUERY_STAT(VehExit), false, this);
	if (Who) { Query.AddIgnoredActor(Who); }
	for (const FVector& Offset : Tries)
	{
		FVector Spot = Loc + Offset;
		float Z = 0.f;
		if (!GroundAt(Spot, Z))
		{
			continue;
		}
		Spot.Z = Z + Half + 4.f;
		if (!GetWorld()->OverlapBlockingTestByChannel(Spot + FVector(0.f, 0.f, 6.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Query))
		{
			return Spot;
		}
	}
	return Loc + FVector(0.f, 0.f, 150.f + Half);       // boxed in on every side: out through the roof
}

void AVehDrivableCar::DoExit()
{
	ACharacter* Who = Driver.Get();
	APlayerController* PC = Cast<APlayerController>(GetController());
	const FVector Spot = FindExitSpot(Who);
	Driver = nullptr;
	bWantExit = false;
	Speed = 0.f;
	UGameSoundLibrary::PlayGameSound(this, TEXT("CarDoorOut"), GetActorLocation(), true);
	Velocity = FVector::ZeroVector;
	RouteMarks->ClearInstances();
	if (Who)
	{
		Who->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Who->SetActorLocationAndRotation(Spot, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Who->SetActorHiddenInGame(false);
		Who->SetActorEnableCollision(true);
		if (UCharacterMovementComponent* Move = Who->GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Walking);
			Move->Velocity = FVector::ZeroVector;
		}
		if (PC)
		{
			PC->Possess(Who);
			PC->SetControlRotation(FRotator(-10.f, Yaw, 0.f));
		}
		CallIfThere(Who, TEXT("WalkingControls"));       // the character Blueprint's own camera and turning set-up for being on foot
		if (UDPPlayerInteractComponent* Hands = Who->FindComponentByClass<UDPPlayerInteractComponent>())
		{
			Hands->SetSuspended(false);
			Hands->RebindInput();         // being driven by a new input component: its buttons have to be hooked up again
		}
	}
	const FVector Back = -FRotator(0.f, Yaw, 0.f).Vector();
	int32 n = 0;
	for (const TWeakObjectPtr<AActor>& Weak : Riders)
	{
		if (AActor* Rider = Weak.Get())
		{
			FVector Place = Spot + Back * 130.f * (n + 1);
			float Z = 0.f;
			if (GroundAt(Place, Z)) { Place.Z = Z + Rider->GetSimpleCollisionHalfHeight() + 4.f; }
			Rider->SetActorLocation(Place, false, nullptr, ETeleportType::TeleportPhysics);
			Rider->SetActorHiddenInGame(false);
			Rider->SetActorEnableCollision(true);
			++n;
		}
	}
	Riders.Reset();
	Door->Activate();
	SaveSpot();
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->SetInteractPrompt(FText::GetEmpty());
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Got out of %s"), *CarId.ToString());
}

// ---- Input -------------------------------------------------------------------------------------------------------

void AVehDrivableCar::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	bHaveActions = false;
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}
	if (UInputAction* Exit = ExitAction.LoadSynchronous())
	{
		Input->BindAction(Exit, ETriggerEvent::Started, this, &AVehDrivableCar::RequestExit);
	}
	UInputAction* Needed[3] = { ThrottleAction.LoadSynchronous(), BrakeAction.LoadSynchronous(), SteerAction.LoadSynchronous() };
	if (Needed[0] && Needed[1] && Needed[2] && DrivingContext.LoadSynchronous())
	{
		for (UInputAction* A : Needed) { Input->BindActionValue(A); }
		for (const TSoftObjectPtr<UInputAction>& Soft : { SteerLeftAction, SteerRightAction, HandbrakeAction })
		{
			if (UInputAction* A = Soft.LoadSynchronous()) { Input->BindActionValue(A); }
		}
		bHaveActions = true;
	}
}

void AVehDrivableCar::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	const APlayerController* PC = Cast<APlayerController>(NewController);
	const ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Sub = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr)
	{
		if (UInputMappingContext* Context = DrivingContext.LoadSynchronous()) { Sub->AddMappingContext(Context, 10); }
	}
}

void AVehDrivableCar::UnPossessed()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Sub = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr)
	{
		if (UInputMappingContext* Context = DrivingContext.LoadSynchronous()) { Sub->RemoveMappingContext(Context); }
	}
	Super::UnPossessed();
}

void AVehDrivableCar::ReadInput(float& Throttle, float& Brake, float& Steer, bool& bHandbrake) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (bHaveActions && Input)
	{
		auto Value = [Input](const TSoftObjectPtr<UInputAction>& Soft) { const UInputAction* A = Soft.Get(); return A ? Input->GetBoundActionValue(A).Get<float>() : 0.f; };
		Throttle = Value(ThrottleAction);
		Brake = Value(BrakeAction);
		Steer = Value(SteerAction) + (Value(SteerRightAction) > 0.5f ? 1.f : 0.f) - (Value(SteerLeftAction) > 0.5f ? 1.f : 0.f);
		bHandbrake = Value(HandbrakeAction) > 0.5f;
	}
	else if (PC)
	{
		// the driving input files are missing: read the usual keys directly so the car still works
		Throttle = FMath::Max(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis), PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f);
		Brake = FMath::Max(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis), PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
		Steer = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX) + (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
		bHandbrake = PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
	}
	Throttle = FMath::Clamp(Throttle, 0.f, 1.f);
	Brake = FMath::Clamp(Brake, 0.f, 1.f);
	Steer = FMath::Clamp(FMath::Abs(Steer) < 0.12f ? 0.f : Steer, -1.f, 1.f);
}

// Free look on the right stick or mouse; left alone for a moment while moving, the camera swings back behind the car.
void AVehDrivableCar::TurnCamera(float DeltaSeconds)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	float MouseX = 0.f, MouseY = 0.f;
	PC->GetInputMouseDelta(MouseX, MouseY);
	const float StickX = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	const float StickY = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	const float TurnYaw = (FMath::Abs(StickX) > 0.15f ? StickX * 150.f * DeltaSeconds : 0.f) + MouseX * 0.35f;
	const float TurnPitch = (FMath::Abs(StickY) > 0.15f ? StickY * 90.f * DeltaSeconds : 0.f) + MouseY * 0.3f;
	FRotator View = PC->GetControlRotation();
	View.Pitch = FRotator::NormalizeAxis(View.Pitch);
	if (FMath::Abs(TurnYaw) > 0.001f || FMath::Abs(TurnPitch) > 0.001f)
	{
		LookIdle = 0.f;
		View.Yaw += TurnYaw;
		View.Pitch = FMath::Clamp(View.Pitch + TurnPitch, -55.f, 20.f);
	}
	else
	{
		LookIdle += DeltaSeconds;
		if (LookIdle > 1.2f && FMath::Abs(Speed) > 150.f)
		{
			const float Behind = Speed >= 0.f ? Yaw : Yaw + 180.f;
			View = FMath::RInterpTo(View, FRotator(-12.f, Behind, 0.f), DeltaSeconds, 2.5f);
		}
	}
	View.Roll = 0.f;
	PC->SetControlRotation(View);
}

// ---- Driving -------------------------------------------------------------------------------------------------------

void AVehDrivableCar::SnapToGround(float DeltaSeconds, bool bInstant)
{
	const FVector Loc = GetActorLocation();
	const FRotator Flat(0.f, Yaw, 0.f);
	const FVector F = Flat.Vector();
	const FVector R = FRotationMatrix(Flat).GetUnitAxis(EAxis::Y);
	const FVector Feet[4] = { Loc + F * WheelBase + R * Track, Loc + F * WheelBase - R * Track, Loc - F * WheelBase + R * Track, Loc - F * WheelBase - R * Track };
	float H[4] = { 0.f, 0.f, 0.f, 0.f };
	bool bOk[4];
	int32 Found = 0;
	float Sum = 0.f;
	for (int32 i = 0; i < 4; ++i)
	{
		bOk[i] = GroundAt(Feet[i], H[i]);
		if (bOk[i]) { ++Found; Sum += H[i]; }
	}
	if (Found == 0)
	{
		return;       // nothing under it (off the edge of the world): stay level
	}
	const float Mean = Sum / Found;
	for (int32 i = 0; i < 4; ++i) { if (!bOk[i]) { H[i] = Mean; } }
	const float WantZ = Mean + RideHeight;
	const float WantPitch = FMath::RadiansToDegrees(FMath::Atan2((H[0] + H[1]) * 0.5f - (H[2] + H[3]) * 0.5f, WheelBase * 2.f));
	const float WantRoll = FMath::RadiansToDegrees(FMath::Atan2((H[1] + H[3]) * 0.5f - (H[0] + H[2]) * 0.5f, Track * 2.f));
	const float Z = bInstant ? WantZ : FMath::FInterpTo(Loc.Z, WantZ, DeltaSeconds, 14.f);
	Pitch = bInstant ? WantPitch : FMath::FInterpTo(Pitch, WantPitch, DeltaSeconds, 8.f);
	Roll = bInstant ? WantRoll : FMath::FInterpTo(Roll, WantRoll, DeltaSeconds, 8.f);
	SetActorLocationAndRotation(FVector(Loc.X, Loc.Y, Z), FRotator(Pitch, Yaw, Roll), false, nullptr, ETeleportType::TeleportPhysics);
}

void AVehDrivableCar::UpdateLooks(float DeltaSeconds, float Brake, bool bHandbrake, float Steer)
{
	WheelSpin = FMath::Fmod(WheelSpin + Speed * DeltaSeconds / WheelRadius, 2.f * PI);
	SteerLook = FMath::FInterpTo(SteerLook, Steer * 30.f, DeltaSeconds, 10.f);
	const FQuat Spin = FQuat(FVector::RightVector, WheelSpin) * FRotator(0.f, 0.f, 90.f).Quaternion();
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		if (Wheels[i]) { Wheels[i]->SetRelativeRotation(Spin); }
		if (i < 2 && WheelPivots.IsValidIndex(i) && WheelPivots[i]) { WheelPivots[i]->SetRelativeRotation(FRotator(0.f, SteerLook, 0.f)); }
	}
	const UDPNightSubsystem* Night = GetWorld()->GetSubsystem<UDPNightSubsystem>();
	const bool bNight = Night && Night->IsNight();
	const bool bBraking = Driver.IsValid() && (Brake > 0.05f || bHandbrake);
	for (int32 i = 0; i < LampGlows.Num(); ++i)
	{
		if (LampGlows[i]) { LampGlows[i]->SetScalarParameterValue(TEXT("Strength"), i < 2 ? (bNight ? 7.f : 0.5f) : (bBraking ? 8.f : (bNight ? 1.5f : 0.4f))); }
	}
	HeadLight->SetVisibility(bNight);
}

void AVehDrivableCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	const bool bDriven = Driver.IsValid() && Cast<APlayerController>(GetController()) != nullptr;
	if (!bDriven && FMath::Abs(Speed) < 1.f && Velocity.SizeSquared2D() < 1.f)
	{
		UpdateLooks(DeltaSeconds, 0.f, false, 0.f);
		return;       // parked
	}
	float Throttle = 0.f, Brake = 0.f, Steer = 0.f;
	bool bHandbrake = false;
	if (bDriven)
	{
		ReadInput(Throttle, Brake, Steer, bHandbrake);
		TurnCamera(DeltaSeconds);
		FName Why;
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		if (Missions && Missions->IsCutscenePlaying())
		{
			DoExit();       // the story needs him on his feet now
			return;
		}
		if (IsLocked(Why))
		{
			bWantExit = true;
		}
	}
	if (bWantExit)
	{
		Throttle = 0.f;
		Brake = 1.f;
		bHandbrake = true;
	}

	// engine, brakes and coasting
	StraightTime = (FMath::Abs(Steer) < 0.1f && Throttle > 0.5f) ? StraightTime + DeltaSeconds : 0.f;
	const float Top = StraightTime > 2.f ? StraightTopSpeed : TopSpeed;
	if (Throttle > 0.01f)
	{
		Speed += (Speed < -30.f ? BrakePower : Acceleration * FMath::Max(0.08f, 1.f - Speed / Top)) * Throttle * DeltaSeconds;
	}
	if (Brake > 0.01f)
	{
		Speed = Speed > 30.f ? FMath::Max(Speed - BrakePower * Brake * DeltaSeconds, 0.f) : (bWantExit ? 0.f : FMath::Max(Speed - Acceleration * 0.7f * Brake * DeltaSeconds, -ReverseSpeed));
	}
	if (Throttle <= 0.01f && Brake <= 0.01f)
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, Drag);
	}
	if (bHandbrake)
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, 1500.f);
	}
	Speed = FMath::Clamp(Speed, -ReverseSpeed, StraightTopSpeed);

	// people in the way: never run anyone over. Brake so it stops short, and they hurry off.
	const FVector Loc = GetActorLocation();
	if (FMath::Abs(Speed) > 40.f)
	{
		const FVector Way = FRotator(0.f, Yaw, 0.f).Vector() * (Speed >= 0.f ? 1.f : -1.f);
		const float Reach = 140.f + FMath::Abs(Speed) * 0.75f;
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(VehPeople), false, this);
		if (ACharacter* Who = Driver.Get()) { Query.AddIgnoredActor(Who); }
		const FVector From = Loc + Way * 235.f;
		if (GetWorld()->SweepSingleByObjectType(Hit, From, From + Way * Reach, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(100.f), Query)
			&& Hit.GetActor() && !Hit.GetActor()->IsA<AVehDrivableCar>() && !RamThrough(Hit.GetActor()))
		{
			const float Room = FMath::Max(Hit.Distance - 70.f, 0.f);
			const float Safe = FMath::Sqrt(2.f * 4200.f * Room);
			if (FMath::Abs(Speed) > Safe) { Speed = Safe * (Speed >= 0.f ? 1.f : -1.f); }
			if (ADPCitizen* Person = Cast<ADPCitizen>(Hit.GetActor())) { Person->Startle(1.6f); }
		}
	}

	// steering: tight when slow, gentler when fast, and none at a standstill
	const float Part = FMath::Clamp(FMath::Abs(Speed) / TopSpeed, 0.f, 1.f);
	const float Rate = FMath::Lerp(SteerSlow, SteerFast, Part) * FMath::Clamp(FMath::Abs(Speed) / 220.f, 0.f, 1.f) * (Speed >= 0.f ? 1.f : -1.f) * (bHandbrake ? 1.35f : 1.f);
	Yaw = FRotator::NormalizeAxis(Yaw + Steer * Rate * DeltaSeconds);

	// where it is really going catches up with where it points: quickly with grip, slowly on the handbrake
	const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector();
	Velocity = FMath::VInterpTo(Velocity, Fwd * Speed, DeltaSeconds, bHandbrake ? HandbrakeGrip : Grip);
	Velocity.Z = 0.f;

	const FVector Step = Velocity * DeltaSeconds;
	if (!Step.IsNearlyZero(0.01f))
	{
		FHitResult Hit;
		AddActorWorldOffset(Step, true, &Hit, ETeleportType::None);
		if (Hit.bStartPenetrating)
		{
			AddActorWorldOffset(Hit.Normal * (Hit.PenetrationDepth + 3.f), false, nullptr, ETeleportType::TeleportPhysics);      // pushed clear of whatever it was inside
			Velocity *= 0.5f;
			Speed *= 0.5f;
		}
		else if (Hit.bBlockingHit)
		{
			if (Hit.ImpactNormal.Z > 0.5f)
			{
				// a ramp, a bank or a high kerb rather than a wall: ride up over it
				AddActorWorldOffset(Step * (1.f - Hit.Time) + FVector(0.f, 0.f, 8.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			else
			{
				const FVector Wall = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
				const float Into = FVector::DotProduct(Velocity, Wall);      // negative: heading into it
				if (Into < 0.f)
				{
					Velocity -= Wall * Into * 1.25f;      // stop going in, and a small bounce back out
				}
				const bool bPerson = Hit.GetActor() && Hit.GetActor()->IsA<ADPCitizen>();
				Speed = bPerson ? 0.f : FVector::DotProduct(Velocity, Fwd) * 0.6f;
				if (bPerson) { Velocity = FVector::ZeroVector; }
				AddActorWorldOffset(Wall * 2.f, false, nullptr, ETeleportType::TeleportPhysics);
				if (bDriven) { OnBumped(Hit.GetActor(), -Into); }
				if (bDriven && Into < -400.f)
				{
					if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(FMath::Clamp(-Into / 1400.f, 0.3f, 1.f)); }
				}
			}
		}
	}
	SnapToGround(DeltaSeconds, false);
	UpdateLooks(DeltaSeconds, Brake, bHandbrake, Steer);

	if (!bDriven)
	{
		return;
	}
	if (bWantExit && FMath::Abs(Speed) < 60.f && Velocity.Size2D() < 120.f)
	{
		DoExit();
		return;
	}
	// friends riding along stay out of sight even if the story tries to show them
	for (const TWeakObjectPtr<AActor>& Weak : Riders)
	{
		if (AActor* Rider = Weak.Get()) { if (!Rider->IsHidden()) { Rider->SetActorHiddenInGame(true); Rider->SetActorEnableCollision(false); } }
	}
	SaveTimer += DeltaSeconds;
	if (SaveTimer > 5.f)
	{
		SaveTimer = 0.f;
		SaveSpot();
	}
	RouteTimer -= DeltaSeconds;
	if (RouteTimer <= 0.f)
	{
		RouteTimer = 0.4f;
		UpdateRoute();
	}
	PromptTimer -= DeltaSeconds;
	if (PromptTimer <= 0.f)
	{
		PromptTimer = 0.3f;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->SetInteractPrompt(FMath::Abs(Speed) < 250.f
				? FText::Format(NSLOCTEXT("Veh", "GetOut", "{0}: Get out"), UDPInputDeviceSubsystem::GetInteractLabel(this)) : FText::GetEmpty());
		}
	}
}

// ---- Route line ----------------------------------------------------------------------------------------------------

// A line of green arrows along the roads from the car to the current objective marker, following the traffic lanes.
void AVehDrivableCar::UpdateRoute()
{
	RouteMarks->ClearInstances();
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const AActor* Target = Missions ? Missions->ResolveWaypointActor(GetWorld()) : nullptr;
	if (!Target || !Driver.IsValid())
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector There = Target->GetActorLocation();
	if (FVector::Dist2D(Here, There) < 1800.f)
	{
		return;       // close enough to see it
	}
	TArray<ADPTrafficLane*> Lanes;
	for (const TWeakObjectPtr<ADPTrafficLane>& Weak : ADPTrafficLane::All())
	{
		if (ADPTrafficLane* L = Weak.Get()) { if (L->GetWorld() == GetWorld() && L->Spline) { Lanes.Add(L); } }
	}
	const int32 N = Lanes.Num();
	if (N == 0)
	{
		return;
	}
	const FVector Facing = FRotator(0.f, Yaw, 0.f).Vector();
	int32 Start = INDEX_NONE, End = INDEX_NONE;
	float StartKey = 0.f, EndKey = 0.f, BestStart = UE_BIG_NUMBER, BestEnd = UE_BIG_NUMBER;
	for (int32 i = 0; i < N; ++i)
	{
		const USplineComponent* S = Lanes[i]->Spline;
		const float KeyA = S->FindInputKeyClosestToWorldLocation(Here);
		const float DistA = S->GetDistanceAlongSplineAtSplineInputKey(KeyA);
		const FVector PA = S->GetLocationAtDistanceAlongSpline(DistA, ESplineCoordinateSpace::World);
		const FVector DirA = S->GetDirectionAtDistanceAlongSpline(DistA, ESplineCoordinateSpace::World);
		const float ScoreA = FVector::Dist2D(PA, Here) + (FVector::DotProduct(DirA, Facing) < 0.f ? 1200.f : 0.f);     // prefer the lane he is facing along
		if (ScoreA < BestStart) { BestStart = ScoreA; Start = i; StartKey = DistA; }
		const float KeyB = S->FindInputKeyClosestToWorldLocation(There);
		const float DistB = S->GetDistanceAlongSplineAtSplineInputKey(KeyB);
		const float ScoreB = FVector::Dist2D(S->GetLocationAtDistanceAlongSpline(DistB, ESplineCoordinateSpace::World), There);
		if (ScoreB < BestEnd) { BestEnd = ScoreB; End = i; EndKey = DistB; }
	}
	if (Start == INDEX_NONE || End == INDEX_NONE)
	{
		return;
	}
	// shortest way through the lanes (there are only a few dozen)
	TArray<int32> Order;
	if (Start == End && EndKey >= StartKey)
	{
		Order.Add(Start);
	}
	else
	{
		TArray<float> Cost; Cost.Init(UE_BIG_NUMBER, N);
		TArray<int32> From; From.Init(INDEX_NONE, N);
		TArray<bool> Done; Done.Init(false, N);
		auto IndexOf = [&Lanes](const ADPTrafficLane* L) { return Lanes.IndexOfByKey(L); };
		const float Left = Lanes[Start]->Spline->GetSplineLength() - StartKey;
		for (ADPTrafficLane* Next : Lanes[Start]->Next)
		{
			const int32 j = IndexOf(Next);
			if (j != INDEX_NONE && Left < Cost[j]) { Cost[j] = Left; From[j] = -2; }      // -2: reached straight from the starting lane
		}
		int32 Reached = INDEX_NONE;
		for (int32 Round = 0; Round < N; ++Round)
		{
			int32 Best = INDEX_NONE;
			for (int32 i = 0; i < N; ++i) { if (!Done[i] && Cost[i] < UE_BIG_NUMBER && (Best == INDEX_NONE || Cost[i] < Cost[Best])) { Best = i; } }
			if (Best == INDEX_NONE) { break; }
			Done[Best] = true;
			if (Best == End) { Reached = Best; break; }
			const float Through = Cost[Best] + Lanes[Best]->Spline->GetSplineLength();
			for (ADPTrafficLane* Next : Lanes[Best]->Next)
			{
				const int32 j = IndexOf(Next);
				if (j != INDEX_NONE && !Done[j] && Through < Cost[j]) { Cost[j] = Through; From[j] = Best; }
			}
		}
		if (Reached == INDEX_NONE)
		{
			return;       // no way there by road
		}
		for (int32 i = Reached; i >= 0; i = From[i]) { Order.Insert(i, 0); if (From[i] == -2) { break; } }
		Order.Insert(Start, 0);
	}
	const float Gap = 450.f, Bar = 130.f, Bend = 38.f;
	int32 Made = 0;
	for (int32 k = 0; k < Order.Num() && Made < 70; ++k)
	{
		const USplineComponent* S = Lanes[Order[k]]->Spline;
		const float A = k == 0 ? StartKey + 350.f : 0.f;
		const float B = k == Order.Num() - 1 && !(k == 0 && Order.Num() > 1) ? EndKey : S->GetSplineLength();
		for (float D = A; D <= B && Made < 70; D += Gap)
		{
			const FVector P = S->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World) + FVector(0.f, 0.f, 14.f);
			const float Dir = S->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World).Rotation().Yaw;
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				// two short bars that meet at a point: an arrow head pointing the way to go
				const FRotator Turn(0.f, Dir - Side * Bend, 0.f);
				const FVector Middle = P - Turn.Vector() * (Bar * 0.5f);
				RouteMarks->AddInstance(FTransform(Turn, Middle, FVector(Bar / 100.f, 0.22f, 0.03f)), true);
			}
			++Made;
		}
	}
}

// ---- The marker that brings the car home ---------------------------------------------------------------------------

AVehCarHomeSpot::AVehCarHomeSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Post = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Post"));
	Post->SetStaticMesh(Cylinder.Object);
	Post->SetRelativeScale3D(FVector(0.12f, 0.12f, 1.1f));
	Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Post;
	Call = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Call"));
	Call->InteractTag = TEXT("Car_Home");
	Call->PromptText = NSLOCTEXT("Veh", "BringHome", "Bring the car home");
	Call->InteractRadius = 260.f;
	Call->bNotAsGhost = true;
}

void AVehCarHomeSpot::BeginPlay()
{
	Super::BeginPlay();
	Call->OnInteracted.AddDynamic(this, &AVehCarHomeSpot::HandleCall);
	GetWorldTimerManager().SetTimer(RefreshTimer, this, &AVehCarHomeSpot::Refresh, 1.f, true, 0.5f);
}

AVehDrivableCar* AVehCarHomeSpot::FindCar() const
{
	for (TActorIterator<AVehDrivableCar> It(GetWorld()); It; ++It)
	{
		if (It->CarId == CarId) { return *It; }
	}
	return nullptr;
}

void AVehCarHomeSpot::Refresh()
{
	// only offered when the car really has been left somewhere else, and can be driven at all
	const AVehDrivableCar* Car = FindCar();
	FName Why;
	const bool bThere = Car && Car->IsInWorld();
	if (IsHidden() == bThere) { SetActorHiddenInGame(!bThere); SetActorEnableCollision(bThere); }       // the post comes and goes with the car
	const bool bOffer = bThere && !Car->IsDriven() && Car->DistanceFromHome() > FarEnough && !(Car->IsLocked(Why) && Why == FName(TEXT("Car_NotYet")));
	if (bOffer != Call->IsActive())
	{
		Call->SetActive(bOffer);
	}
}

void AVehCarHomeSpot::HandleCall(AActor*)
{
	if (AVehDrivableCar* Car = FindCar())
	{
		Car->ReturnHome();
		const UGameInstance* GI = GetWorld()->GetGameInstance();
		if (UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr) { Dialogue->PlayDialogue(TEXT("Car_Home")); }
	}
	Refresh();
}
