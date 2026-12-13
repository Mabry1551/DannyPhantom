#include "Reputation/DPReputationGlue.h"

#include "Reputation/RepSubsystem.h"
#include "Core/DPProgressSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "World/DPZoneSubsystem.h"

#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

static TAutoConsoleVariable<int32> CVarDPShowOpinions(TEXT("DP.ShowOpinions"), 0,
	TEXT("1: draws what each nearby person thinks of Phantom above their head (-100 to 100, and how they react)."));

namespace
{
	const FName TrustFlag(TEXT("TownTrustsPhantom"));

	float TrustAbove()
	{
		float Value = 75.f;
		GConfig->GetFloat(TEXT("Reputation"), TEXT("TrustAbove"), Value, GGameIni);
		return Value;
	}

	EDPZone ZoneOfKey(FName Key, bool& bFound)
	{
		for (uint8 i = 0; i <= static_cast<uint8>(EDPZone::EastSide); ++i)
		{
			if (UDPZoneSubsystem::ZoneKeyOf(static_cast<EDPZone>(i)) == Key)
			{
				bFound = true;
				return static_cast<EDPZone>(i);
			}
		}
		bFound = false;
		return EDPZone::Park;
	}
}

void UDPReputationGlue::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	URepSubsystem* Rep = Collection.InitializeDependency<URepSubsystem>();
	UDPMissionSubsystem* Missions = Collection.InitializeDependency<UDPMissionSubsystem>();
	if (Rep)
	{
		Rep->OnChanged.AddUObject(this, &UDPReputationGlue::HandleChanged);
	}
	if (Missions)
	{
		Missions->OnMissionCompleted.AddDynamic(this, &UDPReputationGlue::HandleMission);
	}
}

FName UDPReputationGlue::AreaAt(const UObject* WorldContextObject, const FVector& Where)
{
	UDPZoneSubsystem* Zones = UDPZoneSubsystem::Get(WorldContextObject);
	const ADPZoneArea* A = Zones ? Zones->AreaAt(Where) : nullptr;
	return A ? UDPZoneSubsystem::ZoneKeyOf(A->Zone) : NAME_None;
}

void UDPReputationGlue::Fire(const UObject* WorldContextObject, FName Event, const FVector& Where, const AActor* Witness, FName OnceKey)
{
	if (URepSubsystem* Rep = URepSubsystem::Get(WorldContextObject))
	{
		Rep->ApplyEvent(Event, Where, AreaAt(WorldContextObject, Where), const_cast<AActor*>(Witness), OnceKey, true);
	}
}

void UDPReputationGlue::FireInArea(const UObject* WorldContextObject, FName Event, FName Area, FName OnceKey)
{
	if (URepSubsystem* Rep = URepSubsystem::Get(WorldContextObject))
	{
		Rep->ApplyEvent(Event, FVector::ZeroVector, Area, nullptr, OnceKey, false);
	}
}

ERepReaction UDPReputationGlue::ReactionOf(const AActor* Person)
{
	const URepSubsystem* Rep = Person ? URepSubsystem::Get(Person) : nullptr;
	if (!Rep)
	{
		return ERepReaction::Neutral;
	}
	return Rep->ReactionFor(Rep->GetOpinion(Person, AreaAt(Person, Person->GetActorLocation())));
}

bool UDPReputationGlue::FearedAt(const UObject* WorldContextObject, const FVector& Where)
{
	const URepSubsystem* Rep = URepSubsystem::Get(WorldContextObject);
	return !Rep || Rep->ReactionFor(Rep->GetMood(AreaAt(WorldContextObject, Where))) <= ERepReaction::Wary;
}

bool UDPReputationGlue::AnyoneNear(const UObject* WorldContextObject, const FVector& Where, float Radius)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(URepSubsystem::PersonTag) && !It->IsHidden() && FVector::DistSquared(It->GetActorLocation(), Where) < FMath::Square(Radius))
		{
			return true;
		}
	}
	return false;
}

FText UDPReputationGlue::FeelingWord(ERepReaction Reaction)
{
	switch (Reaction)
	{
	case ERepReaction::Flee:     return NSLOCTEXT("DPRep", "Afraid", "Afraid");
	case ERepReaction::Wary:     return NSLOCTEXT("DPRep", "Wary", "Wary");
	case ERepReaction::Friendly: return NSLOCTEXT("DPRep", "Friendly", "Friendly");
	case ERepReaction::Fan:      return NSLOCTEXT("DPRep", "Fans", "Big fans");
	default:                     return NSLOCTEXT("DPRep", "Unsure", "Unsure");
	}
}

void UDPReputationGlue::HandleMission(UDPMissionData* Mission)
{
	if (Mission && !Mission->MissionId.IsNone())
	{
		FireInArea(this, TEXT("MissionComplete"), NAME_None, FName(*(TEXT("Mission:") + Mission->MissionId.ToString())));
	}
}

void UDPReputationGlue::HandleChanged(FName Event, float TownChange, FName Area, float AreaChange)
{
	UpdateTrustFlag(GetGameInstance());
	// one short line: the zone if its change is the bigger one, otherwise the whole town
	const bool bArea = !Area.IsNone() && FMath::Abs(AreaChange) >= FMath::Abs(TownChange);
	const float Change = bArea ? AreaChange : TownChange;
	if (FMath::Abs(Change) < 0.99f)
	{
		return;       // too small to mention (one person screaming, say)
	}
	const FName Who = bArea ? Area : NAME_None;
	// changes that come close together for the same place and the same way add up into one line
	NoteSum = (NoteAge < 3.5f && Who == NoteArea && FMath::Sign(NoteSum) == FMath::Sign(Change)) ? NoteSum + Change : Change;
	NoteArea = Who;
	NoteAge = 0.f;
	bool bFound = false;
	const EDPZone Zone = ZoneOfKey(Who, bFound);
	const FText WhoText = bFound ? UDPZoneSubsystem::ZoneName(Zone) : NSLOCTEXT("DPRep", "TheTown", "The town");
	const float Size = FMath::Abs(NoteSum);
	FText Line;
	if (NoteSum > 0.f)
	{
		Line = Size < 3.f ? NSLOCTEXT("DPRep", "UpLittle", "{0} trusts you a little more")
			: (Size < 10.f ? NSLOCTEXT("DPRep", "Up", "{0} trusts you more") : NSLOCTEXT("DPRep", "UpLot", "{0} trusts you a lot more"));
	}
	else
	{
		Line = Size < 3.f ? NSLOCTEXT("DPRep", "DownLittle", "{0} trusts you a little less")
			: (Size < 10.f ? NSLOCTEXT("DPRep", "Down", "{0} trusts you less") : NSLOCTEXT("DPRep", "DownLot", "{0} trusts you a lot less"));
	}
	if (UDPMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UDPMissionSubsystem>())
	{
		Missions->ShowReputationNote(FText::Format(Line, WhoText), NoteSum > 0.f);
	}
}

void UDPReputationGlue::UpdateTrustFlag(UGameInstance* GameInstance)
{
	const URepSubsystem* Rep = GameInstance ? GameInstance->GetSubsystem<URepSubsystem>() : nullptr;
	UDPProgressSubsystem* Progress = GameInstance ? GameInstance->GetSubsystem<UDPProgressSubsystem>() : nullptr;
	if (!Rep || !Progress)
	{
		return;
	}
	const float Trust = TrustAbove();
	const bool bHas = Progress->HasStoryFlag(TrustFlag);
	if (!bHas && Rep->GetTown() >= Trust)
	{
		Progress->SetStoryFlag(TrustFlag, true);
		UE_LOG(LogTemp, Log, TEXT("Reputation: the town now trusts Phantom (%.0f)"), Rep->GetTown());
	}
	else if (bHas && Rep->GetTown() < Trust - 15.f)
	{
		Progress->SetStoryFlag(TrustFlag, false);       // a little room, so it does not flick on and off
		UE_LOG(LogTemp, Log, TEXT("Reputation: the town no longer trusts Phantom (%.0f)"), Rep->GetTown());
	}
}

void UDPReputationGlue::SeedFromStory(UGameInstance* GameInstance)
{
	URepSubsystem* Rep = GameInstance ? GameInstance->GetSubsystem<URepSubsystem>() : nullptr;
	const UDPProgressSubsystem* Progress = GameInstance ? GameInstance->GetSubsystem<UDPProgressSubsystem>() : nullptr;
	if (!Rep || !Progress)
	{
		return;
	}
	Rep->StartNew();
	Rep->bQuiet = true;
	for (const FName& Id : Progress->GetProgress().CompletedMissions)
	{
		Rep->ApplyEvent(TEXT("MissionComplete"), FVector::ZeroVector, NAME_None, nullptr, FName(*(TEXT("Mission:") + Id.ToString())), false);
	}
	static const TCHAR* Bosses[][2] = { { TEXT("M8"), TEXT("Boss:Ember") }, { TEXT("M9"), TEXT("Boss:LunchLady") }, { TEXT("M10"), TEXT("Boss:Skulker") } };
	for (const auto& B : Bosses)
	{
		if (Progress->HasCompletedMission(B[0]))
		{
			Rep->ApplyEvent(TEXT("BossBeaten"), FVector::ZeroVector, NAME_None, nullptr, B[1], false);
		}
	}
	for (uint8 i = 0; i <= static_cast<uint8>(EDPZone::EastSide); ++i)
	{
		const FName Key = UDPZoneSubsystem::ZoneKeyOf(static_cast<EDPZone>(i));
		if (Progress->HasStoryFlag(FName(*(TEXT("ZonePaid_") + Key.ToString()))))
		{
			Rep->ApplyEvent(TEXT("ZoneFreed"), FVector::ZeroVector, Key, nullptr, FName(*(TEXT("Zone:") + Key.ToString())), false);
		}
	}
	Rep->bQuiet = false;
	UpdateTrustFlag(GameInstance);
	UE_LOG(LogTemp, Log, TEXT("Reputation: older save, started at %.0f from the story so far"), Rep->GetTown());
}

void UDPReputationGlue::Tick(float DeltaTime)
{
	NoteAge += DeltaTime;
	if (CVarDPShowOpinions.GetValueOnGameThread() == 0)
	{
		return;
	}
	DrawGap -= DeltaTime;
	if (DrawGap > 0.f)
	{
		return;
	}
	DrawGap = 0.5f;
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const URepSubsystem* Rep = GetGameInstance() ? GetGameInstance()->GetSubsystem<URepSubsystem>() : nullptr;
	const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	if (!Rep || !Player)
	{
		return;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Person = *It;
		if (!Person->ActorHasTag(URepSubsystem::PersonTag) || Person->IsHidden() || FVector::DistSquared(Person->GetActorLocation(), Player->GetActorLocation()) > FMath::Square(2500.f))
		{
			continue;
		}
		const float Opinion = Rep->GetOpinion(Person, AreaAt(Person, Person->GetActorLocation()));
		const ERepReaction Reaction = Rep->ReactionFor(Opinion);
		static const FColor Colours[] = { FColor(255, 70, 60), FColor(255, 170, 60), FColor(220, 220, 220), FColor(120, 255, 140), FColor(90, 220, 255) };
		DrawDebugString(World, FVector(0.f, 0.f, 140.f), FString::Printf(TEXT("%+.0f %s"), Opinion, *FeelingWord(Reaction).ToString()), Person,
			Colours[FMath::Clamp(static_cast<int32>(Reaction), 0, 4)], 0.5f, true);
	}
}
