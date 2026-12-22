#include "World/DPZoneSubsystem.h"
#include "Audio/SndGameSound.h"

#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Economy/EcoWalletSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "World/DPBusStop.h"
#include "World/DPIndoorFlightComponent.h"
#include "World/DPLevelDoor.h"

static TAutoConsoleVariable<int32> CVarDPZones(TEXT("DP.Zones"), 1, TEXT("1: zones show banners, haze, roaming ghosts and pay out when freed. 0: all of that off."));
static TAutoConsoleVariable<int32> CVarDPZoneGhosts(TEXT("DP.ZoneGhosts"), 1, TEXT("1: haunted zones keep a few roaming ghosts. 0: none."));
static TAutoConsoleVariable<int32> CVarDPZoneHaze(TEXT("DP.ZoneHaze"), 1, TEXT("1: a faint green haze in haunted zones. 0: none."));

namespace
{
	const int32 MaxRoamersInTown = 4;
	const float RoamNear = 3000.f;        // never closer to Danny than this when they appear
	const float RoamFar = 7500.f;
	const float KeepClear = 2500.f;       // from arrival points, doors, bus stops and shops

	const TCHAR* ZoneKey(EDPZone Zone)
	{
		switch (Zone)
		{
		case EDPZone::Park:            return TEXT("Park");
		case EDPZone::NastyBurgerArea: return TEXT("NastyBurger");
		case EDPZone::EastSide:        return TEXT("EastSide");
		case EDPZone::SchoolArea:      return TEXT("School");
		case EDPZone::FentonWorksArea: return TEXT("FentonWorks");
		case EDPZone::Subdivision:     return TEXT("Subdivision");
		case EDPZone::SamsHouseArea:   return TEXT("SamsHouse");
		default:                       return TEXT("Beach");
		}
	}
}

// ---- ADPZoneArea ----------------------------------------------------------------------------------------------

ADPZoneArea::ADPZoneArea()
{
	PrimaryActorTick.bCanEverTick = false;
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(5000.f, 5000.f, 3000.f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->ShapeColor = FColor(90, 220, 140);
	RootComponent = Area;
#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

bool ADPZoneArea::Contains(const FVector& Point) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Point);
	const FVector Extent = Area->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y;      // any height
}

// ---- names and rules ------------------------------------------------------------------------------------------

FText UDPZoneSubsystem::ZoneName(EDPZone Zone)
{
	switch (Zone)
	{
	case EDPZone::Park:            return NSLOCTEXT("DPZone", "Park", "The Park");
	case EDPZone::NastyBurgerArea: return NSLOCTEXT("DPZone", "Burger", "Nasty Burger Block");
	case EDPZone::EastSide:        return NSLOCTEXT("DPZone", "East", "East Side");
	case EDPZone::SchoolArea:      return NSLOCTEXT("DPZone", "School", "School Road");
	case EDPZone::FentonWorksArea: return NSLOCTEXT("DPZone", "Fenton", "Fenton Works Neighbourhood");
	case EDPZone::Subdivision:     return NSLOCTEXT("DPZone", "Sub", "The Subdivision");
	case EDPZone::SamsHouseArea:   return NSLOCTEXT("DPZone", "Sam", "Sam's Neighbourhood");
	default:                       return NSLOCTEXT("DPZone", "Beach", "The Beach");
	}
}

FText UDPZoneSubsystem::ZoneHolder(EDPZone Zone)
{
	switch (Zone)
	{
	case EDPZone::Park:            return NSLOCTEXT("DPZone", "HEmber", "Ember");
	case EDPZone::NastyBurgerArea: return NSLOCTEXT("DPZone", "HLunch", "The Lunch Lady");
	case EDPZone::EastSide:        return NSLOCTEXT("DPZone", "HSkulker", "Skulker");
	case EDPZone::SchoolArea:      return NSLOCTEXT("DPZone", "HTechnus", "Technus");
	case EDPZone::FentonWorksArea: return NSLOCTEXT("DPZone", "HStrays", "Strays from the portal");
	default:                       return NSLOCTEXT("DPZone", "HUnknown", "Unknown");
	}
}

FName UDPZoneSubsystem::ZoneFreedBy(EDPZone Zone)
{
	switch (Zone)
	{
	case EDPZone::Park:            return TEXT("M8");
	case EDPZone::NastyBurgerArea: return TEXT("M9");
	case EDPZone::EastSide:        return TEXT("M10");
	case EDPZone::SchoolArea:      return TEXT("M11");
	default:                       return NAME_None;       // later episodes
	}
}

int32 UDPZoneSubsystem::ZoneReward(EDPZone Zone)
{
	return (Zone == EDPZone::EastSide || Zone == EDPZone::SchoolArea) ? 50 : 40;
}

FText UDPZoneSubsystem::LookText(EDPZoneLook Look)
{
	switch (Look)
	{
	case EDPZoneLook::Haunted:   return NSLOCTEXT("DPZone", "Haunted", "Haunted");
	case EDPZoneLook::Contested: return NSLOCTEXT("DPZone", "Contested", "Contested");
	case EDPZoneLook::Freed:     return NSLOCTEXT("DPZone", "Freed", "Freed");
	default:                     return NSLOCTEXT("DPZone", "Quiet", "Quiet");
	}
}

FLinearColor UDPZoneSubsystem::LookColour(EDPZoneLook Look)
{
	switch (Look)
	{
	case EDPZoneLook::Haunted:   return FLinearColor(0.35f, 1.f, 0.45f);
	case EDPZoneLook::Contested: return FLinearColor(1.f, 0.72f, 0.15f);
	case EDPZoneLook::Freed:     return FLinearColor(0.45f, 0.75f, 1.f);
	default:                     return FLinearColor(0.75f, 0.75f, 0.75f);
	}
}

UDPZoneSubsystem* UDPZoneSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDPZoneSubsystem>() : nullptr;
}

EDPZoneLook UDPZoneSubsystem::GetZoneLook(EDPZone Zone) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Progress)
	{
		return EDPZoneLook::Quiet;
	}
	const FName FreedBy = ZoneFreedBy(Zone);
	if (!FreedBy.IsNone() && Progress->HasCompletedMission(FreedBy))
	{
		return EDPZoneLook::Freed;
	}
	if (!Progress->HasCompletedMission(TEXT("M4")))
	{
		return EDPZoneLook::Quiet;       // the ghosts are not loose in town yet
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (Active && !FreedBy.IsNone() && Active->MissionId == FreedBy)
	{
		return EDPZoneLook::Contested;
	}
	return EDPZoneLook::Haunted;
}

void UDPZoneSubsystem::RefreshAreas()
{
	bAreasRead = true;
	Areas.Reset();
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ADPZoneArea> It(World); It; ++It) { Areas.Add(*It); }
	}
}

const TArray<TWeakObjectPtr<ADPZoneArea>>& UDPZoneSubsystem::GetAreas()
{
	if (!bAreasRead) { RefreshAreas(); }
	return Areas;
}

ADPZoneArea* UDPZoneSubsystem::AreaAt(const FVector& Point)
{
	for (const TWeakObjectPtr<ADPZoneArea>& Weak : GetAreas())
	{
		ADPZoneArea* A = Weak.Get();
		if (A && A->Contains(Point)) { return A; }
	}
	return nullptr;
}

FName UDPZoneSubsystem::ZoneKeyOf(EDPZone Zone)
{
	return FName(ZoneKey(Zone));
}

float UDPZoneSubsystem::PeopleScaleAt(const UObject* WorldContextObject, const FVector& Point)
{
	UDPZoneSubsystem* Zones = Get(WorldContextObject);
	if (!Zones || CVarDPZones.GetValueOnGameThread() == 0)
	{
		return 1.f;
	}
	const ADPZoneArea* A = Zones->AreaAt(Point);
	if (!A)
	{
		return 1.f;
	}
	const EDPZoneLook Look = Zones->GetZoneLook(A->Zone);
	return Look == EDPZoneLook::Freed ? A->PeopleWhenFreed : (Look == EDPZoneLook::Quiet ? 1.f : A->PeopleWhenHaunted);
}

// ---- every frame ----------------------------------------------------------------------------------------------

void UDPZoneSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	WorldAge += DeltaTime;
	if (CVarDPZones.GetValueOnGameThread() == 0)
	{
		if (Haze) { Haze->BlendWeight = 0.f; }
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	TickHaze(DeltaTime, Player);
	TickPayoff(DeltaTime);
	SlowTimer -= DeltaTime;
	if (SlowTimer > 0.f)
	{
		return;
	}
	SlowTimer = 0.4f;
	if (WorldAge < 3.f || !bAreasRead || Areas.Num() == 0)
	{
		if (!bAreasRead || (Areas.Num() == 0 && WorldAge < 6.f)) { RefreshAreas(); }
	}
	// keep the saved record in step with the story, so older zone code and saves agree with what is shown
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		for (uint8 i = 0; i <= static_cast<uint8>(EDPZone::EastSide); ++i)
		{
			const EDPZone Zone = static_cast<EDPZone>(i);
			const EDPZoneLook Look = GetZoneLook(Zone);
			const EDPZoneState State = Look == EDPZoneLook::Freed ? EDPZoneState::Peaceful : Look == EDPZoneLook::Contested ? EDPZoneState::LiberationAvailable : Look == EDPZoneLook::Haunted ? EDPZoneState::Infested : EDPZoneState::Locked;
			if (Progress->GetZoneState(Zone) != State) { Progress->SetZoneState(Zone, State); }
		}
	}
	if (Player && Areas.Num() > 0)
	{
		TickPlayerZone(Player);
		TickRoaming(Player);
	}
}

void UDPZoneSubsystem::TickPayoff(float DeltaTime)
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (CalloutOff > 0.f)
	{
		CalloutOff -= DeltaTime;
		if (CalloutOff <= 0.f && Missions) { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }
	}
	PayGap -= DeltaTime;
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
	if (PayGap > 0.f || !Progress || !Missions || !Dialogue || !UGameplayStatics::GetPlayerPawn(this, 0) || Missions->IsCutscenePlaying() || Dialogue->IsPlaying())
	{
		return;
	}
	PayGap = 1.f;
	for (uint8 i = 0; i <= static_cast<uint8>(EDPZone::EastSide); ++i)
	{
		const EDPZone Zone = static_cast<EDPZone>(i);
		const FName Paid(*FString::Printf(TEXT("ZonePaid_%s"), ZoneKey(Zone)));
		if (GetZoneLook(Zone) != EDPZoneLook::Freed || Progress->HasStoryFlag(Paid))
		{
			continue;
		}
		Progress->SetStoryFlag(Paid);
		UDPReputationGlue::FireInArea(this, TEXT("ZoneFreed"), ZoneKeyOf(Zone), FName(*FString::Printf(TEXT("Zone:%s"), ZoneKey(Zone))));     // a big lift for this zone, a smaller one for the town
		Missions->ShowCallout(FText::Format(NSLOCTEXT("DPZone", "FreeBig", "{0} IS FREE"), ZoneName(Zone).ToUpper()),
			NSLOCTEXT("DPZone", "FreeSmall", "The ghosts are gone and people feel safe here again"), FLinearColor(0.45f, 0.8f, 1.f));
		CalloutOff = 5.f;
		UGameSoundLibrary::PlayGameSound(this, TEXT("ZoneFreed"));
		if (UEcoWalletSubsystem* Wallet = UEcoWalletSubsystem::Get(this))
		{
			Wallet->AddMoney(ZoneReward(Zone), NSLOCTEXT("DPZone", "FreeMoney", "Zone freed"));
		}
		Dialogue->PlayDialogue(FName(*FString::Printf(TEXT("ZoneFree_%s"), ZoneKey(Zone))));
		UE_LOG(LogDannyPhantom, Log, TEXT("Zone freed: %s"), ZoneKey(Zone));
		PayGap = 9.f;       // one at a time
		break;
	}
}

void UDPZoneSubsystem::TickPlayerZone(APawn* Player)
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	ADPZoneArea* Now = AreaAt(Player->GetActorLocation());
	const EDPZoneLook Look = Now ? GetZoneLook(Now->Zone) : EDPZoneLook::Quiet;
	if (Now != PlayerArea.Get() || (Now && Look != PlayerLook))
	{
		PlayerArea = Now;
		PlayerLook = Look;
		if (Now && Missions && !Missions->IsCutscenePlaying() && WorldAge > 2.f)
		{
			UGameSoundLibrary::PlayGameSound(this, TEXT("ZoneEntered"));
			Missions->ShowZoneBanner(ZoneName(Now->Zone), Look == EDPZoneLook::Haunted || Look == EDPZoneLook::Contested
				? FText::Format(NSLOCTEXT("DPZone", "BannerHeld", "{0} - held by {1}"), LookText(Look), ZoneHolder(Now->Zone)) : LookText(Look), LookColour(Look));
		}
	}
}

void UDPZoneSubsystem::TickHaze(float DeltaTime, APawn* Player)
{
	const bool bWant = Player && PlayerArea.IsValid() && (PlayerLook == EDPZoneLook::Haunted || PlayerLook == EDPZoneLook::Contested) && CVarDPZoneHaze.GetValueOnGameThread() != 0;
	if (!Haze)
	{
		if (!bWant || !GetWorld())
		{
			return;
		}
		HazeActor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		if (!HazeActor)
		{
			return;
		}
		Haze = NewObject<UPostProcessComponent>(HazeActor, TEXT("ZoneHaze"));
		Haze->bUnbound = true;
		Haze->Priority = 2.f;
		Haze->Settings.bOverride_SceneColorTint = true;
		Haze->Settings.SceneColorTint = FLinearColor(0.80f, 1.f, 0.84f);
		Haze->Settings.bOverride_VignetteIntensity = true;
		Haze->Settings.VignetteIntensity = 0.6f;
		Haze->BlendWeight = 0.f;
		Haze->RegisterComponent();
	}
	HazeWeight = FMath::FInterpConstantTo(HazeWeight, bWant ? 1.f : 0.f, DeltaTime, 0.5f);
	Haze->BlendWeight = HazeWeight;
}

bool UDPZoneSubsystem::SpawnSpotOk(const FVector& Spot, const APawn* Player) const
{
	const float ToPlayer = FVector::Dist2D(Spot, Player->GetActorLocation());
	if (ToPlayer < RoamNear || ToPlayer > RoamFar)
	{
		return false;
	}
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		FVector Eye; FRotator Look;
		PC->GetPlayerViewPoint(Eye, Look);
		if (ToPlayer < 5000.f && FVector::DotProduct((Spot - Eye).GetSafeNormal(), Look.Vector()) > 0.3f)
		{
			return false;       // he would see it pop in
		}
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const AActor* A = *It;
		const FString Name = A->GetClass()->GetName();
		if ((A->IsA<APlayerStart>() || A->IsA<ADPLevelDoor>() || A->IsA<ADPBusStop>() || Name.Contains(TEXT("ShopCounter")) || Name.Contains(TEXT("TeleportZone")))
			&& FVector::Dist2D(A->GetActorLocation(), Spot) < KeepClear)
		{
			return false;
		}
	}
	return true;
}

void UDPZoneSubsystem::TickRoaming(APawn* Player)
{
	UWorld* World = GetWorld();
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const float Now = World->GetTimeSeconds();
	int32 Total = 0;
	for (const TWeakObjectPtr<ADPZoneArea>& Weak : Areas)
	{
		ADPZoneArea* A = Weak.Get();
		if (!A)
		{
			continue;
		}
		const bool bHaunted = GetZoneLook(A->Zone) == EDPZoneLook::Haunted && CVarDPZoneGhosts.GetValueOnGameThread() != 0 && UDPProgressSubsystem::IsTutorialOver(this);
		for (int32 i = A->Roamers.Num() - 1; i >= 0; --i)
		{
			APawn* G = A->Roamers[i].Get();
			if (!G)
			{
				A->Roamers.RemoveAtSwap(i);
				A->NextSpawnTime = FMath::Max(A->NextSpawnTime, Now + A->RespawnSeconds);
			}
			else if (!bHaunted || FVector::Dist2D(G->GetActorLocation(), Player->GetActorLocation()) > 15000.f)
			{
				G->Destroy();       // the zone was freed, or Danny is long gone
				A->Roamers.RemoveAtSwap(i);
			}
		}
		Total += A->Roamers.Num();
	}
	// when may new ones appear at all?
	FDPObjective Objective;
	const bool bObjective = Missions && Missions->GetCurrentObjective(Objective);
	if (WorldAge < 12.f || (Missions && Missions->IsCutscenePlaying())
		|| (bObjective && (Objective.Type == EDPObjectiveType::DefeatGhosts || Objective.Type == EDPObjectiveType::Custom || Objective.Type == EDPObjectiveType::Cutscene)))
	{
		return;
	}
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	for (const TWeakObjectPtr<ADPZoneArea>& Weak : Areas)
	{
		ADPZoneArea* A = Weak.Get();
		if (!A || Total >= MaxRoamersInTown || A->Roamers.Num() >= A->MaxRoamingGhosts || Now < A->NextSpawnTime
			|| GetZoneLook(A->Zone) != EDPZoneLook::Haunted || CVarDPZoneGhosts.GetValueOnGameThread() == 0
			|| (Active && A->QuietDuringMissions.Contains(Active->MissionId)))
		{
			continue;
		}
		const FVector Extent = A->Area->GetScaledBoxExtent();
		const FVector Centre = A->GetActorLocation();
		FVector Spot = Centre + FVector(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), 0.f);
		A->NextSpawnTime = Now + 4.f;       // try again soon if this spot is no good
		if (!SpawnSpotOk(Spot, Player))
		{
			continue;
		}
		FHitResult Ground;
		if (!World->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 6000.f), Spot - FVector(0.f, 0.f, 6000.f), ECC_WorldStatic))
		{
			continue;
		}
		Spot.Z = Ground.ImpactPoint.Z + 320.f;
		UClass* GhostClass = A->GhostClass ? A->GhostClass.Get() : LoadClass<APawn>(nullptr, TEXT("/Game/AI/Evil/GenericGhost/BP_GenericGhost.BP_GenericGhost_C"));
		if (!GhostClass)
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (APawn* Ghost = World->SpawnActor<APawn>(GhostClass, Spot, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params))
		{
			if (!Ghost->GetController()) { Ghost->SpawnDefaultController(); }
			UDPIndoorFlightComponent* Flight = NewObject<UDPIndoorFlightComponent>(Ghost, TEXT("ZoneFlight"));
			Flight->UseOutdoorSettings();
			Flight->LeashCentre = Centre;
			Flight->LeashRadius = FMath::Max(Extent.X, Extent.Y) * 0.9f;
			Flight->RegisterComponent();
			A->Roamers.Add(Ghost);
			A->NextSpawnTime = Now + A->RespawnSeconds * 0.5f;
			++Total;
			UE_LOG(LogDannyPhantom, Log, TEXT("Zone %s: a roaming ghost appeared"), ZoneKey(A->Zone));
		}
	}
}
