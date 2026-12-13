#include "Reputation/RepSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

const FName URepSubsystem::PersonTag(TEXT("RepPerson"));

namespace
{
	const int32 RepVersion = 1;
	const TCHAR* RepSection = TEXT("Reputation");

	// used when the data table is missing a row (same numbers as the table the setup script makes)
	struct FRepDefaultRow { const TCHAR* Name; float Town, Area, Witness, Radius; };
	const FRepDefaultRow RepDefaultRows[] = {
		{ TEXT("GhostDefeated"),       0.25f, 1.f,    6.f,  1800.f },
		{ TEXT("GhostCaptured"),       0.5f,  1.f,    8.f,  1800.f },
		{ TEXT("BossBeaten"),          6.f,   10.f,  25.f,  4000.f },
		{ TEXT("ZoneFreed"),           10.f,  75.f,   0.f,     0.f },
		{ TEXT("PersonProtected"),     0.f,   1.f,   15.f,  1500.f },
		{ TEXT("MissionComplete"),     1.f,   0.f,    0.f,     0.f },
		{ TEXT("SeenAsGhost"),         0.f,  -0.3f,  -6.f,     0.f },
		{ TEXT("ScaredPeople"),        0.f,  -2.f,   -8.f,  2500.f },
		{ TEXT("CarDestroyed"),       -4.f,  -6.f,  -25.f,  3000.f },
		{ TEXT("PropertyDamage"),      0.f,  -1.f,   -8.f,  2000.f },
		{ TEXT("OvershadowWitnessed"), 0.f,  0.f,  -20.f,  2000.f },
		{ TEXT("Caught"),              0.f,   0.f,  -30.f,     0.f },
	};
}

URepSubsystem* URepSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<URepSubsystem>() : nullptr;
}

void URepSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GConfig->GetFloat(RepSection, TEXT("StartTown"), StartTown, GGameIni);
	GConfig->GetFloat(RepSection, TEXT("FleeBelow"), FleeBelow, GGameIni);
	GConfig->GetFloat(RepSection, TEXT("WaryBelow"), WaryBelow, GGameIni);
	GConfig->GetFloat(RepSection, TEXT("FriendlyAbove"), FriendlyAbove, GGameIni);
	GConfig->GetFloat(RepSection, TEXT("FanAbove"), FanAbove, GGameIni);
	GConfig->GetFloat(RepSection, TEXT("DriftSeconds"), DriftSeconds, GGameIni);
	GConfig->GetInt(RepSection, TEXT("MaxPeople"), MaxPeople, GGameIni);
	GConfig->GetString(RepSection, TEXT("EventTable"), TablePath, GGameIni);
	StartNew();
}

void URepSubsystem::StartNew()
{
	Data = FRepSaveData();
	Data.Version = RepVersion;
	Data.Town = StartTown;
	Reindex();
}

void URepSubsystem::SetData(const FRepSaveData& NewData)
{
	Data = NewData;       // Version 0 is kept: the game sees it and works out a starting point from its story
	Reindex();
}

void URepSubsystem::Reindex()
{
	Index.Reset();
	for (int32 i = 0; i < Data.People.Num(); ++i)
	{
		Index.Add(Data.People[i].Id, i);
	}
}

void URepSubsystem::Tick(float DeltaTime)
{
	Data.PlayTime += DeltaTime;
}

float URepSubsystem::FeelingOf(const FRepPersonRecord& Record) const
{
	return Record.Feeling * FMath::Exp(-static_cast<float>(Data.PlayTime - Record.Updated) / FMath::Max(DriftSeconds, 1.f));
}

float URepSubsystem::GetMood(FName Area) const
{
	return FMath::Clamp(Data.Town + Data.Areas.FindRef(Area), -100.f, 100.f);
}

float URepSubsystem::GetOpinion(const AActor* Person, FName Area) const
{
	const int32* At = Person ? Index.Find(PersonId(Person)) : nullptr;
	const float Own = (At && Data.People.IsValidIndex(*At)) ? FeelingOf(Data.People[*At]) : 0.f;
	return FMath::Clamp(GetMood(Area) + Own, -100.f, 100.f);
}

ERepReaction URepSubsystem::ReactionFor(float Opinion) const
{
	if (Opinion <= FleeBelow) { return ERepReaction::Flee; }
	if (Opinion <= WaryBelow) { return ERepReaction::Wary; }
	if (Opinion < FriendlyAbove) { return ERepReaction::Neutral; }
	if (Opinion < FanAbove) { return ERepReaction::Friendly; }
	return ERepReaction::Fan;
}

FName URepSubsystem::PersonId(const AActor* Person)
{
	if (!Person)
	{
		return NAME_None;
	}
	for (const FName& Tag : Person->Tags)
	{
		const FString S = Tag.ToString();
		if (S.StartsWith(TEXT("RepId:")))
		{
			return FName(*S.Mid(6));
		}
	}
	return FName(*FString::Printf(TEXT("%s/%s"), *UGameplayStatics::GetCurrentLevelName(Person, true), *Person->GetName()));
}

bool URepSubsystem::FindRow(FName Event, FRepEventRow& Out)
{
	if (!bTriedTable)
	{
		bTriedTable = true;
		Table = LoadObject<UDataTable>(nullptr, *TablePath);
	}
	if (Table)
	{
		if (const FRepEventRow* Row = Table->FindRow<FRepEventRow>(Event, TEXT("Reputation"), false))
		{
			Out = *Row;
			return true;
		}
	}
	for (const FRepDefaultRow& D : RepDefaultRows)
	{
		if (Event == FName(D.Name))
		{
			Out.TownChange = D.Town;
			Out.AreaChange = D.Area;
			Out.WitnessChange = D.Witness;
			Out.WitnessRadius = D.Radius;
			return true;
		}
	}
	return false;
}

FRepPersonRecord& URepSubsystem::RecordFor(FName Id)
{
	if (const int32* At = Index.Find(Id))
	{
		return Data.People[*At];
	}
	if (Data.People.Num() >= FMath::Max(MaxPeople, 1))
	{
		// the person not thought about for longest is forgotten
		int32 Oldest = 0;
		for (int32 i = 1; i < Data.People.Num(); ++i)
		{
			if (Data.People[i].Updated < Data.People[Oldest].Updated) { Oldest = i; }
		}
		Data.People.RemoveAtSwap(Oldest);
		Reindex();
	}
	FRepPersonRecord& R = Data.People.AddDefaulted_GetRef();
	R.Id = Id;
	R.Updated = Data.PlayTime;
	Index.Add(Id, Data.People.Num() - 1);
	return R;
}

bool URepSubsystem::ApplyEvent(FName Event, FVector Where, FName Area, AActor* Witness, FName OnceKey, bool bUseWhere)
{
	if (!OnceKey.IsNone() && Data.Done.Contains(OnceKey))
	{
		return false;
	}
	FRepEventRow Row;
	if (!FindRow(Event, Row))
	{
		UE_LOG(LogTemp, Warning, TEXT("Reputation: no event called %s"), *Event.ToString());
		return false;
	}
	if (!OnceKey.IsNone())
	{
		Data.Done.Add(OnceKey);
	}
	Data.Town = FMath::Clamp(Data.Town + Row.TownChange, -100.f, 100.f);
	if (!Area.IsNone() && Row.AreaChange != 0.f)
	{
		float& A = Data.Areas.FindOrAdd(Area);
		A = FMath::Clamp(A + Row.AreaChange, -100.f, 100.f);
	}
	int32 Saw = 0;
	if (Row.WitnessChange != 0.f)
	{
		TSet<AActor*> Witnesses;
		if (Witness) { Witnesses.Add(Witness); }
		UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
		if (World && bUseWhere && Row.WitnessRadius > 0.f)
		{
			const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
			const FVector Target = Where + FVector(0.f, 0.f, 50.f);
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* P = *It;
				if (!P->ActorHasTag(PersonTag) || P->IsHidden() || FVector::DistSquared(P->GetActorLocation(), Where) > FMath::Square(Row.WitnessRadius))
				{
					continue;
				}
				const FVector Eyes = P->GetActorLocation() + FVector(0.f, 0.f, 60.f);
				FHitResult Hit;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(RepWitness), false, P);
				if (Player) { Query.AddIgnoredActor(Player); }
				// the thing it happened to (a car, a ghost) may block the last stretch of the view: that still counts as seen
				if (!World->LineTraceSingleByChannel(Hit, Eyes, Target, ECC_Visibility, Query) || Hit.Distance >= FVector::Dist(Eyes, Target) - 200.f)
				{
					Witnesses.Add(P);
				}
			}
		}
		for (AActor* P : Witnesses)
		{
			FRepPersonRecord& R = RecordFor(PersonId(P));
			R.Feeling = FMath::Clamp(FeelingOf(R) + Row.WitnessChange, -100.f, 100.f);
			R.Updated = Data.PlayTime;
			++Saw;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Reputation: %s -> town %.1f%s, %d saw it"), *Event.ToString(), Data.Town,
		Area.IsNone() ? TEXT("") : *FString::Printf(TEXT(", %s %.1f"), *Area.ToString(), Data.Areas.FindRef(Area)), Saw);
	if (!bQuiet)
	{
		OnChanged.Broadcast(Event, Row.TownChange, Area, Row.AreaChange);
	}
	return true;
}
