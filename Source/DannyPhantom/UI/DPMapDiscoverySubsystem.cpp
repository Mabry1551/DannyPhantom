#include "UI/DPMapDiscoverySubsystem.h"

#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Missions/DPMissionSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"

const TArray<FDPMapPlace>& UDPMapDiscoverySubsystem::GetPlaces()
{
	static TArray<FDPMapPlace> Places;
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		FString Text;
		TSharedPtr<FJsonObject> Data;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/TownMap.json"))))
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data);
		}
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Data.IsValid() && Data->TryGetArrayField(TEXT("pois"), List) && List)
		{
			for (const TSharedPtr<FJsonValue>& V : *List)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				const TArray<TSharedPtr<FJsonValue>>* At = nullptr;
				if (!O.IsValid() || !O->TryGetArrayField(TEXT("at"), At) || !At || At->Num() < 2)
				{
					continue;
				}
				FDPMapPlace& P = Places.AddDefaulted_GetRef();
				P.Name = O->GetStringField(TEXT("name"));
				P.Kind = O->GetStringField(TEXT("kind"));
				P.At = FVector((*At)[0]->AsNumber(), (*At)[1]->AsNumber(), 0.0);
				if (!O->TryGetStringField(TEXT("unlock"), P.Unlock)) { P.Unlock = TEXT("visit"); }
			}
		}
	}
	return Places;
}

FName UDPMapDiscoverySubsystem::FlagFor(const FDPMapPlace& Place)
{
	FString Key = Place.Name;
	Key.ReplaceInline(TEXT(" "), TEXT(""));
	Key.ReplaceInline(TEXT("'"), TEXT(""));
	Key.ReplaceInline(TEXT(":"), TEXT(""));
	return FName(*(TEXT("MapPlace_") + Key));
}

bool UDPMapDiscoverySubsystem::IsUnlocked(const UObject* WorldContextObject, const FDPMapPlace& Place)
{
	if (Place.Unlock == TEXT("always"))
	{
		return true;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(WorldContextObject);
	return Progress && (Progress->HasStoryFlag(TEXT("MapAllPlaces")) || Progress->HasStoryFlag(FlagFor(Place)));
}

void UDPMapDiscoverySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// going inside a place (a house map) unlocks it
	const FString Map = UGameplayStatics::GetCurrentLevelName(&InWorld, true);
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(&InWorld))
	{
		for (const FDPMapPlace& P : GetPlaces())
		{
			if (P.Unlock.StartsWith(TEXT("map:")) && P.Unlock.Mid(4) == Map && !Progress->HasStoryFlag(FlagFor(P)))
			{
				Progress->SetStoryFlag(FlagFor(P));
				UE_LOG(LogDannyPhantom, Log, TEXT("Map: %s unlocked (went inside)"), *P.Name);
			}
		}
	}
	if (Map.Contains(TEXT("OpenWorld")))
	{
		InWorld.GetTimerManager().SetTimer(CheckTimer, FTimerDelegate::CreateUObject(this, &UDPMapDiscoverySubsystem::CheckNearby), 1.f, true, 2.f);
	}
}

void UDPMapDiscoverySubsystem::CheckNearby()
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Pawn || !Progress)
	{
		return;
	}
	for (const FDPMapPlace& P : GetPlaces())
	{
		if (P.Unlock == TEXT("visit") && FVector::Dist2D(Pawn->GetActorLocation(), P.At) < 2500.f && !Progress->HasStoryFlag(FlagFor(P)))
		{
			Progress->SetStoryFlag(FlagFor(P));
			UE_LOG(LogDannyPhantom, Log, TEXT("Map: %s unlocked (found it)"), *P.Name);
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				Missions->ShowCallout(NSLOCTEXT("DPMap", "NewPlace", "NEW PLACE ON YOUR MAP"), FText::FromString(P.Name), FLinearColor(0.45f, 1.f, 0.45f));
			}
		}
	}
}
