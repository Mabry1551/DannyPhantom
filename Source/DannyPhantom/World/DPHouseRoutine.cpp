#include "World/DPHouseRoutine.h"

#include "Missions/DPMissionActors.h"
#include "Missions/DPMissionTypes.h"

#include "AIController.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "World/DPMissionPlacement.h"

ADPHouseRoutine::ADPHouseRoutine()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPHouseRoutine::BeginPlay()
{
	Super::BeginPlay();
	States.SetNum(Members.Num());
	for (int32 i = 0; i < Members.Num(); ++i)
	{
		const FDPRoutineMember& M = Members[i];
		FState& S = States[i];
		S.Wait = FMath::FRandRange(3.f, 12.f);       // they do not all set off at once
		for (const TObjectPtr<AActor>& F : M.Followers)
		{
			S.Offsets.Add(F && M.Who ? F->GetActorLocation() - M.Who->GetActorLocation() : FVector::ZeroVector);
		}
		if (ACharacter* C = Cast<ACharacter>(M.Who.Get()))
		{
			// a plain walking brain, so their own wandering logic does not fight the routine
			AController* Brain = C->GetController();
			if (Brain && Brain->GetClass() != AAIController::StaticClass())
			{
				Brain->UnPossess();
				Brain->Destroy();
				Brain = nullptr;
			}
			if (!Brain)
			{
				if (AAIController* AI = GetWorld()->SpawnActor<AAIController>()) { AI->Possess(C); }
			}
		}
	}
}

bool ADPHouseRoutine::IsAway(const FDPRoutineMember& M) const
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (!Active)
	{
		return false;
	}
	if (M.AwayMissions.Contains(Active->MissionId))
	{
		return true;
	}
	FDPObjective Step;
	return M.AwayAtNightInMissions.Contains(Active->MissionId) && Missions->GetCurrentObjective(Step) && Step.bNight;
}

bool ADPHouseRoutine::IsPlacedByMission(const AActor* Who) const
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (!Active)
	{
		return false;
	}
	for (TActorIterator<ADPMissionPlacement> It(GetWorld()); It; ++It)
	{
		if (It->Target == Who && It->Missions.Contains(Active->MissionId))
		{
			return true;
		}
	}
	return false;
}

void ADPHouseRoutine::SendTo(int32 Index, int32 Spot)
{
	const FDPRoutineMember& M = Members[Index];
	FState& S = States[Index];
	ACharacter* C = Cast<ACharacter>(M.Who.Get());
	if (!C || !M.Spots.IsValidIndex(Spot) || !M.Spots[Spot])
	{
		return;
	}
	S.Spot = Spot;
	S.bWalking = true;
	S.Walking = 0.f;
	C->GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	if (AAIController* AI = Cast<AAIController>(C->GetController()))
	{
		AI->MoveToLocation(M.Spots[Spot]->GetActorLocation(), 50.f, false, true, true, true);
	}
}

void ADPHouseRoutine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const bool bCutscene = Missions && Missions->IsCutscenePlaying();
	for (int32 i = 0; i < Members.Num() && i < States.Num(); ++i)
	{
		const FDPRoutineMember& M = Members[i];
		FState& S = States[i];
		ACharacter* C = Cast<ACharacter>(M.Who.Get());
		if (!C || C->ActorHasTag(TEXT("DP_RanAway")))
		{
			continue;       // they ran from the ghost: the watcher brings them back
		}
		// a mission that lists this person as one of its own characters is in charge of them (e.g. the parents leaving in M2)
		if (const ADPStoryNPC* Npc = Cast<ADPStoryNPC>(C))
		{
			const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
			if (Active && Npc->OnlyDuringMissions.Contains(Active->MissionId))
			{
				continue;
			}
		}
		// always home unless the story has them away
		const bool bAway = IsAway(M);
		if (C->IsHidden() != bAway)
		{
			C->SetActorHiddenInGame(bAway);
			C->SetActorEnableCollision(!bAway);
			for (const TObjectPtr<AActor>& F : M.Followers) { if (F) { F->SetActorHiddenInGame(bAway); } }
		}
		if (bAway || bCutscene || IsPlacedByMission(C) || M.Spots.Num() == 0)
		{
			continue;
		}
		if (S.bWalking)
		{
			S.Walking += DeltaSeconds;
			const AActor* Goal = M.Spots.IsValidIndex(S.Spot) ? M.Spots[S.Spot].Get() : nullptr;
			if (!Goal || FVector::Dist2D(C->GetActorLocation(), Goal->GetActorLocation()) < 80.f || S.Walking > 40.f)
			{
				S.bWalking = false;
				S.Wait = FMath::FRandRange(M.StaySeconds.X, FMath::Max(M.StaySeconds.X, M.StaySeconds.Y));
				if (S.Walking > 40.f) { if (AAIController* AI = Cast<AAIController>(C->GetController())) { AI->StopMovement(); } }   // stuck: stay put, try elsewhere later
				if (Goal) { C->SetActorRotation(FRotator(0.f, Goal->GetActorRotation().Yaw, 0.f)); }
			}
		}
		else
		{
			S.Wait -= DeltaSeconds;
			if (S.Wait <= 0.f)
			{
				int32 Next = FMath::RandRange(0, M.Spots.Num() - 1);
				if (Next == S.Spot && M.Spots.Num() > 1) { Next = (Next + 1) % M.Spots.Num(); }
				SendTo(i, Next);
			}
		}
		// their talk points stay beside them
		for (int32 f = 0; f < M.Followers.Num() && f < S.Offsets.Num(); ++f)
		{
			if (AActor* F = M.Followers[f]) { F->SetActorLocation(C->GetActorLocation() + S.Offsets[f]); }
		}
	}
}
