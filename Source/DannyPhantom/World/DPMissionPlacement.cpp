#include "World/DPMissionPlacement.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "Sound/SoundBase.h"

ADPMissionPlacement::ADPMissionPlacement()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->SetupAttachment(RootComponent);
	Audio->bAutoActivate = false;
	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides.bAttenuate = true;
	Audio->AttenuationOverrides.bSpatialize = true;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(250.f, 0.f, 0.f);
}

void ADPMissionPlacement::BeginPlay()
{
	Super::BeginPlay();
	if (Target)
	{
		Home = Target->GetActorTransform();
	}
	if (UDPMissionSubsystem* Subsystem = UDPMissionSubsystem::Get(this))
	{
		Subsystem->OnMissionStarted.AddDynamic(this, &ADPMissionPlacement::Refresh);
		Subsystem->OnMissionCompleted.AddDynamic(this, &ADPMissionPlacement::Refresh);
	}
	Refresh(nullptr);
	if (Sound)
	{
		GetWorldTimerManager().SetTimer(SoundTimer, this, &ADPMissionPlacement::KeepSoundGoing, 0.5f, true);
	}
}

void ADPMissionPlacement::KeepSoundGoing()
{
	const UDPMissionSubsystem* Subsystem = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Subsystem ? Subsystem->GetActiveMission() : nullptr;
	const bool bOn = Sound && Active && Missions.Contains(Active->MissionId);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bNear = Player && FVector::Dist(Player->GetActorLocation(), GetActorLocation()) < SoundDistance + 250.f;
	if (bOn && bNear && !Audio->IsPlaying())
	{
		Audio->AttenuationOverrides.FalloffDistance = SoundDistance;
		Audio->SetSound(Sound);
		Audio->Play();
	}
	else if (!bOn && Audio->IsPlaying())
	{
		Audio->Stop();
	}
}

void ADPMissionPlacement::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDPMissionSubsystem* Subsystem = UDPMissionSubsystem::Get(this))
	{
		Subsystem->OnMissionStarted.RemoveDynamic(this, &ADPMissionPlacement::Refresh);
		Subsystem->OnMissionCompleted.RemoveDynamic(this, &ADPMissionPlacement::Refresh);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPMissionPlacement::Refresh(UDPMissionData*)
{
	const UDPMissionSubsystem* Subsystem = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Subsystem ? Subsystem->GetActiveMission() : nullptr;
	const bool bOn = Active && Missions.Contains(Active->MissionId);
	if (Target && bOn != bMoved)
	{
		bMoved = bOn;
		Target->SetActorTransform(bOn ? FTransform(GetActorRotation(), GetActorLocation(), Home.GetScale3D()) : Home, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (Sound)
	{
		if (bOn && !Audio->IsPlaying())
		{
			Audio->AttenuationOverrides.FalloffDistance = SoundDistance;
			Audio->SetSound(Sound);
			Audio->Play();
		}
		else if (!bOn && Audio->IsPlaying())
		{
			Audio->Stop();
		}
	}
}
