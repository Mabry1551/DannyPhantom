#include "Bosses/DPSkulkerArena.h"
#include "Audio/SndGameSound.h"

#include "Core/DPProgressSubsystem.h"

#include "Bosses/DPSkulkerBoss.h"
#include "Combat/DPCombatSubsystem.h"
#include "Combat/DPPlayerGuardSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPSecretSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

float ADPFloodLamp::BonusSeconds = 0.f;
TWeakObjectPtr<ADPNetProjectile> ADPNetProjectile::ActivePin;

namespace
{
	struct FShapes
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Cube, Cylinder, Cone, Sphere;
		FShapes()
			: Cube(TEXT("/Engine/BasicShapes/Cube.Cube")), Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))
			, Cone(TEXT("/Engine/BasicShapes/Cone.Cone")), Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere")) {}
	};

	// Only for use inside constructors: a basic shape with a placeholder material.
	UStaticMeshComponent* MakeShape(AActor* Owner, FName Name, const TCHAR* Shape, const FVector& Location, const FVector& Scale, const TCHAR* Material, bool bCollide)
	{
		static FShapes Shapes;
		UStaticMeshComponent* C = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		const FString S(Shape);
		C->SetStaticMesh(S == TEXT("Cylinder") ? Shapes.Cylinder.Object : S == TEXT("Cone") ? Shapes.Cone.Object : S == TEXT("Sphere") ? Shapes.Sphere.Object : Shapes.Cube.Object);
		if (Material)
		{
			const FString Path = FString::Printf(TEXT("/Game/Materials/Placeholder/MI_PH_%s.MI_PH_%s"), Material, Material);
			ConstructorHelpers::FObjectFinder<UMaterialInterface> Found(*Path);
			if (Found.Succeeded()) { C->SetMaterial(0, Found.Object); }
		}
		if (Owner->GetRootComponent()) { C->SetupAttachment(Owner->GetRootComponent()); }
		else { Owner->SetRootComponent(C); }
		C->SetRelativeLocation(Location);
		C->SetRelativeScale3D(Scale);
		C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		return C;
	}

	bool PlayerBool(const AActor* Player, const TCHAR* Name)
	{
		const FBoolProperty* P = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Player);
	}

	ACharacter* PlayerOf(const UObject* Context)
	{
		return Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(Context, 0));
	}

	ADPSkulkerBoss* FindSkulker(UWorld* World)
	{
		for (TActorIterator<ADPSkulkerBoss> It(World); It; ++It) { return *It; }
		return nullptr;
	}

	void SetGlow(UStaticMeshComponent* C, const FLinearColor& Colour, float Strength)
	{
		if (!C) { return; }
		UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0));
		if (!D || !D->Parent || D->Parent->GetName() != TEXT("M_HitFlash"))
		{
			UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash"));
			if (!Glow) { return; }
			C->SetMaterial(0, Glow);
			D = C->CreateAndSetMaterialInstanceDynamic(0);
		}
		if (D)
		{
			D->SetVectorParameterValue(TEXT("Colour"), Colour);
			D->SetScalarParameterValue(TEXT("Strength"), Strength);
		}
	}
}

void DPHurtPlayer(ACharacter* Player, const TCHAR* DamageEvent)
{
	if (!Player || UDPPlayerGuardSubsystem::IsPlayerHitSafe(Player))
	{
		return;
	}
	if (UFunction* Fn = Player->FindFunction(DamageEvent))
	{
		if (Fn->NumParms == 0) { Player->ProcessEvent(Fn, nullptr); }
	}
}

// ---- ADPArenaPiece -------------------------------------------------------------------------------------------

ADPArenaPiece::ADPArenaPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* ADPArenaPiece::AddShape(const TCHAR* Name, const TCHAR* Shape, const FVector& Location, const FVector& Scale, const TCHAR* PlaceholderMaterial, bool bCollide)
{
	return MakeShape(this, Name, Shape, Location, Scale, PlaceholderMaterial, bCollide);
}

void ADPArenaPiece::BeginPlay()
{
	Super::BeginPlay();
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnMissionStarted.AddDynamic(this, &ADPArenaPiece::HandleMission);
		Missions->OnMissionCompleted.AddDynamic(this, &ADPArenaPiece::HandleMission);
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPArenaPiece::HandleStep);
	}
	HandleMission(nullptr);
}

void ADPArenaPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnMissionStarted.RemoveDynamic(this, &ADPArenaPiece::HandleMission);
		Missions->OnMissionCompleted.RemoveDynamic(this, &ADPArenaPiece::HandleMission);
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPArenaPiece::HandleStep);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPArenaPiece::HandleStep(int32)
{
	if (FromStep > 0) { HandleMission(nullptr); }
}

void ADPArenaPiece::HandleMission(UDPMissionData*)
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const bool bWas = bInPlay;
	bInPlay = OnlyDuringMissions.Num() == 0 || (Active && OnlyDuringMissions.Contains(Active->MissionId));
	if (bInPlay && FromStep > 0 && Missions->GetCurrentObjectiveIndex() < FromStep) { bInPlay = false; }      // not yet in the story
	if (bWas == bInPlay && HasActorBegunPlay() && IsHidden() == !bInPlay) { return; }
	SetActorHiddenInGame(!bInPlay);
	SetActorEnableCollision(bInPlay);
	InPlayChanged();
}

// ---- ADPGenerator --------------------------------------------------------------------------------------------

ADPGenerator::ADPGenerator()
{
	AddShape(TEXT("Body"), TEXT("Cube"), FVector(0.f, 0.f, 45.f), FVector(1.2f, 0.8f, 0.9f), TEXT("Metal"));
	AddShape(TEXT("Stripe"), TEXT("Cube"), FVector(0.f, 0.f, 95.f), FVector(1.25f, 0.5f, 0.1f), TEXT("Yellow"), false);
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("Generator");
	Interactable->PromptText = NSLOCTEXT("DP", "GeneratorPrompt", "Restart the generator");
	Interactable->InteractRadius = 240.f;
	Interactable->bAutoActivate = false;
}

void ADPGenerator::HandleUsed(AActor*)
{
	if (!bRunning)
	{
		bRestarting = true;
		RestartTime = 0.f;
	}
}

void ADPGenerator::TakeHit()
{
	if (!bRunning)
	{
		return;
	}
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(1.f, 0.4f, 0.1f), 0.2f); }
	if (++Hits >= HitsToStop)
	{
		Hits = 0;
		bRunning = false;
		Interactable->Activate(true);
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ShowTip(NSLOCTEXT("DP", "GeneratorDown", "The generator is down and the lamps are dark. Restart it by hand."), 6.f);
		}
	}
}

void ADPGenerator::ResetForFight()
{
	Hits = 0;
	bRunning = true;
	bRestarting = false;
	Interactable->Deactivate();
}

void ADPGenerator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Interactable->OnInteracted.IsAlreadyBound(this, &ADPGenerator::HandleUsed))
	{
		Interactable->OnInteracted.AddDynamic(this, &ADPGenerator::HandleUsed);
	}
	if (!bRestarting)
	{
		return;
	}
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const ACharacter* Player = PlayerOf(this);
	if (!Player || FVector::Dist(Player->GetActorLocation(), GetActorLocation()) > 300.f)
	{
		bRestarting = false;        // he walked off: start again
		if (Missions) { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }
		return;
	}
	RestartTime += DeltaSeconds;
	if (Missions) { Missions->ShowCallout(NSLOCTEXT("DP", "Restarting", "RESTARTING"), NSLOCTEXT("DP", "RestartingHow", "Stay by the generator"), FLinearColor(1.f, 0.85f, 0.2f)); }
	if (RestartTime >= RestartSeconds)
	{
		bRestarting = false;
		bRunning = true;
		UGameSoundLibrary::PlayGameSound(this, TEXT("GeneratorStart"), GetActorLocation(), true);
		Interactable->Deactivate();
		if (Missions) { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }
	}
}

// ---- ADPFloodLamp --------------------------------------------------------------------------------------------

ADPFloodLamp::ADPFloodLamp()
{
	AddShape(TEXT("Pole"), TEXT("Cylinder"), FVector(0.f, 0.f, 130.f), FVector(0.1f, 0.1f, 2.6f), TEXT("Metal"));
	Head = AddShape(TEXT("Head"), TEXT("Cube"), FVector(10.f, 0.f, 275.f), FVector(0.4f, 0.55f, 0.4f), TEXT("Yellow"), false);
	AddShape(TEXT("Feet"), TEXT("Cylinder"), FVector(0.f, 0.f, 3.f), FVector(0.9f, 0.9f, 0.06f), TEXT("Metal"), false);
	Light = CreateDefaultSubobject<USpotLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(30.f, 0.f, 275.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(9000.f);
	Light->SetLightColor(FLinearColor(1.f, 0.93f, 0.78f));
	Light->SetVolumetricScatteringIntensity(4.f);       // a visible beam in the night fog, made by the light itself
	Light->SetCastShadows(true);
	Light->SetVisibility(false);
	Cone = AddShape(TEXT("Beam"), TEXT("Cone"), FVector(1100.f, 0.f, 275.f), FVector(1.f), nullptr, false);
	Cone->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));       // tip at the lamp, wide end away from it
	Cone->SetCastShadow(false);
	Cone->SetVisibility(false);
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("FloodLamp");
	Interactable->PromptText = NSLOCTEXT("DP", "LampPrompt", "Switch on the flood lamp");
	Interactable->InteractRadius = 230.f;
}

void ADPFloodLamp::InPlayChanged()
{
	if (!bInPlay && State == 1) { SetState(0); }
}

void ADPFloodLamp::SetState(int32 NewState)
{
	State = NewState;
	StateTime = 0.f;
	const bool bLit = State == 1;
	Light->SetVisibility(bLit);
	Light->SetOuterConeAngle(ConeHalfAngle);
	Light->SetInnerConeAngle(ConeHalfAngle * 0.7f);
	Light->SetAttenuationRadius(Range);
	if (Cone) { Cone->SetVisibility(false); }        // the beam is the light's own fog scattering now, not a mesh
	if (Head)
	{
		// the lamp face glows while lit; dark otherwise
		if (bLit) { SetGlow(Head, FLinearColor(1.f, 0.92f, 0.7f), 6.f); }
		else if (UMaterialInterface* Dull = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Placeholder/MI_PH_Metal.MI_PH_Metal"))) { Head->SetMaterial(0, Dull); }
	}
	if (State == 0) { Interactable->Activate(true); } else { Interactable->Deactivate(); }
}

void ADPFloodLamp::HandleUsed(AActor*)
{
	if (State != 0)
	{
		return;
	}
	for (TActorIterator<ADPGenerator> It(GetWorld()); It; ++It)
	{
		if (!It->IsRunning())
		{
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				Missions->ShowTip(NSLOCTEXT("DP", "NoPower", "No power. Restart the generator first."), 4.f);
			}
			return;
		}
	}
	SetState(1);
	UGameSoundLibrary::PlayGameSound(this, TEXT("LampSwitch"), GetActorLocation(), true);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, TEXT("M10_LampTested"), 1);      // the set-up step counts lamps tried
	}
}

void ADPFloodLamp::TakeHit()
{
	if (State == 3)
	{
		return;
	}
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(this, FLinearColor(1.f, 0.4f, 0.1f), 0.2f); }
	if (++Hits >= HitsToBreak)
	{
		SetState(3);
	}
}

void ADPFloodLamp::ResetForFight()
{
	// each of Skulker's snares the player disarmed in town earns the lamps three more seconds
	int32 Disarmed = 0;
	if (const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		for (int32 i = 1; i <= 5; ++i) { if (Progress->HasStoryFlag(*FString::Printf(TEXT("M10_Snare%d"), i))) { ++Disarmed; } }
	}
	BonusSeconds = 3.f * Disarmed;
	Hits = 0;
	SetState(0);
}

void ADPFloodLamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Interactable->OnInteracted.IsAlreadyBound(this, &ADPFloodLamp::HandleUsed))
	{
		Interactable->OnInteracted.AddDynamic(this, &ADPFloodLamp::HandleUsed);
		SetState(State);
	}
	StateTime += DeltaSeconds;
	if (State == 2 && StateTime >= CoolSeconds) { SetState(0); }
	if (State != 1)
	{
		return;
	}
	bool bPower = true;
	for (TActorIterator<ADPGenerator> It(GetWorld()); It; ++It) { bPower = bPower && It->IsRunning(); }
	if (!bPower) { SetState(0); return; }
	if (StateTime >= LitSeconds + BonusSeconds) { SetState(2); return; }
	if (ADPSkulkerBoss* Skulker = FindSkulker(GetWorld()))
	{
		const FVector From = Light->GetComponentLocation();
		const FVector To = Skulker->GetActorLocation() - From;
		const float Dist = To.Size();
		if (Skulker->IsInFight() && Dist < Range && Dist > 1.f)
		{
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To / Dist, GetActorForwardVector()), -1.f, 1.f)));
			if (Angle < ConeHalfAngle) { Skulker->RevealFor(0.6f); }
		}
	}
}

// ---- ADPSnareTrap --------------------------------------------------------------------------------------------

ADPSnareTrap::ADPSnareTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	Disc = MakeShape(this, TEXT("Disc"), TEXT("Cylinder"), FVector::ZeroVector, FVector(1.6f, 1.6f, 0.06f), TEXT("Green"), false);
	InitialLifeSpan = 45.f;
}

void ADPSnareTrap::Spend()
{
	if (!bSpent)
	{
		bSpent = true;
		SetLifeSpan(0.3f);
	}
}

void ADPSnareTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bWasArmed = IsArmed();
	Age += DeltaSeconds;
	if (IsArmed() && !bWasArmed)
	{
		SetGlow(Disc, FLinearColor(1.f, 0.15f, 0.1f), 2.5f);       // red: live
	}
	if (!IsArmed())
	{
		return;
	}
	const ACharacter* Player = PlayerOf(this);
	if (!Player || PlayerBool(Player, TEXT("isIntangible?")))
	{
		return;
	}
	const FVector D = Player->GetActorLocation() - GetActorLocation();
	if (D.Size2D() < 115.f && FMath::Abs(D.Z) < 170.f)
	{
		ADPNetProjectile::PinPlayer(GetWorld());
		Spend();
	}
}

// ---- ADPNetProjectile ----------------------------------------------------------------------------------------

ADPNetProjectile::ADPNetProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Ball = MakeShape(this, TEXT("Net"), TEXT("Sphere"), FVector::ZeroVector, FVector(0.9f), TEXT("White"), false);
	Ball->SetCastShadow(false);
}

ADPNetProjectile* ADPNetProjectile::Throw(UWorld* World, const FVector& From, const FVector& InDirection, bool bInFromJack, AActor* InThrower)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADPNetProjectile* Net = World ? World->SpawnActor<ADPNetProjectile>(ADPNetProjectile::StaticClass(), From, InDirection.Rotation(), Params) : nullptr;
	if (Net)
	{
		Net->Direction = InDirection.GetSafeNormal();
		Net->bFromJack = bInFromJack;
		Net->Thrower = InThrower;
	}
	return Net;
}

void ADPNetProjectile::PinPlayer(UWorld* World)
{
	ACharacter* Player = PlayerOf(World);
	if (!Player || ActivePin.IsValid())
	{
		return;
	}
	if (ADPNetProjectile* Net = Throw(World, Player->GetActorLocation(), FVector::ForwardVector, false, nullptr))
	{
		Net->StartPin(Player);
	}
}

void ADPNetProjectile::StartPin(ACharacter* Player)
{
	if (ActivePin.IsValid() && ActivePin.Get() != this)
	{
		Destroy();          // already netted: one is enough
		return;
	}
	ActivePin = this;
	bPinning = true;
	Pinned = Player;
	Age = 0.f;
	Escape = 0.f;
	UCharacterMovementComponent* Move = Player->GetCharacterMovement();
	OldMode = static_cast<uint8>(Move->MovementMode.GetValue());
	Move->StopMovementImmediately();
	Move->DisableMovement();
	Ball->SetWorldScale3D(FVector(2.2f));
	SetGlow(Ball, FLinearColor(0.9f, 0.95f, 1.f), 0.35f);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCallout(NSLOCTEXT("DP", "Netted", "NETTED"), NSLOCTEXT("DP", "NettedHow", "Go intangible to slip out, or hold Interact to tear free"), FLinearColor(0.9f, 0.95f, 1.f));
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Danny is netted"));
}

void ADPNetProjectile::Release()
{
	if (ACharacter* Player = Pinned.Get())
	{
		const EMovementMode Back = (OldMode == MOVE_None || OldMode == MOVE_Falling) ? MOVE_Walking : static_cast<EMovementMode>(OldMode);
		Player->GetCharacterMovement()->SetMovementMode(Back);
	}
	Pinned = nullptr;
	bPinning = false;
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
	}
	Destroy();
}

void ADPNetProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bPinning)
	{
		if (ACharacter* Player = Pinned.Get())
		{
			if (Player->GetCharacterMovement()->MovementMode == MOVE_None) { Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking); }
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ADPNetProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	ACharacter* Player = PlayerOf(this);
	if (bPinning)
	{
		ACharacter* Held = Pinned.Get();
		if (!Held)
		{
			Destroy();
			return;
		}
		SetActorLocation(Held->GetActorLocation());
		if (Held->GetCharacterMovement()->MovementMode != MOVE_None) { Held->GetCharacterMovement()->DisableMovement(); }
		const APlayerController* PC = Cast<APlayerController>(Held->GetController());
		if (PC && (PC->IsInputKeyDown(EKeys::E) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left)))
		{
			Escape += DeltaSeconds;
		}
		if (PlayerBool(Held, TEXT("isIntangible?")) || Escape >= EscapeSeconds || Age > 7.f)
		{
			Release();
		}
		return;
	}
	const FVector Loc = GetActorLocation();
	const FVector Next = Loc + Direction * Speed * DeltaSeconds;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPNet), false, this);
	if (Thrower.IsValid()) { Query.AddIgnoredActor(Thrower.Get()); }
	if (GetWorld()->LineTraceSingleByChannel(Hit, Loc, Next, ECC_Visibility, Query) && !Cast<APawn>(Hit.GetActor()))
	{
		Destroy();          // caught on a tree or a wall
		return;
	}
	SetActorLocation(Next);
	if (bFromJack)
	{
		if (ADPSkulkerBoss* Skulker = FindSkulker(GetWorld()))
		{
			if (Skulker->IsInFight() && FVector::Dist(Skulker->GetActorLocation(), Next) < 220.f)
			{
				Skulker->Stun(6.f);
				Destroy();
				return;
			}
		}
	}
	if (Player && FVector::Dist(Player->GetActorLocation(), Next) < 125.f)
	{
		const bool bGhost = PlayerBool(Player, TEXT("GoneGhost?"));
		if ((!bFromJack || bGhost) && !PlayerBool(Player, TEXT("isIntangible?")))
		{
			StartPin(Player);
			return;
		}
	}
	if (Age > 3.5f)
	{
		Destroy();
	}
}

// ---- ADPSeekerRocket -----------------------------------------------------------------------------------------

ADPSeekerRocket::ADPSeekerRocket()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	Body->InitSphereRadius(30.f);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetNotifyRigidBodyCollision(true);
	RootComponent = Body;
	MakeShape(this, TEXT("Shell"), TEXT("Sphere"), FVector::ZeroVector, FVector(0.5f, 0.3f, 0.3f), TEXT("Curtain"), false);
	Tags.Add(TEXT("Enemy"));
}

void ADPSeekerRocket::HandleHit(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult&)
{
	if (Other && Other != this && !Other->IsA(ADPSeekerRocket::StaticClass()) && !Other->IsA(ADPSkulkerBoss::StaticClass()))
	{
		Explode();
	}
}

void ADPSeekerRocket::Explode()
{
	if (!bGone)
	{
		bGone = true;
		Destroy();
	}
}

void ADPSeekerRocket::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Body->OnComponentHit.IsAlreadyBound(this, &ADPSeekerRocket::HandleHit))
	{
		Body->OnComponentHit.AddDynamic(this, &ADPSeekerRocket::HandleHit);
		Direction = GetActorForwardVector();
	}
	Age += DeltaSeconds;
	ACharacter* Player = PlayerOf(this);
	const FVector Loc = GetActorLocation();
	if (Player)
	{
		const FVector To = (Player->GetActorLocation() - Loc).GetSafeNormal();
		Direction = FMath::VInterpNormalRotationTo(Direction, To, DeltaSeconds, TurnRate);
	}
	const FVector Next = Loc + Direction * Speed * DeltaSeconds;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPRocket), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Loc, Next, ECC_Visibility, Query) && !Cast<APawn>(Hit.GetActor()) && !Cast<ADPSeekerRocket>(Hit.GetActor()))
	{
		Explode();          // a tree, a wall, the slide: cover works
		return;
	}
	SetActorLocationAndRotation(Next, Direction.Rotation());
	if (Player && FVector::Dist(Player->GetActorLocation(), Next) < 115.f)
	{
		UDPCombatSubsystem::DealAttack(this, Player, TEXT("SkulkerRocket"), this);
		Explode();
		return;
	}
	if (Age > 9.f)
	{
		Explode();
	}
}

// ---- ADPJackCage ---------------------------------------------------------------------------------------------

ADPJackCage::ADPJackCage()
{
	PrimaryActorTick.bCanEverTick = false;
	// Skulker's trap cage: a round metal base and lid, a ring of bars, a cross band, and his green tech light on top
	UStaticMeshComponent* Base = MakeShape(this, TEXT("Cage"), TEXT("Cylinder"), FVector(0.f, 0.f, -112.f), FVector(2.1f, 2.1f, 0.16f), TEXT("Metal"), false);
	Base->SetCastShadow(false);
	MakeShape(this, TEXT("Lid"), TEXT("Cylinder"), FVector(0.f, 0.f, 120.f), FVector(2.1f, 2.1f, 0.12f), TEXT("Metal"), false);
	MakeShape(this, TEXT("LidCap"), TEXT("Cone"), FVector(0.f, 0.f, 150.f), FVector(1.4f, 1.4f, 0.45f), TEXT("Metal"), false);
	MakeShape(this, TEXT("Beacon"), TEXT("Sphere"), FVector(0.f, 0.f, 180.f), FVector(0.28f, 0.28f, 0.28f), TEXT("Green"), false);
	for (int32 i = 0; i < 14; ++i)
	{
		const float A = 2.f * PI * static_cast<float>(i) / 14.f;
		MakeShape(this, *FString::Printf(TEXT("Bar%d"), i), TEXT("Cylinder"), FVector(FMath::Cos(A) * 96.f, FMath::Sin(A) * 96.f, 4.f), FVector(0.07f, 0.07f, 2.3f), TEXT("Metal"), false);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		MakeShape(this, *FString::Printf(TEXT("Band%d"), i), TEXT("Cylinder"), FVector(0.f, 0.f, i == 0 ? -40.f : 50.f), FVector(1.98f, 1.98f, 0.05f), TEXT("Green"), false);
	}
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("JackCage");
	Interactable->PromptText = NSLOCTEXT("DP", "CagePrompt", "Open the cage");
	Interactable->InteractRadius = 270.f;
}

void ADPJackCage::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPJackCage::HandleUsed);
}

void ADPJackCage::HandleUsed(AActor*)
{
	if (ADPStakeoutVan* TheVan = Van.Get())
	{
		TheVan->FreeJack();
	}
}

// ---- ADPStakeoutVan ------------------------------------------------------------------------------------------

ADPStakeoutVan::ADPStakeoutVan()
{
	AddShape(TEXT("Body"), TEXT("Cube"), FVector(-40.f, 0.f, 135.f), FVector(4.2f, 2.f, 1.9f), TEXT("White"));
	AddShape(TEXT("Cab"), TEXT("Cube"), FVector(230.f, 0.f, 105.f), FVector(1.4f, 1.95f, 1.3f), TEXT("Green"));
	AddShape(TEXT("Cannon"), TEXT("Cylinder"), FVector(120.f, 0.f, 255.f), FVector(0.35f, 0.35f, 1.6f), TEXT("Metal"), false)->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	AddShape(TEXT("Chair"), TEXT("Cube"), FVector(0.f, 260.f, 25.f), FVector(0.6f, 0.6f, 0.5f), TEXT("Desk"), false);
	for (int32 i = 0; i < 4; ++i)
	{
		AddShape(*FString::Printf(TEXT("Wheel%d"), i), TEXT("Cylinder"), FVector(i < 2 ? 190.f : -190.f, i % 2 ? -95.f : 95.f, 38.f), FVector(0.75f, 0.75f, 0.25f), TEXT("Asphalt"), false)->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
	}
	JackClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/Characters/Jack/JackFenton/BP_Jack.BP_Jack_C")));
}

FVector ADPStakeoutVan::ChairSpot() const
{
	return GetActorLocation() + GetActorRightVector() * 260.f + FVector(0.f, 0.f, 95.f);
}

FVector ADPStakeoutVan::GetCageWorldLocation() const
{
	return bCageLocationIsLocal ? GetActorTransform().TransformPosition(CageLocation) : CageLocation;
}

void ADPStakeoutVan::BeginPlay()
{
	if (UClass* Class = bPropOnly ? nullptr : JackClass.LoadSynchronous())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Jack = GetWorld()->SpawnActor<AActor>(Class, ChairSpot(), GetActorRotation(), Params);
		if (APawn* Pawn = Cast<APawn>(Jack))
		{
			if (AController* Brain = Pawn->GetController())
			{
				Brain->UnPossess();        // he sits where the stakeout puts him; no wandering
				Brain->Destroy();
			}
		}
		if (Jack) { Jack->Tags.AddUnique(TEXT("DP_Jack")); }
	}
	Super::BeginPlay();
}

void ADPStakeoutVan::InPlayChanged()
{
	if (Jack)
	{
		Jack->SetActorHiddenInGame(!bInPlay);
		Jack->SetActorEnableCollision(bInPlay);
	}
	if (!bInPlay && Cage) { Cage->Destroy(); Cage = nullptr; bCaged = false; }
}

void ADPStakeoutVan::SetAwake(bool bNowAwake)
{
	bAwake = bNowAwake;
	FireTimer = FireEvery * 0.5f;
}

void ADPStakeoutVan::ResetForFight()
{
	bAwake = false;
	bReturning = false;
	ShoutTimer = -1.f;
	if (Cage) { Cage->Destroy(); Cage = nullptr; }
	bCaged = false;
	if (Jack) { Jack->SetActorLocationAndRotation(ChairSpot(), GetActorRotation()); }
}

void ADPStakeoutVan::CageJack(ADPSkulkerBoss* By, const FVector& FaceToward)
{
	if (bCaged || !Jack)
	{
		return;
	}
	bCaged = true;
	bReturning = false;
	Captor = By;
	const FVector Spot = GetCageWorldLocation();
	FRotator Face = (FaceToward - Spot).Rotation();
	Face.Pitch = 0.f;
	Face.Roll = 0.f;
	Jack->SetActorLocationAndRotation(Spot, Face);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Cage = GetWorld()->SpawnActor<ADPJackCage>(ADPJackCage::StaticClass(), Spot + FVector(0.f, 0.f, 30.f), Face, Params);
	if (Cage) { Cage->Van = this; }
	CagedAt = GetWorld()->GetTimeSeconds();
	bJackSawPhantom = false;
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCallout(NSLOCTEXT("DP", "DadCaught", "SKULKER CAUGHT YOUR DAD"), NSLOCTEXT("DP", "FreeDadHow", "Get to the cage and open it before Skulker comes back for him"), FLinearColor(1.f, 0.75f, 0.2f));
	}
	// show it: the camera swings to the cage for a moment while Dad yells
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (Cage) { PC->SetViewTargetWithBlend(Cage, 0.45f); }
		GetWorldTimerManager().SetTimer(CageViewTimer, this, &ADPStakeoutVan::EndCageView, 2.8f, false);
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDPDialogueSubsystem* Talk = GI->GetSubsystem<UDPDialogueSubsystem>()) { Talk->PlayDialogue(TEXT("M10_JackCaged")); }
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Jack is caged"));
}

void ADPStakeoutVan::EndCageView()
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn()) { PC->SetViewTargetWithBlend(Pawn, 0.45f); }
	}
}

void ADPStakeoutVan::TestFire()
{
	const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 280.f + FVector(0.f, 0.f, 255.f);
	ADPNetProjectile::Throw(GetWorld(), Muzzle, GetActorForwardVector() * 1000.f + FVector(0.f, 0.f, 180.f), true, this);
	UGameSoundLibrary::PlayGameSound(this, TEXT("NetCannon"), Muzzle, true);
	UE_LOG(LogDannyPhantom, Log, TEXT("Net cannon test shot"));
}

void ADPStakeoutVan::FreeJack()
{
	if (!bCaged)
	{
		return;
	}
	bCaged = false;
	bReturning = true;
	if (Cage) { Cage->Destroy(); Cage = nullptr; }
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty());
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Jack is free"));
	if (ADPSkulkerBoss* Boss = Captor.Get())
	{
		Boss->EndBait();
	}
}

void ADPStakeoutVan::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bPropOnly)
	{
		return;
	}
	if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		const bool bCannonStep = Missions->IsCurrentObjective(EDPObjectiveType::Interact, TEXT("M10_CannonTest"));
		if (bWasCannonTestStep && !bCannonStep && bInPlay)
		{
			TestFire();       // the test: a net really flies out over the field
		}
		bWasCannonTestStep = bCannonStep;
	}
	if (!bInPlay || !Jack)
	{
		return;
	}
	ACharacter* Player = PlayerOf(this);
	if (bReturning)
	{
		const FVector To = ChairSpot() - Jack->GetActorLocation();
		if (To.Size() < 40.f) { bReturning = false; Jack->SetActorRotation(GetActorRotation()); }
		else
		{
			Jack->SetActorLocation(Jack->GetActorLocation() + To.GetSafeNormal() * FMath::Min(450.f * DeltaSeconds, To.Size()));
			Jack->SetActorRotation(FRotator(0.f, To.Rotation().Yaw, 0.f));
		}
		return;
	}
	if (bCaged)
	{
		// while caged he is watching: he yells at Phantom if he sees him (changing form in front of him is still caught by the secret rule)
		if (Player && PlayerBool(Player, TEXT("GoneGhost?")) && !PlayerBool(Player, TEXT("isInvisible?")))
		{
			const FVector Eyes = Jack->GetActorLocation() + FVector(0.f, 0.f, 60.f);
			const FVector To = Player->GetActorLocation() - Eyes;
			const float Dist = To.Size();
			if (Dist < JackSight && Dist > 1.f)
			{
				const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To / Dist, Jack->GetActorForwardVector()), -1.f, 1.f)));
				FHitResult Hit;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(DPJackSight), false, Jack);
				Query.AddIgnoredActor(Player);
				Query.AddIgnoredActor(this);
				if (Cage) { Query.AddIgnoredActor(Cage); }
				if (!bJackSawPhantom && GetWorld()->GetTimeSeconds() - CagedAt > 3.f && Angle < JackViewHalfAngle
					&& !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Player->GetActorLocation(), ECC_Visibility, Query))
				{
					// he sees the ghost boy (not a change of form, so the secret is safe): he just yells at him
					bJackSawPhantom = true;
					UGameInstance* GI = GetGameInstance();
					UDPDialogueSubsystem* Talk = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
					if (Talk && !Talk->IsPlaying()) { Talk->PlayDialogue(TEXT("M10_JackSeesPhantom")); }
				}
			}
		}
		return;
	}
	if (!bAwake)
	{
		return;
	}
	if (ShoutTimer >= 0.f)
	{
		ShoutTimer -= DeltaSeconds;
		if (ShoutTimer < 0.f)
		{
			if (const AActor* Target = ShoutTarget.Get())
			{
				const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 280.f + FVector(0.f, 0.f, 255.f);
				ADPNetProjectile::Throw(GetWorld(), Muzzle, Target->GetActorLocation() - Muzzle, true, this);
			}
		}
		return;
	}
	FireTimer += DeltaSeconds;
	if (FireTimer < FireEvery)
	{
		return;
	}
	FireTimer = 0.f;
	auto InFront = [this](const AActor* A)
	{
		const FVector To = A->GetActorLocation() - GetActorLocation();
		return To.Size() < CannonRange && FVector::DotProduct(To.GetSafeNormal2D(), GetActorForwardVector()) > 0.77f;      // within about 40 degrees
	};
	AActor* Target = nullptr;
	ADPSkulkerBoss* Skulker = FindSkulker(GetWorld());
	if (Skulker && Skulker->IsInFight() && !Skulker->IsCloaked() && InFront(Skulker)) { Target = Skulker; }
	else if (Player && PlayerBool(Player, TEXT("GoneGhost?")) && !PlayerBool(Player, TEXT("isInvisible?")) && InFront(Player)) { Target = Player; }
	if (Target)
	{
		ShoutTarget = Target;
		ShoutTimer = 1.f;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ShowTip(NSLOCTEXT("DP", "JackShout", "Jack: Hold still, spook! Fenton net cannon, firing!"), 2.5f);
		}
	}
}

// ---- ADPRadarBeacon ---------------------------------------------------------------------------------------------------

ADPRadarBeacon::ADPRadarBeacon()
{
	PrimaryActorTick.bCanEverTick = true;
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	RootComponent = Ball;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) { Ball->SetStaticMesh(Sphere.Object); }
	Ball->SetWorldScale3D(FVector(0.14f));
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetCastShadow(false);
	Blinker = CreateDefaultSubobject<UPointLightComponent>(TEXT("Blinker"));
	Blinker->SetupAttachment(Ball);
	Blinker->SetIntensityUnits(ELightUnits::Candelas);
	Blinker->SetIntensity(0.f);
	Blinker->SetAttenuationRadius(420.f);
	Blinker->SetLightColor(FLinearColor(1.f, 0.05f, 0.03f));
	Blinker->SetCastShadows(false);
}

void ADPRadarBeacon::Launch(AActor* InTarget)
{
	Target = InTarget;
	Start = GetActorLocation();
	Age = 0.f;
	SetGlow(Ball, FLinearColor(1.f, 0.08f, 0.05f), 4.f);
	UGameSoundLibrary::PlayGameSound(this, TEXT("BeaconFire"), GetActorLocation());
}

void ADPRadarBeacon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AActor* Who = Target.Get();
	Age += DeltaSeconds;
	if (!Who || Who->IsHidden())
	{
		Destroy();
		return;
	}
	if (!bStuck)
	{
		// it always reaches him: a short homing flight, then it clamps on
		const FVector Chest = Who->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		const float A = FMath::Clamp(Age / FMath::Max(FlightSeconds, 0.1f), 0.f, 1.f);
		SetActorLocation(FMath::Lerp(Start, Chest, A) + FVector(0.f, 0.f, FMath::Sin(A * PI) * 120.f));
		if (A >= 1.f)
		{
			bStuck = true;
			Age = 0.f;
			AttachToActor(Who, FAttachmentTransformRules::KeepWorldTransform);
			UGameSoundLibrary::PlayGameSound(this, TEXT("BeaconStick"), GetActorLocation());
			UE_LOG(LogDannyPhantom, Log, TEXT("Radar beacon stuck to %s"), *Who->GetName());
		}
		return;
	}
	const FBoolProperty* Intangible = FindFProperty<FBoolProperty>(Who->GetClass(), TEXT("isIntangible?"));
	if (Age >= StuckSeconds || (Intangible && Intangible->GetPropertyValue_InContainer(Who)))
	{
		Destroy();       // worn off, or phased straight through it
		return;
	}
	BlinkTimer -= DeltaSeconds;
	if (BlinkTimer <= 0.f)
	{
		BlinkTimer = 0.35f;
		bBlinkOn = !bBlinkOn;
		Blinker->SetIntensity(bBlinkOn ? 1800.f : 0.f);
		SetGlow(Ball, FLinearColor(1.f, 0.08f, 0.05f), bBlinkOn ? 12.f : 1.5f);
		if (bBlinkOn)
		{
			if (UNiagaraSystem* Blink = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Skulker/NS_BeaconBlink.NS_BeaconBlink")))
			{
				UNiagaraFunctionLibrary::SpawnSystemAttached(Blink, Ball, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
			}
		}
	}
}
