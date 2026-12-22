#include "Combat/DPArmour.h"

#include "Animation/AnimSequenceBase.h"
#include "Audio/SndGameSound.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* SuitFolder = TEXT("/Game/Characters/PhantomMech/");

	USpringArmComponent* Boom(AActor* Player) { return Player ? Player->FindComponentByClass<USpringArmComponent>() : nullptr; }
}

static FAutoConsoleCommandWithWorldAndArgs GDPSuit(TEXT("DP.Suit"), TEXT("DP.Suit 1 puts the Fenton armour on Danny, DP.Suit 0 takes it off (for testing)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APawn* Pawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		const bool bOn = Args.Num() == 0 || Args[0] != TEXT("0");
		if (bOn) { UDPArmourComponent::EnterSuit(Pawn); } else { UDPArmourComponent::ExitSuit(Pawn); }
	}));

UDPArmourComponent::UDPArmourComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool UDPArmourComponent::IsWearing(const AActor* Player)
{
	const UDPArmourComponent* Suit = Player ? Player->FindComponentByClass<UDPArmourComponent>() : nullptr;
	return Suit && Suit->bOn;
}

bool UDPArmourComponent::EnterSuit(APawn* Player)
{
	ACharacter* Char = Cast<ACharacter>(Player);
	if (!Char || IsWearing(Char))
	{
		return false;
	}
	const FBoolProperty* Ghost = FindFProperty<FBoolProperty>(Char->GetClass(), TEXT("GoneGhost?"));
	if (Ghost && Ghost->GetPropertyValue_InContainer(Char))
	{
		// the ghost form swaps meshes of its own: he has to be Danny Fenton to climb in
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(Char)) { Missions->ShowTip(NSLOCTEXT("DP", "SuitHuman", "Change back to Danny Fenton first: the armour is made for a human.")); }
		return false;
	}
	UDPArmourComponent* Suit = Char->FindComponentByClass<UDPArmourComponent>();
	if (!Suit)
	{
		Suit = NewObject<UDPArmourComponent>(Char, TEXT("Armour"));
		Suit->RegisterComponent();
	}
	Suit->Apply();
	return Suit->bOn;
}

bool UDPArmourComponent::ExitSuit(APawn* Player)
{
	UDPArmourComponent* Suit = Player ? Player->FindComponentByClass<UDPArmourComponent>() : nullptr;
	if (!Suit || !Suit->bOn)
	{
		return false;
	}
	Suit->Restore();
	return true;
}

UAnimSequenceBase* UDPArmourComponent::Anim(const TCHAR* Name) const
{
	return LoadObject<UAnimSequenceBase>(nullptr, *FString::Printf(TEXT("%sA_PhantomMech_%s.A_PhantomMech_%s"), SuitFolder, Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
}

void UDPArmourComponent::Apply()
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	USkeletalMesh* SuitMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/PhantomMech/SK_PhantomMech.SK_PhantomMech"));
	if (!Char || !SuitMesh)
	{
		return;
	}
	USkeletalMeshComponent* Mesh = Char->GetMesh();
	UCapsuleComponent* Capsule = Char->GetCapsuleComponent();
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	// he is Danny Fenton inside it: back to human first (the ghost form swaps meshes of its own)
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Char);
	OldMesh = Mesh->GetSkeletalMeshAsset();
	OldAnimClass = Mesh->GetAnimClass();
	OldMeshTransform = Mesh->GetRelativeTransform();
	OldMaterials = Mesh->GetMaterials();
	OldRadius = Capsule->GetUnscaledCapsuleRadius();
	OldHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
	OldWalk = Move->MaxWalkSpeed;
	OldTurn = Move->RotationRate;
	OldArm = Boom(Char) ? Boom(Char)->TargetArmLength : 0.f;
	// the suit: a bigger body, a heavier walk, the camera further back
	Capsule->SetCapsuleSize(OldRadius * 1.45f, OldHalfHeight * 1.3f);
	Mesh->SetSkeletalMeshAsset(SuitMesh);
	Mesh->EmptyOverrideMaterials();
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	const FBoxSphereBounds B = SuitMesh->GetBounds();
	const float Height = B.BoxExtent.Z * 2.f;
	const float Want = OldHalfHeight * 1.3f * 2.f * 1.05f;          // the suit stands a little taller than the capsule
	const float Scale = Height > 1.f ? Want / Height : 1.f;
	Mesh->SetRelativeScale3D(FVector(Scale));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, -OldHalfHeight * 1.3f - (B.Origin.Z - B.BoxExtent.Z) * Scale));
	Move->MaxWalkSpeed = OldWalk * 0.85f;
	Move->RotationRate = OldTurn * 0.6f;
	if (USpringArmComponent* Arm = Boom(Char)) { Arm->TargetArmLength = OldArm * 1.4f; }
	if (Progress)
	{
		Progress->SetPowersSuppressed(true);
		Progress->SetStoryFlag(TEXT("SuitWorn"));
	}
	bOn = true;
	Playing = nullptr;
	IdleTime = 0.f;
	UGameSoundLibrary::PlayGameSound(Char, TEXT("SuitEnter"), Char->GetActorLocation(), true);
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(Char)) { Combat->Flash(Char, FLinearColor(0.4f, 1.f, 0.6f), 0.4f); }
	UE_LOG(LogDannyPhantom, Log, TEXT("Armour: on (mesh scale %.2f)"), Scale);
}

void UDPArmourComponent::Restore()
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char || !bOn)
	{
		return;
	}
	USkeletalMeshComponent* Mesh = Char->GetMesh();
	Char->GetCapsuleComponent()->SetCapsuleSize(OldRadius, OldHalfHeight);
	Mesh->SetSkeletalMeshAsset(OldMesh);
	Mesh->SetRelativeTransform(OldMeshTransform);
	for (int32 i = 0; i < OldMaterials.Num(); ++i) { Mesh->SetMaterial(i, OldMaterials[i]); }
	Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Mesh->SetAnimInstanceClass(OldAnimClass);
	Char->GetCharacterMovement()->MaxWalkSpeed = OldWalk;
	Char->GetCharacterMovement()->RotationRate = OldTurn;
	if (USpringArmComponent* Arm = Boom(Char)) { Arm->TargetArmLength = OldArm; }
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Char))
	{
		Progress->SetPowersSuppressed(false);
		Progress->SetStoryFlag(TEXT("SuitWorn"), false);
	}
	bOn = false;
	UGameSoundLibrary::PlayGameSound(Char, TEXT("SuitExit"), Char->GetActorLocation(), true);
	UE_LOG(LogDannyPhantom, Log, TEXT("Armour: off"));
}

void UDPArmourComponent::Play(UAnimSequenceBase* AnimToPlay, bool bLoop, float Rate)
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char || !AnimToPlay || AnimToPlay == Playing)
	{
		return;
	}
	Playing = AnimToPlay;
	Char->GetMesh()->PlayAnimation(AnimToPlay, bLoop);
	Char->GetMesh()->SetPlayRate(Rate);
}

void UDPArmourComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!bOn || !Char)
	{
		return;
	}
	Charge -= ChargeDrainPerSecond * DeltaTime;
	if (Charge <= 0.f)
	{
		Charge = 100.f;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(Char)) { Missions->ShowTip(NSLOCTEXT("DP", "SuitDry", "The armour ran out of charge. It recharges in its pod.")); }
		Restore();
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	const float Speed = Char->GetVelocity().Size2D();
	if (UDPCombatSubsystem::LastDashTime > LastDashSeen && Now - UDPCombatSubsystem::LastDashTime < 0.2f)
	{
		LastDashSeen = UDPCombatSubsystem::LastDashTime;
		RollUntil = Now + 0.9f;
		Playing = nullptr;
		Play(Anim(TEXT("Roll_Dodge")), false, 1.3f);
	}
	if (Now < RollUntil)
	{
		return;
	}
	if (Move->IsFalling())
	{
		Play(Anim(TEXT("Jump_with_Arms_Open")), false);
		IdleTime = 0.f;
		return;
	}
	if (Speed > 20.f)
	{
		IdleTime = 0.f;
		Play(Speed > Move->MaxWalkSpeed * 0.6f ? Anim(TEXT("Running")) : Anim(TEXT("Walking")), true, FMath::Clamp(Speed / (Speed > Move->MaxWalkSpeed * 0.6f ? Move->MaxWalkSpeed : Move->MaxWalkSpeed * 0.5f), 0.6f, 1.4f));
		StepDistance += Speed * DeltaTime;
		if (StepDistance > 170.f)
		{
			StepDistance = 0.f;
			UGameSoundLibrary::PlayGameSound(Char, TEXT("SuitStep"), Char->GetActorLocation(), true);
		}
		return;
	}
	// standing: the main idle, and now and then one of the other two
	IdleTime += DeltaTime;
	if (IdleTime > 9.f)
	{
		IdleTime = 0.f;
		IdleVariant = 1 + (IdleVariant % 2);
		Playing = nullptr;
	}
	static const TCHAR* Idles[3] = { TEXT("Idle_5"), TEXT("Idle_8"), TEXT("Idle_10") };
	UAnimSequenceBase* Idle = Anim(Idles[IdleTime < 4.f ? IdleVariant : 0]);
	if (!Idle)
	{
		Play(Anim(TEXT("Walking")), true, 0.f);      // the idles are not imported yet: stand still on the walk's first pose
		return;
	}
	Play(Idle, true);
}

// ---------------------------------------------------------------------------------------------------------------------

ADPSuitStation::ADPSuitStation()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("SuitStation");
	Interactable->PromptText = NSLOCTEXT("DP", "SuitOn", "Put on the armour");
	Interactable->InteractRadius = 260.f;
}

void ADPSuitStation::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPSuitStation::HandleInteract);
	GetWorldTimerManager().SetTimer(RefreshTimer, this, &ADPSuitStation::Refresh, 0.5f, true, 0.2f);
}

void ADPSuitStation::Refresh()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const bool bUnlocked = RequiredStoryFlag.IsNone() || (Progress && Progress->HasStoryFlag(RequiredStoryFlag));
	const bool bWorn = UDPArmourComponent::IsWearing(Player);
	// after a reload with the suit on: put it back on
	if (!bWorn && Player && Progress && Progress->HasStoryFlag(TEXT("SuitWorn")) && bUnlocked)
	{
		UDPArmourComponent::EnterSuit(Player);
	}
	Interactable->PromptText = UDPArmourComponent::IsWearing(Player) ? NSLOCTEXT("DP", "SuitOff", "Take off the armour") : NSLOCTEXT("DP", "SuitOn", "Put on the armour");
	Interactable->bOnlyDuringObjective = !bUnlocked;        // (hidden until the suit is his)
	if (DisplaySuit) { DisplaySuit->SetActorHiddenInGame(UDPArmourComponent::IsWearing(Player)); }
}

void ADPSuitStation::HandleInteract(AActor* Interactor)
{
	APawn* Player = Cast<APawn>(Interactor);
	if (!Player)
	{
		return;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!RequiredStoryFlag.IsNone() && !(Progress && Progress->HasStoryFlag(RequiredStoryFlag)))
	{
		return;
	}
	if (UDPArmourComponent::IsWearing(Player)) { UDPArmourComponent::ExitSuit(Player); } else { UDPArmourComponent::EnterSuit(Player); }
	Refresh();
}
