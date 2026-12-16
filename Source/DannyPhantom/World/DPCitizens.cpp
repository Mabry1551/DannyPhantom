#include "World/DPCitizens.h"

#include "Powers/DPOvershadowSubsystem.h"

#include "World/DPZoneSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "Reputation/RepSubsystem.h"

#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/TextRenderComponent.h"
#include "Camera/PlayerCameraManager.h"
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
#include "Missions/DPInteractableComponent.h"
#include "Engine/Engine.h"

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

void ADPCitizen::MakeTalker(const TArray<FName>& Scenes)
{
	UDPInteractableComponent* Talk = NewObject<UDPInteractableComponent>(this, TEXT("Talk"));
	Talk->InteractTag = TEXT("TownTalk");
	Talk->PromptText = NSLOCTEXT("DP", "TownTalk", "Talk");
	Talk->InteractRadius = 230.f;
	Talk->bNotAsGhost = true;
	Talk->bYieldToObjectives = true;
	Talk->RandomScenes = Scenes;
	Talk->PhantomScenes = { TEXT("TownPhantom1"), TEXT("TownPhantom2"), TEXT("TownPhantom3"), TEXT("TownPhantom4") };      // only heard from people who are big fans of Phantom
	Talk->RegisterComponent();
	Talk->OnInteracted.AddDynamic(this, &ADPCitizen::HandleTalk);
}

void ADPCitizen::HandleTalk(AActor*)
{
	TalkLeft = 7.f;       // stop and face Danny for the length of a short exchange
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
	Loc += Right * (Side + Dodge);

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

float ADPCitizen::LastCheer = -100.f;

float DPStepAside(const AActor* Walker, const AActor* Blocker, const FVector& OnRoute, const FVector& Dir, float Dodge, float DeltaSeconds, bool& bMustWait)
{
	bMustWait = false;
	float Want = 0.f;
	UWorld* World = Walker ? Walker->GetWorld() : nullptr;
	if (World && Blocker)
	{
		const FVector Right(-Dir.Y, Dir.X, 0.f);
		const FVector To = Blocker->GetActorLocation() - OnRoute;
		const float Ahead = FVector::DotProduct(To, Dir);
		const float Across = FVector::DotProduct(To, Right);
		constexpr float Clear = 115.f;       // shoulder past shoulder
		if (FMath::Abs(To.Z) < 220.f && Ahead > -80.f && Ahead < 320.f && FMath::Abs(Across) < Clear)
		{
			// the far side from him first; a wall there, the other side; both shut, wait for him to move
			const float First = Across > 0.f ? Across - Clear : Across + Clear;
			const float Second = Across > 0.f ? Across + Clear : Across - Clear;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(DPStepAside), false, Walker);
			Query.AddIgnoredActor(Blocker);
			const FVector Chest = OnRoute + FVector(0.f, 0.f, 90.f);
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, Chest, Chest + Right * First, ECC_WorldStatic, Query)) { Want = First; }
			else if (!World->LineTraceSingleByChannel(Hit, Chest, Chest + Right * Second, ECC_WorldStatic, Query)) { Want = Second; }
			else
			{
				Want = Dodge;
				bMustWait = Ahead > 0.f && Ahead < 130.f;
			}
		}
	}
	return FMath::FInterpTo(Dodge, Want, DeltaSeconds, 5.f);
}

void ADPCitizen::PanicAt(const UObject* WorldContext, const FVector& Where, float Radius)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return;
	}
	static const FText Shouts[] = {
		NSLOCTEXT("DP", "Blast1", "Whoa! That car just blew up!"), NSLOCTEXT("DP", "Blast2", "Get back! Get back!"),
		NSLOCTEXT("DP", "Blast3", "My insurance does NOT cover ghosts!"), NSLOCTEXT("DP", "Blast4", "Everybody run!"),
		NSLOCTEXT("DP", "Blast5", "Was that the ghost kid?!") };
	int32 Shouted = 0;
	for (TActorIterator<ADPCitizen> It(World); It; ++It)
	{
		ADPCitizen* C = *It;
		const ADPCitizenPath* P = C->Path.Get();
		if (!P || P->bStandStill || C->bSleeping || FVector::DistSquared(C->GetActorLocation(), Where) > FMath::Square(Radius))
		{
			continue;
		}
		C->PanicLeft = FMath::Max(C->PanicLeft, 6.f);
		C->PanicDir = (C->GetActorLocation() - Where).GetSafeNormal2D();
		C->TalkLeft = 0.f;
		if (Shouted < 4)
		{
			C->Shout(Shouts[FMath::RandRange(0, UE_ARRAY_COUNT(Shouts) - 1)], FColor(255, 150, 60));
		}
		++Shouted;
	}
	if (Shouted >= 3)
	{
		UDPReputationGlue::Fire(WorldContext, TEXT("ScaredPeople"), Where);
	}
}

void ADPCitizen::Shout(const FText& Line, const FColor& Colour)
{
	if (!ShoutText)
	{
		ShoutText = NewObject<UTextRenderComponent>(this, TEXT("Shout"));
		ShoutText->SetupAttachment(GetRootComponent());
		ShoutText->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
		ShoutText->SetHorizontalAlignment(EHTA_Center);
		ShoutText->SetWorldSize(24.f);
		ShoutText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShoutText->RegisterComponent();
	}
	ShoutText->SetText(Line);
	ShoutText->SetTextRenderColor(Colour);
	ShoutText->SetVisibility(true);
	ShoutLeft = 1.8f;
}

bool ADPCitizen::CanSee(const AActor* Who) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DPCitizenSees), false, this);
	Params.AddIgnoredActor(Who);
	return !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0.f, 0.f, 60.f), Who->GetActorLocation(), ECC_Visibility, Params);
}

void ADPCitizen::SetOvershadowPose(bool bMoving)
{
	if (const ADPCitizenPath* P = Path.Get())
	{
		PlayLoop(bMoving || !P->IdleAnimation ? P->WalkAnimation.Get() : P->IdleAnimation.Get());
	}
	else if (OwnWalk)
	{
		PlayLoop(bMoving || !OwnIdle ? OwnWalk.Get() : OwnIdle.Get());
	}
}

void ADPCitizen::ReleaseFromOvershadow(const FText& Line)
{
	if (const ADPCitizenPath* P = Path.Get())
	{
		// carry on from the nearest point of their route, starting from where they were left standing
		const FVector Here = GetActorLocation();
		Distance = P->Spline->GetDistanceAlongSplineAtSplineInputKey(P->Spline->FindInputKeyClosestToWorldLocation(Here));
		FVector Dir = P->Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World) * static_cast<float>(Direction);
		Dir.Z = 0.f;
		if (Dir.Normalize())
		{
			const FVector OnRoute = P->Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
			Dodge = FMath::Clamp(FVector::DotProduct(Here - OnRoute, FVector(-Dir.Y, Dir.X, 0.f)) - Side, -800.f, 800.f);
		}
	}
	PanicLeft = 0.f;
	ScaredFor = 0.f;
	TalkLeft = 0.f;
	PauseLeft = 2.6f;
	Shout(Line, FColor(170, 255, 170));
	SetOvershadowPose(false);
}

void ADPCitizen::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ADPCitizenPath* P = Path.Get();
	if (!P || UDPOvershadowSubsystem::IsHost(this))
	{
		// (while Danny is inside them, the Overshadow code moves them; people with no route, like the town life
		// people, are moved by the town life: only their words from being let go of are left to fade here)
		if (!P && ShoutLeft > 0.f && ShoutText)
		{
			ShoutLeft -= DeltaSeconds;
			if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
			{
				ShoutText->SetWorldRotation(FRotator(0.f, (Cam->GetCameraLocation() - ShoutText->GetComponentLocation()).Rotation().Yaw, 0.f));
			}
			if (ShoutLeft <= 0.f) { ShoutText->SetVisibility(false); }
		}
		return;
	}

	// far from the player: hide and do nothing
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float DistSq = Player ? FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) : 0.f;
	// also out of the way while a cutscene plays, so nobody strolls through the shot
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (bHiding && DistSq > FMath::Square(4000.f))
	{
		bHiding = false;      // he is long gone: back to their walk
	}
	const bool bFar = (Player && DistSq > FMath::Square(P->ActiveDistance)) || (Missions && Missions->IsCutscenePlaying() && !P->bStayDuringCutscenes) || P->bAwayForStory || bFled || bHiding;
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

	if (ShoutLeft > 0.f && ShoutText)
	{
		ShoutLeft -= DeltaSeconds;
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			ShoutText->SetWorldRotation(FRotator(0.f, (Cam->GetCameraLocation() - ShoutText->GetComponentLocation()).Rotation().Yaw, 0.f));
		}
		if (ShoutLeft <= 0.f) { ShoutText->SetVisibility(false); }
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FBoolProperty* GhostProp = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?")) : nullptr;
	const bool bGhostNow = GhostProp && GhostProp->GetPropertyValue_InContainer(Player) && !UDPOvershadowSubsystem::IsOvershadowing(this);
	// what this person thinks of ghost Danny: their own memory of him on top of their zone's and the town's mood
	ReactionCheck -= DeltaSeconds;
	if (bGhostNow && ReactionCheck <= 0.f && DistSq < FMath::Square(2500.f))
	{
		ReactionCheck = 0.5f;
		Reaction = UDPReputationGlue::ReactionOf(this);
		if (P->bGhostsWelcome && Reaction < ERepReaction::Neutral) { Reaction = ERepReaction::Neutral; }
	}
	if (!bGhostNow || Reaction != ERepReaction::Fan) { ApproachLeft = 0.f; }
	// ghost Danny in plain sight and they are terrified of him: scream and run for their life
	if (PanicLeft <= 0.f && P->bGhostAbout && Reaction == ERepReaction::Flee && !P->bStandStill && Player && DistSq < FMath::Square(P->ScareDistance * 1.8f) && CanSee(Player))
	{
		static const FText Screams[] = {
			NSLOCTEXT("DP", "Scream1", "GHOST!!"), NSLOCTEXT("DP", "Scream2", "Run! It's the ghost kid!"), NSLOCTEXT("DP", "Scream3", "Not again! Get away!"),
			NSLOCTEXT("DP", "Scream4", "Somebody call the Fentons!"), NSLOCTEXT("DP", "Scream5", "It's coming this way!") };
		Shout(Screams[FMath::RandRange(0, UE_ARRAY_COUNT(Screams) - 1)], FColor(255, 70, 60));
		PanicLeft = 7.f;
		PanicDir = (GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
		TalkLeft = 0.f;
		UDPReputationGlue::Fire(this, TEXT("SeenAsGhost"), GetActorLocation(), this);       // and they think a little worse of him for it
	}
	if (PanicLeft > 0.f)
	{
		PanicLeft -= DeltaSeconds;
		FVector Loc = GetActorLocation();
		if (Player)
		{
			const FVector Away = (Loc - Player->GetActorLocation()).GetSafeNormal2D();
			PanicDir = (PanicDir + Away * DeltaSeconds * 1.5f).GetSafeNormal2D();       // keep putting distance between them
		}
		// a wall or car ahead: veer, and if both sides are shut, turn back
		FHitResult Wall;
		FCollisionQueryParams WallParams(SCENE_QUERY_STAT(DPCitizenPanic), false, this);
		const FVector Chest = Loc + FVector(0.f, 0.f, 20.f);
		for (const float Turn : { 0.f, 60.f, -60.f, 120.f, -120.f, 180.f })
		{
			const FVector Try = PanicDir.RotateAngleAxis(Turn, FVector::UpVector);
			if (!GetWorld()->LineTraceSingleByChannel(Wall, Chest, Chest + Try * 140.f, ECC_WorldStatic, WallParams))
			{
				PanicDir = Try;
				break;
			}
		}
		Loc += PanicDir * P->FleeSpeed * 1.35f * DeltaSeconds;
		FHitResult Ground;
		if (GetWorld()->LineTraceSingleByChannel(Ground, Loc + FVector(0.f, 0.f, 120.f), Loc - FVector(0.f, 0.f, 600.f), ECC_WorldStatic, WallParams))
		{
			Loc.Z = Ground.ImpactPoint.Z + CitizenHalfHeight * GetActorScale3D().Z;
		}
		SetActorLocationAndRotation(Loc, FMath::RInterpTo(GetActorRotation(), FRotator(0.f, PanicDir.Rotation().Yaw, 0.f), DeltaSeconds, 10.f), false, nullptr, ETeleportType::TeleportPhysics);
		PlayLoop(P->RunAnimation ? P->RunAnimation.Get() : P->WalkAnimation.Get());
		if (PanicLeft <= 0.f)
		{
			if (DistSq > FMath::Square(2500.f)) { bHiding = true; }       // far enough to slip away unseen
			else { PanicLeft = 1.f; }                                       // still too close: keep running
		}
		return;
	}
	// wary of him: stop and watch him; if he comes right up to them they stop staring and walk off (below)
	if (bGhostNow && P->bGhostAbout && Reaction == ERepReaction::Wary && Player)
	{
		if (DistSq < FMath::Square(450.f))
		{
			TalkLeft = 0.f;
		}
		else if (TalkLeft <= 0.f && DistSq < FMath::Square(1200.f) && Now >= NextLook && CanSee(Player))
		{
			static const FText Wary[] = {
				NSLOCTEXT("DP", "Wary1", "Keep your distance, ghost."), NSLOCTEXT("DP", "Wary2", "I've got my eye on you."),
				NSLOCTEXT("DP", "Wary3", "Don't try anything funny."), NSLOCTEXT("DP", "Wary4", "Just float along, okay?") };
			if (FMath::FRand() < 0.4f) { Shout(Wary[FMath::RandRange(0, UE_ARRAY_COUNT(Wary) - 1)], FColor(220, 200, 160)); }
			TalkLeft = 2.5f;
			NextLook = Now + 8.f;
		}
	}
	// not sure about him: a quick look, now and then
	if (bGhostNow && Reaction == ERepReaction::Neutral && Player && TalkLeft <= 0.f && DistSq < FMath::Square(900.f) && Now >= NextLook && CanSee(Player))
	{
		TalkLeft = 1.2f;
		NextLook = Now + 25.f;
	}
	// a big fan: walk up to him (along their route) and say hello
	if (bGhostNow && Reaction == ERepReaction::Fan && !P->bStandStill && Player && TalkLeft <= 0.f && Now >= NextCheer)
	{
		if (DistSq < FMath::Square(320.f))
		{
			static const FText Fans[] = {
				NSLOCTEXT("DP", "Fan1", "Phantom! Can I get an autograph?"), NSLOCTEXT("DP", "Fan2", "I knew you were one of the good ones!"),
				NSLOCTEXT("DP", "Fan3", "Wait till I tell everyone I met you!"), NSLOCTEXT("DP", "Fan4", "You're my favourite ghost. My only favourite ghost.") };
			Shout(Fans[FMath::RandRange(0, UE_ARRAY_COUNT(Fans) - 1)], FColor(90, 220, 255));
			TalkLeft = 4.f;
			NextCheer = Now + 60.f;
			LastCheer = Now;
			ApproachLeft = 0.f;
		}
		else if (ApproachLeft <= 0.f && DistSq < FMath::Square(1500.f) && CanSee(Player))
		{
			const float Length0 = P->Spline->GetSplineLength();
			const FVector Ahead = P->Spline->GetLocationAtDistanceAlongSpline(FMath::Clamp(Distance + 300.f, 0.f, Length0), ESplineCoordinateSpace::World);
			const FVector Behind = P->Spline->GetLocationAtDistanceAlongSpline(FMath::Clamp(Distance - 300.f, 0.f, Length0), ESplineCoordinateSpace::World);
			Direction = FVector::DistSquared2D(Ahead, Player->GetActorLocation()) <= FVector::DistSquared2D(Behind, Player->GetActorLocation()) ? 1 : -1;
			ApproachLeft = 8.f;
			PauseLeft = 0.f;
		}
	}
	// people who like him turn and cheer (fans in a crowd that stands still cheer too)
	if (bGhostNow && TalkLeft <= 0.f && Player && DistSq < FMath::Square(900.f) && Now >= NextCheer && Now - LastCheer > 1.5f
		&& (Reaction == ERepReaction::Friendly || (Reaction == ERepReaction::Fan && P->bStandStill)) && CanSee(Player))
	{
		static const FText Cheers[] = {
			NSLOCTEXT("DP", "Cheer1", "Thanks, Phantom!"), NSLOCTEXT("DP", "Cheer2", "Hey, it's the hero!"),
			NSLOCTEXT("DP", "Cheer3", "Our street's quiet again. Thank you!"), NSLOCTEXT("DP", "Cheer4", "Go get 'em, Phantom!") };
		Shout(Cheers[FMath::RandRange(0, UE_ARRAY_COUNT(Cheers) - 1)], FColor(110, 255, 140));
		TalkLeft = 2.5f;       // stop and face him for a moment
		NextCheer = Now + 60.f;
		LastCheer = Now;
	}

	if (TalkLeft > 0.f && !P->bFleeing && ScaredFor <= 0.f)
	{
		TalkLeft -= DeltaSeconds;
		PlayLoop(P->IdleAnimation ? P->IdleAnimation.Get() : P->WalkAnimation.Get());
		if (Player)
		{
			const float Yaw = (Player->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Yaw, 0.f), DeltaSeconds, 6.f));
		}
		if (TalkLeft <= 0.f && !P->bStandStill)
		{
			PlayLoop(P->WalkAnimation);
		}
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

	// ghost Danny nearby: run the other way along the route for a while (the terrified from further off, the wary only when he is right there)
	const float KeepAway = Reaction == ERepReaction::Flee ? P->ScareDistance : (Reaction == ERepReaction::Wary ? 450.f : 0.f);
	if (P->bGhostAbout && Player && DistSq < FMath::Square(KeepAway))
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
	ApproachLeft = FMath::Max(0.f, ApproachLeft - DeltaSeconds);
	const bool bPanic = P->IsPanicking() || ScaredFor > 0.f;
	if (PauseLeft > 0.f && !bPanic && ApproachLeft <= 0.f)
	{
		PauseLeft -= DeltaSeconds;
		PlayLoop(P->IdleAnimation ? P->IdleAnimation.Get() : P->WalkAnimation.Get());
		return;
	}
	// walk round the player instead of through them; wait only when there's no room on either side
	if (Player && DistSq < FMath::Square(450.f) && !bPanic)
	{
		FVector Dir = P->Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World) * static_cast<float>(Direction);
		Dir.Z = 0.f;
		if (Dir.Normalize())
		{
			const FVector OnRoute = P->Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World) + FVector(-Dir.Y, Dir.X, 0.f) * Side;
			bool bWait = false;
			Dodge = DPStepAside(this, Player, OnRoute, Dir, Dodge, DeltaSeconds, bWait);
			if (bWait)
			{
				PlayLoop(P->IdleAnimation ? P->IdleAnimation.Get() : P->WalkAnimation.Get());
				return;
			}
		}
	}
	else if (Dodge != 0.f)
	{
		Dodge = FMath::FInterpTo(Dodge, 0.f, DeltaSeconds, 4.f);
	}

	NextPause -= DeltaSeconds;
	if (NextPause <= 0.f && !bPanic && ApproachLeft <= 0.f)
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
	Distance += static_cast<float>(Direction) * Speed * (bPanic ? 2.8f : (ApproachLeft > 0.f ? 1.4f : 1.f)) * DeltaSeconds;
	if (P->Spline->IsClosedLoop())
	{
		Distance = FMath::Fmod(Distance + Length, Length);
	}
	else if (Distance >= Length)
	{
		Distance = Length;
		if (ScaredFor <= 0.f) { Direction = -1; }          // a scared one stays at the far end rather than running back at him
		ApproachLeft = 0.f;                                 // and a fan whose route goes no nearer gives up
	}
	else if (Distance <= 0.f)
	{
		Distance = 0.f;
		if (ScaredFor <= 0.f) { Direction = 1; }
		ApproachLeft = 0.f;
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
	// ordinary street walkers thin out in a haunted zone and fill up in a freed one (placed groups keep their numbers)
	const int32 People = (bStandStill || ShowOnlyDuringMissions.Num() > 0) ? CitizenCount
		: FMath::Max(1, FMath::RoundToInt(CitizenCount * UDPZoneSubsystem::PeopleScaleAt(this, GetActorLocation())));
	for (int32 i = 0; i < People; ++i)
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
		const float Start = Length * (static_cast<float>(i) + (bStandStill ? 0.5f : FMath::FRandRange(0.15f, 0.85f))) / static_cast<float>(People);
		Citizen->Setup(this, Start, (i % 2 == 0) ? 1 : -1, FMath::FRandRange(WalkSpeedMin, FMath::Max(WalkSpeedMin, WalkSpeedMax)), KeepRight);
		// reputation: the same place on the same route is the same person every time the level loads
		Citizen->Tags.Add(URepSubsystem::PersonTag);
		Citizen->Tags.Add(FName(*FString::Printf(TEXT("RepId:%s/%s_%d"), *UGameplayStatics::GetCurrentLevelName(this, true), *GetName(), i)));
		if (TalkScenes.Num() > 0 && FMath::FRand() < TalkShare)
		{
			Citizen->MakeTalker(TalkScenes);
		}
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
		bGhostsWelcome = Trust && !GhostsWelcomeFlag.IsNone() && Trust->HasStoryFlag(GhostsWelcomeFlag);
		bGhostAbout = bScaredOfGhosts && !bStandStill && Ghost && Ghost->GetPropertyValue_InContainer(Pawn) && !UDPOvershadowSubsystem::IsOvershadowing(this);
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
