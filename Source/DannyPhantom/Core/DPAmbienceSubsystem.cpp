#include "Core/DPAmbienceSubsystem.h"

#include "Bosses/DPEmberBoss.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Missions/DPMissionSubsystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "World/DPAmbienceArea.h"

void UDPAmbienceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UDPMissionSubsystem* Missions = Collection.InitializeDependency<UDPMissionSubsystem>())
	{
		Missions->OnMissionCompleted.AddDynamic(this, &UDPAmbienceSubsystem::HandleMissionCompleted);
	}
	GetGameInstance()->GetTimerManager().SetTimer(UpdateTimer, FTimerDelegate::CreateUObject(this, &UDPAmbienceSubsystem::Update), 0.5f, true);
}

void UDPAmbienceSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(UpdateTimer);
	}
	Super::Deinitialize();
}

USoundBase* UDPAmbienceSubsystem::Find(const FString& Folder, const FString& Name)
{
	if (Name.IsEmpty())
	{
		return nullptr;
	}
	const FString Package = FString::Printf(TEXT("/Game/Audio/%s/%s"), *Folder, *Name);
	if (!FPackageName::DoesPackageExist(Package))
	{
		return nullptr;
	}
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name));
}

void UDPAmbienceSubsystem::HandleMissionCompleted(UDPMissionData*)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (USoundBase* Sting = World ? Find(TEXT("Music"), TEXT("Sting_MissionComplete")) : nullptr)
	{
		UGameplayStatics::PlaySound2D(World, Sting, MusicVolume);
	}
}

void UDPAmbienceSubsystem::SetChannel(TObjectPtr<UAudioComponent>& Channel, TObjectPtr<USoundBase>& Current, USoundBase* Wanted, float Volume, float FadeSeconds)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (Channel && Channel->GetWorld() != World)
	{
		Channel = nullptr;          // the map changed; the old component went with it
		Current = nullptr;
	}
	if (Wanted == Current && (!Wanted || (Channel && Channel->IsPlaying())))
	{
		return;
	}
	if (Channel && Channel->IsPlaying())
	{
		Channel->FadeOut(FadeSeconds, 0.f);
	}
	Channel = nullptr;
	Current = Wanted;
	if (Wanted && World)
	{
		Channel = UGameplayStatics::CreateSound2D(World, Wanted, Volume, 1.f, 0.f, nullptr, false, true);
		if (Channel)
		{
			Channel->bIsUISound = false;
			Channel->FadeIn(FadeSeconds, Volume);
		}
	}
}

void UDPAmbienceSubsystem::Update()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Player = PC ? PC->GetPawn() : nullptr;
	if (!World || !Player)
	{
		return;
	}
	const UDPMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UDPMissionSubsystem>();
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	const FName MissionId = Active ? Active->MissionId : NAME_None;

	// ---- ambience: the area the player is standing in, or the map's own loop
	const FString Map = UGameplayStatics::GetCurrentLevelName(World, true);
	FString AmbienceName = TEXT("Amb_") + Map;
	bool bMuteMusic = false;
	int32 BestPriority = MIN_int32;
	for (TActorIterator<ADPAmbienceArea> It(World); It; ++It)
	{
		if (It->Priority > BestPriority && It->IsActiveFor(MissionId) && It->Contains(Player->GetActorLocation()))
		{
			BestPriority = It->Priority;
			if (!It->SoundName.IsEmpty()) { AmbienceName = It->SoundName; }
			bMuteMusic = It->bMuteMusic;
		}
	}
	SetChannel(AmbienceChannel, AmbienceNow, Find(TEXT("Ambience"), AmbienceName), AmbienceVolume, 1.5f);

	// ---- music: boss, fight or explore
	bool bBoss = false;
	for (TActorIterator<ADPEmberBoss> It(World); It && !bBoss; ++It)
	{
		const EDPEmberPhase Phase = It->GetPhase();
		bBoss = Phase == EDPEmberPhase::Shielded || Phase == EDPEmberPhase::Speakers || Phase == EDPEmberPhase::Exposed;
	}
	bool bFight = false;
	static const FName EnemyTag(TEXT("Enemy"));
	for (TActorIterator<APawn> It(World); It && !bFight; ++It)
	{
		bFight = It->ActorHasTag(EnemyTag) && !It->IsHidden() && FVector::DistSquared(It->GetActorLocation(), Player->GetActorLocation()) < FMath::Square(FightDistance);
	}
	FightHold = bFight ? 4.f : FMath::Max(0.f, FightHold - 0.5f);          // keep the fight theme a few seconds after the last ghost
	FString MusicName = bBoss ? TEXT("Mus_Boss") : (FightHold > 0.f ? TEXT("Mus_Fight") : TEXT("Mus_Explore"));
	USoundBase* Music = (bMuteMusic || (Missions && Missions->IsCutscenePlaying())) ? nullptr : Find(TEXT("Music"), MusicName);
	if (!Music && bBoss && !bMuteMusic) { Music = Find(TEXT("Music"), TEXT("Mus_Fight")); }
	SetChannel(MusicChannel, MusicNow, Music, MusicVolume, 2.f);
}
