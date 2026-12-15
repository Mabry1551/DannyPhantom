#include "Bosses/DPPlasmiusDuel.h"

#include "Combat/DPPlayerGuardSubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Core/DPPowerLibrary.h"
#include "DannyPhantom.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarDPVladCopies(TEXT("DP.VladCopies"), 4, TEXT("Road trip, first Plasmius fight: how many copies of himself he fights with."));
static TAutoConsoleVariable<float> CVarDPVladLossSeconds(TEXT("DP.VladLossSeconds"), 60.f, TEXT("Road trip, first Plasmius fight: it ends after this many seconds (Danny is meant to lose it)."));
static TAutoConsoleVariable<float> CVarDPVladLossHealth(TEXT("DP.VladLossHealth"), 0.3f, TEXT("Road trip, first Plasmius fight: it also ends when Danny's health is down to this share of full (0.3 = 30%)."));
static TAutoConsoleVariable<float> CVarDPVladShotEvery(TEXT("DP.VladShotEvery"), 2.5f, TEXT("Road trip, second Plasmius fight: seconds between his shots at Jack."));
static TAutoConsoleVariable<int32> CVarDPVladShotsToBlock(TEXT("DP.VladShotsToBlock"), 5, TEXT("Road trip, second Plasmius fight: how many shots at Jack Danny has to get in the way of."));
static TAutoConsoleVariable<int32> CVarDPVladJackHits(TEXT("DP.VladJackHits"), 3, TEXT("Road trip, second Plasmius fight: after this many hits on Jack the count of blocked shots starts again."));
static TAutoConsoleVariable<int32> CVarDPVladShieldHits(TEXT("DP.VladShieldHits"), 2, TEXT("Road trip, second Plasmius fight: how many hits crack his shield and end the fight."));

namespace
{
	const TCHAR* HealthStat = TEXT("NewEnumerator0");
	const TCHAR* MaxHealthStat = TEXT("NewEnumerator1");
	const TCHAR* PlasmiusPath = TEXT("/Game/AI/Evil/VladMasters/BP_Plasmius.BP_Plasmius_C");

	FText BossName() { return NSLOCTEXT("DP", "PlasmiusBossName", "Vlad Plasmius"); }
}

ADPPlasmiusDuel::ADPPlasmiusDuel()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FClassFinder<AActor> Shot(TEXT("/Game/Powers/EctoBallPlasmius/BP_PlasmiusOrb"));
	if (Shot.Succeeded())
	{
		ShotClass = Shot.Class;
	}
}

void ADPPlasmiusDuel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Stage != EStage::Idle)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this)) { Missions->SetBossBar(FText::GetEmpty(), 0.f); }
	}
	Super::EndPlay(EndPlayReason);
}

AActor* ADPPlasmiusDuel::FindTagged(FName Tag) const
{
	if (Tag.IsNone() || !GetWorld())
	{
		return nullptr;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(Tag)) { return *It; }
	}
	return nullptr;
}

FVector ADPPlasmiusDuel::PointOrHere(FName Tag) const
{
	const AActor* Point = FindTagged(Tag);
	return Point ? Point->GetActorLocation() : GetActorLocation();
}

ADPPlasmiusDuel::EStage ADPPlasmiusDuel::WantedStage(const UDPMissionSubsystem* Missions) const
{
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	FDPObjective Objective;
	if (!Active || Active->MissionId != MissionId || !Missions->GetCurrentObjective(Objective) || Objective.TargetTag.IsNone())
	{
		return EStage::Idle;
	}
	if (Objective.Type == EDPObjectiveType::Custom)
	{
		if (Objective.TargetTag == LossTag) { return EStage::Loss; }
		if (Objective.TargetTag == ProtectTag) { return EStage::Protect; }
		if (Objective.TargetTag == ArmourTag) { return EStage::Armour; }
		if (Objective.TargetTag == ShieldTag) { return EStage::Shield; }
	}
	if (Objective.Type == EDPObjectiveType::PlayDialogue && Objective.TargetTag == TruceTag)
	{
		return EStage::Truce;
	}
	return EStage::Idle;
}

void ADPPlasmiusDuel::HidePlacedPlasmius()
{
	// The map has a Plasmius standing in the lab from the first draft of this mission. During the road trip he must not be
	// there when Danny finds the portal, so he is put away for this visit (the map itself is not changed).
	bPlacedHidden = true;
	UClass* Class = PlasmiusClass.Get();
	if (!Class || !GetWorld())
	{
		return;
	}
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* Pawn = *It;
		if (!Pawn->IsA(Class) || Copies.Contains(Pawn))
		{
			continue;
		}
		if (AController* Brain = Pawn->GetController())
		{
			Brain->UnPossess();
			Brain->Destroy();
		}
		Pawn->SetActorHiddenInGame(true);
		Pawn->SetActorEnableCollision(false);
		Pawn->SetActorTickEnabled(false);
		Pawn->SetActorLocation(Pawn->GetActorLocation() - FVector(0.f, 0.f, 20000.f), false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogDannyPhantom, Log, TEXT("Plasmius duel: put the placed %s away for the road trip"), *Pawn->GetName());
	}
}

APawn* ADPPlasmiusDuel::SpawnPlasmius(const FVector& Location, float Yaw, bool bWithBrain)
{
	UWorld* World = GetWorld();
	if (!World || !PlasmiusClass)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	APawn* Ghost = World->SpawnActor<APawn>(PlasmiusClass, Location, FRotator(0.f, Yaw, 0.f), Params);
	if (!Ghost)
	{
		return nullptr;
	}
	if (bWithBrain)
	{
		if (!Ghost->GetController()) { Ghost->SpawnDefaultController(); }
	}
	else if (AController* Brain = Ghost->GetController())
	{
		// he only hovers and fires at Jack in this part; this actor does the firing
		Brain->UnPossess();
		Brain->Destroy();
	}
	Ghost->Tags.AddUnique(TEXT("Boss"));
	Copies.Add(Ghost);
	return Ghost;
}

void ADPPlasmiusDuel::EnsureBallroomPlasmius()
{
	Copies.RemoveAll([](const TWeakObjectPtr<APawn>& P) { return !P.IsValid(); });
	if (Copies.Num() > 0)
	{
		return;
	}
	FullHealth.Reset();
	const FVector Hover = PointOrHere(BallroomPointTag);
	const AActor* Jack = FindTagged(JackTag);
	const float Yaw = Jack ? (Jack->GetActorLocation() - Hover).Rotation().Yaw : 0.f;
	SpawnPlasmius(Hover, Yaw, false);
	StageTime = 0.f;
}

void ADPPlasmiusDuel::RemovePlasmius()
{
	for (FShot& Shot : Shots)
	{
		if (Shot.Actor.IsValid()) { Shot.Actor->Destroy(); }
	}
	Shots.Reset();
	for (const TWeakObjectPtr<APawn>& Copy : Copies)
	{
		if (APawn* Pawn = Copy.Get())
		{
			if (AController* Brain = Pawn->GetController())
			{
				Brain->UnPossess();
				Brain->Destroy();
			}
			// moved far away first, so nothing nearby (the thermos) takes his going as a capture
			Pawn->SetActorEnableCollision(false);
			Pawn->SetActorLocation(Pawn->GetActorLocation() - FVector(0.f, 0.f, 20000.f), false, nullptr, ETeleportType::TeleportPhysics);
			Pawn->Destroy();
		}
	}
	Copies.Reset();
	FullHealth.Reset();
}

void ADPPlasmiusDuel::KeepUnbeaten(bool bCountHits)
{
	if (StageTime < 0.5f)
	{
		return;        // his Blueprint sets his health as he begins play
	}
	for (const TWeakObjectPtr<APawn>& Copy : Copies)
	{
		APawn* Pawn = Copy.Get();
		double Health = 0.0, Unused = 0.0;
		if (!Pawn || !UDPPowerLibrary::CallStat(Pawn, TEXT("Stat Check"), HealthStat, 0.0, Health))
		{
			continue;
		}
		double* Full = FullHealth.Find(Copy);
		if (!Full)
		{
			if (Health > 0.0) { FullHealth.Add(Copy, Health); }
			continue;
		}
		if (Health < *Full - 0.5)
		{
			if (bCountHits && HitPause <= 0.f)
			{
				++ShieldHits;
				HitPause = 0.4f;       // one Ecto-Ball can take health off twice in a moment; it is still one hit
			}
			UDPPowerLibrary::CallStat(Pawn, TEXT("Set Stat Value"), HealthStat, *Full, Unused);
		}
	}
}

void ADPPlasmiusDuel::FireAtJack(AActor* Jack)
{
	APawn* Vlad = Copies.Num() > 0 ? Copies[0].Get() : nullptr;
	UWorld* World = GetWorld();
	if (!Vlad || !Jack || !ShotClass || !World)
	{
		return;
	}
	const FVector Target = Jack->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const FVector Chest = Vlad->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const FVector From = Chest + (Target - Chest).GetSafeNormal() * 130.f;       // from in front of him, not inside him
	Vlad->SetActorRotation(FRotator(0.f, (Target - Chest).Rotation().Yaw, 0.f));
	FActorSpawnParameters Params;
	Params.Owner = Vlad;
	Params.Instigator = Vlad;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AActor* Shot = World->SpawnActor<AActor>(ShotClass, From, (Target - From).Rotation(), Params))
	{
		TArray<UPrimitiveComponent*> Parts;
		Shot->GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* Part : Parts) { Part->IgnoreActorWhenMoving(Vlad, true); }
		TArray<UPrimitiveComponent*> Body;
		Vlad->GetComponents<UPrimitiveComponent>(Body);
		for (UPrimitiveComponent* Part : Body) { Part->IgnoreActorWhenMoving(Shot, true); }
		FShot Entry;
		Entry.Actor = Shot;
		Entry.LastLocation = From;
		Shots.Add(Entry);
	}
}

void ADPPlasmiusDuel::EnterStage(EStage NewStage)
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const EStage Old = Stage;
	Stage = NewStage;
	StageTime = 0.f;
	ShotTime = 0.f;
	HitPause = 0.f;
	if (!PlasmiusClass)
	{
		PlasmiusClass = LoadClass<APawn>(nullptr, PlasmiusPath);
		if (!PlasmiusClass) { UE_LOG(LogDannyPhantom, Warning, TEXT("Plasmius duel: could not load %s"), PlasmiusPath); }
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Plasmius duel: stage %d -> %d"), int32(Old), int32(NewStage));

	if (NewStage == EStage::Idle)
	{
		RemovePlasmius();
		if (Missions) { Missions->SetBossBar(FText::GetEmpty(), 0.f); }
		return;
	}
	if (NewStage == EStage::Loss)
	{
		RemovePlasmius();
		const FVector Centre = PointOrHere(HallPointTag);
		const int32 Count = FMath::Clamp(CVarDPVladCopies.GetValueOnGameThread(), 1, 8);
		for (int32 i = 0; i < Count; ++i)
		{
			const float Angle = 360.f * i / Count + 45.f;
			const FVector Out = FRotator(0.f, Angle, 0.f).Vector();
			SpawnPlasmius(Centre + Out * CopyRingRadius, Angle + 180.f, true);
		}
		if (Missions) { Missions->SetBossBar(BossName(), 1.f); }
		return;
	}
	// the ballroom fight and the talk that ends it: one Plasmius, hovering near Jack
	const bool bFromFight2 = Old == EStage::Protect || Old == EStage::Armour || Old == EStage::Shield;
	if (!bFromFight2)
	{
		RemovePlasmius();
	}
	EnsureBallroomPlasmius();
	if (NewStage == EStage::Protect)
	{
		Blocks = 0;
		JackHits = 0;
		ShotTime = -2.f;        // a breath before the first shot
		if (Missions) { Missions->SetBossBar(BossName(), 1.f, 0, FMath::Max(1, CVarDPVladShotsToBlock.GetValueOnGameThread())); }
	}
	else if (NewStage == EStage::Shield)
	{
		ShieldHits = 0;
		if (Missions) { Missions->SetBossBar(BossName(), 1.f); }
	}
	else if (NewStage == EStage::Truce)
	{
		if (Missions) { Missions->SetBossBar(FText::GetEmpty(), 0.f); }
	}
}

void ADPPlasmiusDuel::TickLoss(float DeltaSeconds, UDPMissionSubsystem* Missions, ACharacter* Player)
{
	KeepUnbeaten(false);
	Copies.RemoveAll([](const TWeakObjectPtr<APawn>& P) { return !P.IsValid(); });

	double Health = 0.0, Max = 0.0, Unused = 0.0;
	const bool bRead = Player && UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Health) && UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), MaxHealthStat, 0.0, Max);
	const bool bLow = bRead && Max > 0.0 && Health <= Max * FMath::Clamp(CVarDPVladLossHealth.GetValueOnGameThread(), 0.05f, 0.95f);
	const bool bTime = StageTime >= FMath::Max(5.f, CVarDPVladLossSeconds.GetValueOnGameThread());
	const bool bNobody = StageTime > 1.f && Copies.Num() == 0;
	if (!bLow && !bTime && !bNobody)
	{
		return;
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Plasmius duel: first fight over after %.0f s (low health %d, time %d, no copies %d)"), StageTime, int32(bLow), int32(bTime), int32(bNobody));
	RemovePlasmius();
	if (Player)
	{
		UDPPlayerGuardSubsystem::MakeSafe(Player, 3.f);
		if (bRead && Max > 0.0) { UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, Max, Unused); }
	}
	Missions->SetBossBar(FText::GetEmpty(), 0.f);
	bReported = true;
	Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, LossTag, 1);
}

void ADPPlasmiusDuel::TickProtect(float DeltaSeconds, UDPMissionSubsystem* Missions, ACharacter* Player)
{
	AActor* Jack = FindTagged(JackTag);
	if (!Jack)
	{
		// nobody to protect in this map: do not leave the player stuck
		UE_LOG(LogDannyPhantom, Warning, TEXT("Plasmius duel: nothing tagged %s, skipping the protect step"), *JackTag.ToString());
		bReported = true;
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ProtectTag, 1);
		return;
	}
	const int32 Needed = FMath::Max(1, CVarDPVladShotsToBlock.GetValueOnGameThread());
	const int32 JackLimit = FMath::Max(1, CVarDPVladJackHits.GetValueOnGameThread());

	ShotTime += DeltaSeconds;
	if (ShotTime >= FMath::Max(0.6f, CVarDPVladShotEvery.GetValueOnGameThread()))
	{
		ShotTime = 0.f;
		FireAtJack(Jack);
	}

	const FVector JackAt = Jack->GetActorLocation();
	const FVector PlayerAt = Player ? Player->GetActorLocation() : FVector(1.e9f);
	int32 NewBlocks = 0, NewHits = 0;
	for (int32 i = Shots.Num() - 1; i >= 0; --i)
	{
		FShot& Shot = Shots[i];
		AActor* Orb = Shot.Actor.Get();
		if (!Orb)
		{
			// it ended on something: on Jack, on Danny (blocked), or on the room
			if (FVector::Dist(Shot.LastLocation, JackAt) <= JackHitRadius + 90.f) { ++NewHits; }
			else if (FVector::Dist(Shot.LastLocation, PlayerAt) <= BlockRadius) { ++NewBlocks; }
			Shots.RemoveAt(i);
			continue;
		}
		Shot.LastLocation = Orb->GetActorLocation();
		Shot.Age += DeltaSeconds;
		if (FVector::Dist(Shot.LastLocation, JackAt) <= JackHitRadius)
		{
			++NewHits;
			Orb->Destroy();
			Shots.RemoveAt(i);
		}
		else if (Shot.Age > 6.f)
		{
			Orb->Destroy();
			Shots.RemoveAt(i);
		}
	}

	if (NewHits > 0)
	{
		JackHits += NewHits;
		if (JackHits >= JackLimit)
		{
			JackHits = 0;
			Blocks = 0;
			Missions->ShowTip(NSLOCTEXT("DP", "VladJackTooMany", "Jack took too many hits. The count of blocked shots starts again."), 6.f);
		}
		else
		{
			Missions->ShowTip(FText::Format(NSLOCTEXT("DP", "VladJackHit", "Jack was hit ({0} of {1}). Get between him and Plasmius."), FText::AsNumber(JackHits), FText::AsNumber(JackLimit)), 5.f);
		}
	}
	Blocks += NewBlocks;
	if (NewHits > 0 || NewBlocks > 0)
	{
		Missions->SetBossBar(BossName(), 1.f, FMath::Min(Blocks, Needed), Needed);
	}
	if (Blocks >= Needed)
	{
		for (FShot& Shot : Shots)
		{
			if (Shot.Actor.IsValid()) { Shot.Actor->Destroy(); }
		}
		Shots.Reset();
		bReported = true;
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ProtectTag, 1);
	}
}

void ADPPlasmiusDuel::TickShield(float DeltaSeconds, UDPMissionSubsystem* Missions)
{
	const int32 Needed = FMath::Max(1, CVarDPVladShieldHits.GetValueOnGameThread());
	const int32 Before = ShieldHits;
	KeepUnbeaten(true);
	if (ShieldHits != Before)
	{
		Missions->SetBossBar(BossName(), FMath::Clamp(1.f - float(ShieldHits) / float(Needed), 0.f, 1.f));
	}
	if (ShieldHits >= Needed)
	{
		Missions->SetBossBar(FText::GetEmpty(), 0.f);
		bReported = true;
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ShieldTag, 1);
	}
}

void ADPPlasmiusDuel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions)
	{
		return;
	}
	const UDPMissionData* Active = Missions->GetActiveMission();
	if (!bPlacedHidden && Active && Active->MissionId == MissionId)
	{
		if (!PlasmiusClass) { PlasmiusClass = LoadClass<APawn>(nullptr, PlasmiusPath); }
		HidePlacedPlasmius();
	}

	const EStage Wanted = WantedStage(Missions);
	if (Wanted != Stage)
	{
		bReported = false;
		EnterStage(Wanted);
	}
	if (Stage == EStage::Idle || bReported || Missions->IsCutscenePlaying())
	{
		return;
	}
	StageTime += DeltaSeconds;
	HitPause = FMath::Max(0.f, HitPause - DeltaSeconds);
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));

	if (Stage == EStage::Loss)
	{
		TickLoss(DeltaSeconds, Missions, Player);
		return;
	}

	// the ballroom: he stays where he hovers, whatever hits him
	EnsureBallroomPlasmius();
	if (APawn* Vlad = Copies.Num() > 0 ? Copies[0].Get() : nullptr)
	{
		const FVector Hover = PointOrHere(BallroomPointTag);
		if (FVector::DistSquared(Vlad->GetActorLocation(), Hover) > FMath::Square(60.f))
		{
			Vlad->SetActorLocation(Hover, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	if (Stage == EStage::Protect)
	{
		KeepUnbeaten(false);
		TickProtect(DeltaSeconds, Missions, Player);
	}
	else if (Stage == EStage::Armour || Stage == EStage::Truce)
	{
		KeepUnbeaten(false);
	}
	else if (Stage == EStage::Shield)
	{
		TickShield(DeltaSeconds, Missions);
	}
}
