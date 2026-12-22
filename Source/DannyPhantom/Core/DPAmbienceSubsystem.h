#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DPAmbienceSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * Background sound and music. It looks for sound assets by name, so adding audio is just importing a file with the
 * right name:
 *   /Game/Audio/Ambience/Amb_<MapName>   background loop for a map (Amb_OpenWorldMap, Amb_FentonWorks, Amb_Casper_High)
 *   /Game/Audio/Ambience/<name>          loops used by DP Ambience Area actors (Amb_Lab, Amb_Gym, Amb_Park ...)
 *   /Game/Audio/Music/Mus_Explore        music while nothing is happening
 *   /Game/Audio/Music/Mus_Fight          music while a ghost is near
 *   /Game/Audio/Music/Mus_Boss           music during a boss fight (also whenever a boss bar is up)
 *   /Game/Audio/Music/Mus_Tension        music while a ghost is around but not close yet
 *   /Game/Audio/Music/Mus_CutsceneWarm   played quietly under cutscenes
 *   /Game/Audio/Ambience/<loop>_Night    a night version of any loop, used at night when it exists
 *   /Game/Audio/Music/Sting_MissionComplete   played once when a mission ends
 * A missing file is simply silence. Changes fade over a second or two.
 */
UCLASS()
class DANNYPHANTOM_API UDPAmbienceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Audio")
	float AmbienceVolume = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Audio")
	float MusicVolume = 0.5f;

	/** A ghost this close to the player switches the music to the fight theme (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Audio")
	float FightDistance = 3000.f;

private:
	void Update();
	void SetChannel(TObjectPtr<UAudioComponent>& Channel, TObjectPtr<USoundBase>& Current, USoundBase* Wanted, float Volume, float FadeSeconds);
	static USoundBase* Find(const FString& Folder, const FString& Name);

	UFUNCTION()
	void HandleMissionCompleted(class UDPMissionData* Mission);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbienceChannel;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicChannel;
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> AmbienceNow;
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> MusicNow;

	FTimerHandle UpdateTimer;
	TWeakObjectPtr<UWorld> ChannelWorld;
	float FightHold = 0.f;
	float TensionHold = 0.f;
};
