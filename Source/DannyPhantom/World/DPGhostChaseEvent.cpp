#include "World/DPGhostChaseEvent.h"
#include "Core/DPProgressSubsystem.h"

#include "Animation/AnimationAsset.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DannyPhantom.h"
#include "Economy/EcoWalletSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "World/DPCitizens.h"
#include "UObject/ConstructorHelpers.h"

ADPGhostChaseEvent::ADPGhostChaseEvent()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Runner = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Runner"));
	Runner->SetupAttachment(RootComponent);
	Runner->SetUsingAbsoluteLocation(true);
	Runner->SetUsingAbsoluteRotation(true);
	Runner->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Runner->SetVisibility(false);
	GhostClass = TSoftClassPtr<APawn>(FSoftObjectPath(TEXT("/Game/AI/Evil/GenericGhost/BP_GenericGhost.BP_GenericGhost_C")));
}

void ADPGhostChaseEvent::BeginPlay()
{
	Super::BeginPlay();
	Ready = FMath::FRandRange(15.f, 60.f);
	GhostClassLoaded = GhostClass.LoadSynchronous();
	if (LookFrom)
	{
		USkeletalMesh* Mesh = nullptr;
		if (LookFrom->CitizenClasses.Num() > 0 && LookFrom->CitizenClasses[0])
		{
			const ADPCitizen* Proto = LookFrom->CitizenClasses[FMath::RandRange(0, LookFrom->CitizenClasses.Num() - 1)]->GetDefaultObject<ADPCitizen>();
			Mesh = Proto && Proto->Mesh ? Proto->Mesh->GetSkeletalMeshAsset() : nullptr;
		}
		if (!Mesh && LookFrom->Meshes.Num() > 0) { Mesh = LookFrom->Meshes[FMath::RandRange(0, LookFrom->Meshes.Num() - 1)]; }
		if (Mesh) { Runner->SetSkeletalMeshAsset(Mesh); }
		Runner->SetWorldScale3D(FVector(LookFrom->MeshScale));
		RunAnim = LookFrom->RunAnimation ? LookFrom->RunAnimation.Get() : LookFrom->WalkAnimation.Get();
		IdleAnim = LookFrom->IdleAnimation;
		MeshYaw = LookFrom->MeshYaw;
	}
}

bool ADPGhostChaseEvent::Allowed() const
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Missions && Missions->IsCutscenePlaying())
	{
		return false;
	}
	const UGameInstance* GI = GetGameInstance();
	const UDPDialogueSubsystem* Talk = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
	return !(Talk && Talk->IsPlaying()) && Runner->GetSkeletalMeshAsset() && GhostClassLoaded;
}

void ADPGhostChaseEvent::Start()
{
	if (!UDPProgressSubsystem::IsTutorialOver(this))
	{
		return;      // no ghosts in town during the tutorial
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Angle = FMath::FRandRange(0.f, 2.f * PI);
	const FVector At = GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * RunRadius;
	Ghost = GetWorld()->SpawnActor<APawn>(GhostClassLoaded.Get(), At + FVector(0.f, 0.f, 160.f), FRotator::ZeroRotator, Params);
	if (!Ghost)
	{
		Ready = 30.f;
		return;
	}
	if (AController* Brain = Ghost->GetController())
	{
		Brain->UnPossess();      // it only wants the townsperson; it is moved from here
		Brain->Destroy();
	}
	Ghost->OnDestroyed.AddDynamic(this, &ADPGhostChaseEvent::HandleGhostGone);
	Runner->SetVisibility(true);
	if (RunAnim) { Runner->PlayAnimation(RunAnim, true); }
	State = EState::Chase;
	Left = ChaseSeconds;
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCallout(NSLOCTEXT("DP", "ChaseBig", "GHOST ATTACK"), NSLOCTEXT("DP", "ChaseSmall", "A ghost is chasing someone nearby: help them"), FLinearColor(0.3f, 1.f, 0.45f));
	}
	ADPCitizen::PanicAt(this, At, 2500.f);
	UE_LOG(LogDannyPhantom, Log, TEXT("Side event: a ghost chases a townsperson at %s"), *GetActorNameOrLabel());
}

void ADPGhostChaseEvent::HandleGhostGone(AActor*)
{
	if (State == EState::Chase)
	{
		Finish(true);
	}
}

void ADPGhostChaseEvent::Finish(bool bSaved)
{
	State = EState::After;
	Left = 6.f;
	Ready = Cooldown;
	if (Ghost && !Ghost->IsActorBeingDestroyed())
	{
		Ghost->OnDestroyed.RemoveAll(this);
		Ghost->Destroy();       // it got bored and flew off
	}
	Ghost = nullptr;
	if (IdleAnim) { Runner->PlayAnimation(IdleAnim, true); }
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCallout(bSaved ? NSLOCTEXT("DP", "SavedBig", "TOWNSPERSON SAVED") : FText::GetEmpty(), bSaved ? FText::Format(NSLOCTEXT("DP", "SavedSmall", "They won't forget it. +${0}"), FText::AsNumber(RewardMoney)) : FText::GetEmpty(), FLinearColor(0.3f, 1.f, 0.45f));
	}
	if (bSaved)
	{
		UDPReputationGlue::Fire(this, TEXT("PersonProtected"), Runner->GetComponentLocation());
		if (UEcoWalletSubsystem* Wallet = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>() : nullptr)
		{
			Wallet->AddMoney(RewardMoney, NSLOCTEXT("DP", "MoneySaved", "Saved a townsperson"));
		}
	}
}

void ADPGhostChaseEvent::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (State == EState::Idle)
	{
		Ready -= DeltaSeconds;
		CheckTimer -= DeltaSeconds;
		if (Ready > 0.f || CheckTimer > 0.f || !Player)
		{
			return;
		}
		CheckTimer = 2.f;
		const float D = FVector::Dist2D(Player->GetActorLocation(), GetActorLocation());
		if (D < StartWithin && D > NotCloserThan && Allowed())
		{
			Start();
		}
		return;
	}
	if (State == EState::After)
	{
		Left -= DeltaSeconds;
		if (Left <= 0.f)
		{
			Runner->SetVisibility(false);
			Runner->Stop();
			State = EState::Idle;
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this)) { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }
		}
		return;
	}
	// the chase: the person runs a wobbly loop round this spot, the ghost close behind
	Left -= DeltaSeconds;
	if (Left <= 0.f || !Ghost)
	{
		Finish(false);
		return;
	}
	const float Speed = 430.f;
	Angle += Speed / FMath::Max(RunRadius, 100.f) * DeltaSeconds;
	const float R = RunRadius * (1.f + 0.18f * FMath::Sin(Angle * 3.f));
	FVector At = GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * R;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 500.f), At - FVector(0.f, 0.f, 1500.f), ECC_Visibility))
	{
		At.Z = Hit.ImpactPoint.Z;
	}
	const FVector Ahead(-FMath::Sin(Angle), FMath::Cos(Angle), 0.f);
	Runner->SetWorldLocationAndRotation(At, FRotator(0.f, Ahead.Rotation().Yaw + MeshYaw, 0.f));
	const FVector GhostTo = At - Ahead * 260.f + FVector(0.f, 0.f, 150.f + 25.f * FMath::Sin(Angle * 6.f));
	const FVector Step = GhostTo - Ghost->GetActorLocation();
	Ghost->SetActorLocationAndRotation(Ghost->GetActorLocation() + Step.GetClampedToMaxSize(Speed * 1.4f * DeltaSeconds), Ahead.Rotation());
}
