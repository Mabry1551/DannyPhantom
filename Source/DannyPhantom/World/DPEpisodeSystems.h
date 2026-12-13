#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPEpisodeSystems.generated.h"

/**
 * Night for mission steps marked bNight: dims the sun and sky light, darkens the picture a little, and lights a lamp
 * at every actor tagged DP_NightLamp. Steps marked bLampsOut switch those lamps off one after another.
 * Nothing in the level is changed for good: values are driven while the game runs and put back by day.
 * Console: DP.Night -1 (follow the mission), 0 (force day), 1 (force night).
 */
UCLASS()
class DANNYPHANTOM_API UDPNightSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPNightSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|World")
	bool IsNight() const { return Blend > 0.5f; }

private:
	void Apply();

	TWeakObjectPtr<class ADirectionalLight> Sun;
	TWeakObjectPtr<class ASkyLight> Sky;
	TWeakObjectPtr<class APostProcessVolume> Grade;
	TWeakObjectPtr<class AExponentialHeightFog> Fog;
	bool bFogWasVolumetric = false;
	bool bFogIsOurs = false;
	float FogDensity = 0.02f;
	FLinearColor FogColour = FLinearColor::White;
	TArray<TWeakObjectPtr<class APointLight>> Lamps;
	float SunIntensity = 0.f;
	FLinearColor SunColour = FLinearColor::White;
	float SkyIntensity = 0.f;
	bool bCached = false;
	float Blend = 0.f;
	float Applied = -1.f;
	float Age = 0.f;
	bool bLampsMade = false;
	int32 LampsOut = 0;
	float LampTimer = 0.f;
};

/**
 * Ghost Sense (a mark on the HUD pointing at a cloaked or distant hunter) and the Tracked meter (fills while Danny
 * is a ghost outdoors on steps marked bTracked). Light versions. Console: DP.GhostSense 0/1, DP.Tracked 0/1.
 */
UCLASS()
class DANNYPHANTOM_API UDPHunterSenseSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPHunterSenseSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

private:
	bool bSenseShown = false;
	bool bTrackedShown = false;
	float Meter = 0.f;
	float Cooldown = 0.f;
	float WarnTime = 0.f;
};
