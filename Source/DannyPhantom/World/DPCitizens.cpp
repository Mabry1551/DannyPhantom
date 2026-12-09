#include "World/DPCitizens.h"

#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Missions/DPMissionTypes.h"
#include "Core/DPProgressSubsystem.h"
#include "Missions/DPMissionSubsystem.h"

namespace
{
	const float CitizenHalfHeight = 88.f;
}

// ---- Citizen -----------------------------------------------------------------------------------------------

ADPCitizen::ADPCitizen()
{
	PrimaryActorTick.bCanEverTick = true;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(30.f, CitizenHalfHeight);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	Capsule->SetCanEverAffectNavigation(false);
	RootComponent = Capsule;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Capsule);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, -CitizenHalfHeight));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void ADPCitizen::Setup(ADPCitizenPath* InPath, float InDistance, int32 InDirection, float InSpeed, float InSide)
{
	Path = InPath;
	Distance = InDistance;
	Direction = InDirection >= 0 ? 1 : -1;
	Speed = InSpeed;
	Side = InSide;
	NextPause = FMath::FRandRange(InPath->PauseEvery.X, FMath::Max(InPath->PauseEvery.X, InPath->PauseEvery.Y));
	Place(true);
	PlayLoop(InPath->WalkAnimation);
}

void ADPCitizen::PlayLoop(UAnimationAsset* Anim)
{
	if (Anim && Anim != CurrentLoop)
	{
		CurrentLoop = Anim;
		Mesh->PlayAnimation(Anim, true);
	}
}

void ADPCitizen::Place(bool bSnapTurn)
{
	const ADPCitizenPath* P = Path.Get();
	if (!P)
	{
		return;
	}
	const USplineComponent* S = P->Spline;
	FVector Loc = S->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	FVector Dir = S->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World) * static_cast<float>(Direction);
	Dir.Z = 0.f;
	if (!Dir.Normalize())
	{
		Dir = FVector::ForwardVector;
	}
	const FVector Right(-Dir.Y, Dir.X, 0.f);
	Loc += Right * Side;

	// stand on whatever ground is under the route
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DPCitizenGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Loc + FVector(0.f, 0.f, 400.f), Loc - FVector(0.f, 0.f, 800.f), ECC_WorldStatic, Params))
	{
		Loc.Z = Hit.ImpactPoint.Z;
	}
	Loc.Z += CitizenHalfHeight * GetActorScale3D().Z;

	const FRotator Want(0.f, Dir.Rotation().Yaw, 0.f);
	const FRotator Now = bSnapTurn ? Want : FMath::RInterpTo(GetActorRotation(), Want, GetWorld()->GetDeltaSeconds(), 6.f);
	SetActorLocationAndRotation(Loc, Now, false, nullptr, ETeleportType::TeleportPhysics);
}

void ADPCitizen::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ADPCitizenPath* P = Path.Get();
	if (!P)
	{
		return;
	}

	// far from the player: hide and do nothing
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float DistSq = Player ? FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) : 0.f;
	// also out of the way while a cutscene plays, so nobody strolls through the shot
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const bool bFar = (Player && DistSq > FMath::Square(P->ActiveDistance)) || (Missions && Missions->IsCutscenePlaying() && !P->bStayDuringCutscenes) || P->bAwayForStory || bFled;
	if (bFar != bSleeping)
	{
		bSleeping = bFar;
		SetActorHiddenInGame(bFar);
		SetActorEnableCollision(!bFar);
		SetActorTickInterval(bFar ? 0.5f : 0.f);
	}
	if (bFar)
	{
		return;
	}

	if (P->bFleeing)
	{
		// run for the exit and be gone
		FVector Loc = GetActorLocation();
		FVector To = P->FleeGoal - Loc;
		To.Z = 0.f;
		const float Left = To.Size();
		if (Left < 120.f)
		{
			bFled = true;
			return;
		}
		const FVector Dir = To / Left;
		Loc += Dir * P->FleeSpeed * DeltaSeconds;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DPCitizenFlee), false, this);
		const float Half = CitizenHalfHeight * GetActorScale3D().Z;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Loc + FVector(0.f, 0.f, 60.f), Loc - FVector(0.f, 0.f, 600.f), ECC_WorldStatic, Params))
		{
			Loc.Z = Hit.ImpactPoint.Z + Half;
		}
		SetActorLocationAndRotation(Loc, FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Dir.Rotation().Yaw, 0.f), DeltaSeconds, 8.f), false, nullptr, ETeleportType::TeleportPhysics);
		PlayLoop(P->RunAnimation ? P->RunAnimation.Get() : P->WalkAnimation.Get());
		return;
	}
	if (P->bStandStill)
	{
		PlayLoop(P->IdleAnimation ? P->IdleAnimation.Get() : P->WalkAnimation.Get());
		if (P->bHaveFacePoint)
		{
			const FRotator Face(0.f, (P->FacePoint - GetActorLocation()).Rotation().Yaw, 0.f);
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, 4.f));
		}
		return;
	}

	// ghost Danny nearby: run the other way along the route for a while
	if (P->bGhostAbout && Player && DistSq < FMath::Square(P->ScareDistance))
	{
		if (ScaredFor <= 0.f)
		{
			// pick the way along the route that gets further from him
			const float Length0 = P->Spline->GetSplineLength();
			const FVector Ahead = P->Spline->GetLocationAtDistanceAlongSpline(FMath::Clamp(Distance + 300.f, 0.f, Length0), ESplineCoordinateSpace::World);
			const FVector Behind = P->Spline->GetLocationAtDistanceAlongSpline(FMath::Clamp(Distance - 300.f, 0.f, Length0), ESplineCoordinateSpace::World);
			Direction = FVector::DistSquared2D(Ahead, Player->GetActorLocation()) >= FVector::DistSquared2D(Behind, Player->GetActorLocation()) ? 1 : -1;
		}
		ScaredFor = 4.f;
	}
	ScaredFor = FMath::Max(0.f, ScaredFor - DeltaSeconds);
	const bool bPanic = P->IsPanicking() || ScaredFor > 0.f;
	if (PauseLeft > 0.f && !bPanic)
	{
		PauseLeft -= DeltaSeconds;
		PlayLoop(P->IdleAnimation ? P->IdleAnimation.Get() : P->WalkAnimation.Get());
		return;
	}
	// let the player by instead of walking into them
	if (Player && DistSq < FMath::Square(130.f) && !bPanic)
	{
		PlayLoop(P->IdleAnimation ? P->IdleAnimation.Get() : P->WalkAnimation.Get());
		return;
	}

	NextPause -= DeltaSeconds;
	if (NextPause <= 0.f && !bPanic)
	{
		PauseLeft = FMath::FRandRange(P->PauseFor.X, FMath::Max(P->PauseFor.X, P->PauseFor.Y));
		NextPause = FMath::FRandRange(P->PauseEvery.X, FMath::Max(P->PauseEvery.X, P->PauseEvery.Y));
		return;
	}

	const float Length = P->Spline->GetSplineLength();
	if (Length < 50.f)
	{
		return;
	}
	Distance += static_cast<float>(Direction) * Speed * (bPanic ? 2.8f : 1.f) * DeltaSeconds;
	if (P->Spline->IsClosedLoop())
	{
		Distance = FMath::Fmod(Distance + Length, Length);
	}
	else if (Distance >= Length)
	{
		Distance = Length;
		if (ScaredFor <= 0.f) { Direction = -1; }          // a scared one stays at the far end rather than running back at him
	}
	else if (Distance <= 0.f)
	{
		Distance = 0.f;
		if (ScaredFor <= 0.f) { Direction = 1; }
	}
	Place(false);
	PlayLoop(bPanic && P->RunAnimation ? P->RunAnimation.Get() : P->WalkAnimation.Get());
}

// ---- Path --------------------------------------------------------------------------------------------------

ADPCitizenPath::ADPCitizenPath()
{
	PrimaryActorTick.bCanEverTick = false;
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
}

void ADPCitizenPath::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	UpdateStory();
	GetWorldTimerManager().SetTimer(StoryTimer, this, &ADPCitizenPath::UpdateStory, 0.3f, true);
	const float Length = Spline->GetSplineLength();
	if (!World || Length < 50.f || CitizenCount <= 0)
	{
		return;
	}
	for (int32 i = 0; i < CitizenCount; ++i)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* Kind = ADPCitizen::StaticClass();
		if (CitizenClasses.Num() > 0)
		{
			if (UClass* Picked = CitizenClasses[(i + FMath::RandRange(0, CitizenClasses.Num() - 1)) % CitizenClasses.Num()])
			{
				Kind = Picked;
			}
		}
		ADPCitizen* Citizen = World->SpawnActor<ADPCitizen>(Kind, GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
		if (!Citizen)
		{
			continue;
		}
		const bool bOwnLook = Citizen->Mesh->GetSkeletalMeshAsset() != nullptr;
		if (!bOwnLook && Meshes.Num() > 0)
		{
			if (USkeletalMesh* Picked = Meshes[FMath::RandRange(0, Meshes.Num() - 1)])
			{
				Citizen->Mesh->SetSkeletalMeshAsset(Picked);
			}
		}
		const float Size = 1.f + FMath::FRandRange(-SizeVariation, SizeVariation);
		Citizen->SetActorScale3D(FVector(Size));
		if (!bOwnLook)
		{
			Citizen->Mesh->SetRelativeScale3D(FVector(MeshScale));
			Citizen->Mesh->SetRelativeRotation(FRotator(0.f, MeshYaw, 0.f));
		}
		if (!bOwnLook && Tints.Num() > 0 && !TintParameter.IsNone())
		{
			const FLinearColor Tint = Tints[FMath::RandRange(0, Tints.Num() - 1)];
			Citizen->Mesh->SetVectorParameterValueOnMaterials(TintParameter, FVector(Tint.R, Tint.G, Tint.B));
		}
		// spread along the route, half walking each way
		const float Start = Length * (static_cast<float>(i) + (bStandStill ? 0.5f : FMath::FRandRange(0.15f, 0.85f))) / static_cast<float>(CitizenCount);
		Citizen->Setup(this, Start, (i % 2 == 0) ? 1 : -1, FMath::FRandRange(WalkSpeedMin, FMath::Max(WalkSpeedMin, WalkSpeedMax)), KeepRight);
		Spawned.Add(Citizen);
	}
}

void ADPCitizenPath::UpdateStory()
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const FName Id = Active ? Active->MissionId : NAME_None;
	bAwayForStory = (ShowOnlyDuringMissions.Num() > 0 && !ShowOnlyDuringMissions.Contains(Id)) || (!Id.IsNone() && HideDuringMissions.Contains(Id));
	auto Tagged = [this](FName Tag) -> AActor*
	{
		if (!Tag.IsNone())
		{
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(Tag)) { return *It; }
			}
		}
		return nullptr;
	};
	if (!bHaveFacePoint)
	{
		if (const AActor* Face = Tagged(FaceTag))
		{
			FacePoint = Face->GetActorLocation();
			bHaveFacePoint = true;
		}
	}
	{
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		const FBoolProperty* Ghost = Pawn ? FindFProperty<FBoolProperty>(Pawn->GetClass(), TEXT("GoneGhost?")) : nullptr;
		const UDPProgressSubsystem* Trust = UDPProgressSubsystem::Get(this);
		bGhostAbout = bScaredOfGhosts && !bStandStill && Ghost && Ghost->GetPropertyValue_InContainer(Pawn)
			&& !(Trust && !GhostsWelcomeFlag.IsNone() && Trust->HasStoryFlag(GhostsWelcomeFlag));
	}
	if (!bFleeing && !FleeOnStoryFlag.IsNone())
	{
		const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		if (Progress && Progress->HasStoryFlag(FleeOnStoryFlag))
		{
			if (const AActor* Exit = Tagged(FleeToTag))
			{
				FleeGoal = Exit->GetActorLocation();
				bFleeing = true;
			}
			else
			{
				bAwayForStory = true;
			}
		}
	}
}

void ADPCitizenPath::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StoryTimer);
	for (ADPCitizen* Citizen : Spawned)
	{
		if (IsValid(Citizen))
		{
			Citizen->Destroy();
		}
	}
	Spawned.Reset();
	Super::EndPlay(EndPlayReason);
}
