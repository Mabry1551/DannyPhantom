#include "Audio/SndGameSound.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

namespace
{
	TMap<FName, TWeakObjectPtr<USoundBase>> Found;
	TSet<FName> Missing;
	TMap<FName, double> LastPlayed;
}

void UGameSoundLibrary::PlayGameSound(const UObject* WorldContextObject, FName Name, FVector Location, bool bAtLocation)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || Name.IsNone() || Missing.Contains(Name) || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (const double* Last = LastPlayed.Find(Name); Last && Now - *Last < 0.04)
	{
		return;       // the same sound twice in one moment (two calls for one event) plays once
	}
	USoundBase* Sound = Found.FindRef(Name).Get();
	if (!Sound)
	{
		static FString Folder, Prefix;
		if (Folder.IsEmpty())
		{
			Folder = TEXT("/Game/Audio/SFX/Game");
			Prefix = TEXT("SFX_");
			GConfig->GetString(TEXT("GameSounds"), TEXT("Folder"), Folder, GGameIni);
			GConfig->GetString(TEXT("GameSounds"), TEXT("Prefix"), Prefix, GGameIni);
		}
		const FString Asset = Prefix + Name.ToString();
		Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *Folder, *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Sound)
		{
			Missing.Add(Name);
			return;
		}
		Found.Add(Name, Sound);
	}
	LastPlayed.Add(Name, Now);
	if (bAtLocation)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
	}
	else
	{
		UGameplayStatics::PlaySound2D(World, Sound, 1.f, 1.f, 0.f, nullptr, nullptr, true);
	}
}
