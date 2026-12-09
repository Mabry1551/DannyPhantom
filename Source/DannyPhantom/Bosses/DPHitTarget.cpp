#include "Bosses/DPHitTarget.h"

#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Missions/DPMissionTypes.h"
#include "TimerManager.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ADPHitTarget::ADPHitTarget()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetNotifyRigidBodyCollision(true);
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StandIn(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (StandIn.Succeeded())
	{
		Mesh->SetStaticMesh(StandIn.Object);
		Mesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 2.4f));
	}
	Tags.Add(TEXT("Enemy"));
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
	Glow->SetAttenuationRadius(700.f);
	Glow->SetCastShadows(false);
	Glow->SetVisibility(false);
	Glow->SetUsingAbsoluteScale(true);
	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->SetupAttachment(RootComponent);
	Audio->bAutoActivate = false;
	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides.bAttenuate = true;
	Audio->AttenuationOverrides.bSpatialize = true;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(350.f, 0.f, 0.f);
}

void ADPHitTarget::BeginPlay()
{
	Super::BeginPlay();
	Glow->SetLightColor(GlowColour);
	GetWorldTimerManager().SetTimer(GlowTimer, this, &ADPHitTarget::UpdateGlow, (bGlow || LoopSound) ? 0.05f : 0.5f, true);
}

void ADPHitTarget::UpdateGlow()
{
	// Loaded back into a mission whose "break these" step is already done: they stay broken.
	if (!bBroken && !ReportTag.IsNone())
	{
		const UDPMissionSubsystem* Subsystem = UDPMissionSubsystem::Get(this);
		const UDPMissionData* Active = Subsystem ? Subsystem->GetActiveMission() : nullptr;
		const int32 Current = Subsystem ? Subsystem->GetCurrentObjectiveIndex() : -1;
		if (Active && Current >= 0)
		{
			for (int32 i = 0; i < Current && i < Active->Objectives.Num(); ++i)
			{
				if (Active->Objectives[i].Type == EDPObjectiveType::Custom && Active->Objectives[i].TargetTag == ReportTag)
				{
					bBroken = true;
					SetActorHiddenInGame(true);
					SetActorEnableCollision(false);
					Tags.Remove(TEXT("Enemy"));
					break;
				}
			}
		}
	}
	if (LoopSound)
	{
		const UDPMissionSubsystem* Subsystem = UDPMissionSubsystem::Get(this);
		const UDPMissionData* Active = Subsystem ? Subsystem->GetActiveMission() : nullptr;
		const bool bPlay = !bBroken && (SoundMissions.Num() == 0 || (Active && SoundMissions.Contains(Active->MissionId)));
		if (bPlay && !Audio->IsPlaying())
		{
			Audio->AttenuationOverrides.FalloffDistance = SoundDistance;
			Audio->SetSound(LoopSound);
			Audio->Play();
		}
		else if (!bPlay && Audio->IsPlaying())
		{
			Audio->FadeOut(0.4f, 0.f);
		}
	}
	bool bOn = bGlow && !bBroken;
	if (bOn && bOnlyDuringObjective && !ReportTag.IsNone())
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		bOn = Missions && Missions->IsCurrentObjective(EDPObjectiveType::Custom, ReportTag);
	}
	if (Glow->IsVisible() != bOn)
	{
		Glow->SetVisibility(bOn);
	}
	if (bOn)
	{
		GlowTime += 0.05f;
		Glow->SetIntensity(GlowIntensity * (0.75f + 0.25f * FMath::Sin(GlowTime * 5.f)));
	}
}

void ADPHitTarget::ReceiveDPHit()
{
	if (bBroken)
	{
		return;
	}
	if (bOnlyDuringObjective && !ReportTag.IsNone())
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		if (!Missions || !Missions->IsCurrentObjective(EDPObjectiveType::Custom, ReportTag))
		{
			return;
		}
	}
	++Hits;
	OnHit(FMath::Max(0, HitsToBreak - Hits));
	if (Hits < HitsToBreak)
	{
		return;
	}
	bBroken = true;
	OnBroken();
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ReportTag, 1);
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	Tags.Remove(TEXT("Enemy"));
}
