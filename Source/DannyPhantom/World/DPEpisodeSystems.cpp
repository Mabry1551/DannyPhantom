#include "World/DPEpisodeSystems.h"

#include "Powers/DPOvershadowSubsystem.h"

#include "Bosses/DPSkulkerBoss.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarDPNight(TEXT("DP.Night"), -1, TEXT("-1: night follows the mission step. 0: always day. 1: always night."));
static TAutoConsoleVariable<int32> CVarDPGhostSense(TEXT("DP.GhostSense"), 1, TEXT("1: the Ghost Sense mark is shown. 0: off."));
static TAutoConsoleVariable<int32> CVarDPTracked(TEXT("DP.Tracked"), 1, TEXT("1: the Tracked meter works. 0: off."));

void UDPNightSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	FDPObjective Objective;
	const bool bStep = Missions && Missions->GetCurrentObjective(Objective);
	const int32 Force = CVarDPNight.GetValueOnGameThread();
	const bool bWant = Force == 1 || (Force != 0 && bStep && Objective.bNight);
	const float Target = bWant ? 1.f : 0.f;
	if (Age < 3.f) { Blend = Target; }                    // a level that opens at night is night from the first frame
	else { Blend = FMath::FInterpConstantTo(Blend, Target, DeltaTime, 0.4f); }
	if (Blend <= 0.f && Applied <= 0.f)
	{
		return;       // plain day: leave everything alone
	}
	if (!bCached)
	{
		bCached = true;
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(It->GetLightComponent());
			if (C && (!Sun.IsValid() || C->IsUsedAsAtmosphereSunLight()))
			{
				Sun = *It;
				SunIntensity = C->Intensity;
				SunColour = C->GetLightColor();
			}
		}
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
		{
			Sky = *It;
			if (It->GetLightComponent()) { SkyIntensity = It->GetLightComponent()->Intensity; }
			break;
		}
		if (!Sun.IsValid())
		{
			return;       // an indoor map with no sun: nothing to do
		}
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		if (APostProcessVolume* Volume = GetWorld()->SpawnActor<APostProcessVolume>(Params))
		{
			Volume->bUnbound = true;
			Volume->Priority = 50.f;
			Volume->Settings.bOverride_AutoExposureBias = true;       // exposure only: the colour comes from the lights, not a tint
			Grade = Volume;
		}
		for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
		{
			Fog = *It;
			if (UExponentialHeightFogComponent* C = It->GetComponent())
			{
				bFogWasVolumetric = C->bEnableVolumetricFog;
				FogDensity = C->FogDensity;
				FogColour = C->FogInscatteringLuminance;
			}
			break;
		}
		if (!Fog.IsValid())
		{
			// no fog in this map: bring one for the night (it is taken away again by day)
			if (AExponentialHeightFog* Made = GetWorld()->SpawnActor<AExponentialHeightFog>(Params))
			{
				if (UExponentialHeightFogComponent* C = Made->GetComponent())
				{
					C->SetMobility(EComponentMobility::Movable);
					C->SetFogDensity(0.f);
					FogDensity = 0.f;
					FogColour = C->FogInscatteringLuminance;
				}
				Fog = Made;
				bFogIsOurs = true;
			}
		}
	}
	if (!Sun.IsValid())
	{
		return;
	}
	if (!FMath::IsNearlyEqual(Blend, Applied, 0.002f))
	{
		Apply();
	}
	// street lamps: one light at every marked lamp, lit at night
	if (Blend > 0.5f && !bLampsMade)
	{
		bLampsMade = true;
		LampsOut = 0;
		static const FName LampTag(TEXT("DP_NightLamp"));
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (!It->ActorHasTag(LampTag))
			{
				continue;
			}
			if (APointLight* Light = GetWorld()->SpawnActor<APointLight>(It->GetActorLocation() + FVector(0.f, 0.f, 20.f), FRotator::ZeroRotator, Params))
			{
				if (UPointLightComponent* C = Cast<UPointLightComponent>(Light->GetLightComponent()))
				{
					C->SetMobility(EComponentMobility::Movable);
					C->SetIntensityUnits(ELightUnits::Candelas);
					C->SetIntensity(900.f);
					C->SetAttenuationRadius(2200.f);
					C->SetLightColor(FLinearColor(1.f, 0.82f, 0.55f));
					C->SetCastShadows(false);
				}
				Lamps.Add(Light);
			}
		}
		UE_LOG(LogDannyPhantom, Log, TEXT("Night: %d street lamps lit"), Lamps.Num());
	}
	else if (Blend < 0.5f && bLampsMade)
	{
		bLampsMade = false;
		for (const TWeakObjectPtr<APointLight>& L : Lamps) { if (L.IsValid()) { L->Destroy(); } }
		Lamps.Reset();
	}
	// "lamps out": they die one after another
	if (bLampsMade && bStep && Objective.bLampsOut && LampsOut < Lamps.Num())
	{
		LampTimer -= DeltaTime;
		if (LampTimer <= 0.f)
		{
			LampTimer = Age < 4.f ? 0.f : 0.3f;        // after a reload they are simply already out
			if (APointLight* L = Lamps[LampsOut].Get()) { L->SetActorHiddenInGame(true); if (L->GetLightComponent()) { L->GetLightComponent()->SetVisibility(false); } }
			++LampsOut;
		}
	}
}

void UDPNightSubsystem::Apply()
{
	Applied = Blend;
	if (ADirectionalLight* S = Sun.Get())
	{
		if (ULightComponent* C = S->GetLightComponent())
		{
			C->SetIntensity(FMath::Lerp(SunIntensity, SunIntensity * 0.035f, Blend));
			C->SetLightColor(FMath::Lerp(SunColour, FLinearColor(0.45f, 0.58f, 1.f), Blend));
		}
	}
	if (ASkyLight* K = Sky.Get())
	{
		if (USkyLightComponent* C = K->GetLightComponent())
		{
			C->SetIntensity(FMath::Lerp(SkyIntensity, SkyIntensity * 0.22f, Blend));
		}
	}
	if (APostProcessVolume* G = Grade.Get())
	{
		G->Settings.AutoExposureBias = -2.2f * Blend;       // stops the camera brightening the night back up to day
		G->BlendWeight = Blend > 0.f ? 1.f : 0.f;
	}
	if (AExponentialHeightFog* F = Fog.Get())
	{
		if (UExponentialHeightFogComponent* C = F->GetComponent())
		{
			// thin moonlit fog with volumetric fog on, so lamps and torches throw visible beams
			C->SetVolumetricFog(Blend > 0.01f ? true : bFogWasVolumetric);
			C->SetFogDensity(FMath::Lerp(FogDensity, FMath::Max(FogDensity, 0.035f), Blend));
			C->SetFogInscatteringColor(FMath::Lerp(FogColour, FLinearColor(0.012f, 0.018f, 0.04f), Blend));
			C->SetVolumetricFogScatteringDistribution(0.6f);
		}
	}
}

// ---- Ghost Sense and the Tracked meter ------------------------------------------------------------------------------

void UDPHunterSenseSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Missions || !Player)
	{
		return;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const APlayerController* PC = Cast<APlayerController>(Player->GetController());

	// ---- Ghost Sense: where is the hunter?
	const AActor* Target = nullptr;
	if (CVarDPGhostSense.GetValueOnGameThread() != 0 && !Missions->IsCutscenePlaying())
	{
		const bool bPing = Progress && (Progress->HasStoryFlag(TEXT("M10_HunterPing")) || Progress->HasStoryFlag(TEXT("GhostSenseOn")));
		float Best = 7000.f;
		for (TActorIterator<ADPSkulkerBoss> It(GetWorld()); It; ++It)
		{
			if (It->GetPhase() == EDPSkulkerPhase::Hidden || It->GetPhase() == EDPSkulkerPhase::Weakened)
			{
				continue;
			}
			const float Dist = FVector::Dist(It->GetActorLocation(), Player->GetActorLocation());
			if (Dist < Best && (It->IsCloaked() || (bPing && Dist > 1200.f)))
			{
				Best = Dist;
				Target = *It;
			}
		}
		static const FName SenseTag(TEXT("GhostSenseTarget"));
		for (TActorIterator<APawn> It(GetWorld()); bPing && It; ++It)
		{
			const float Dist = FVector::Dist(It->GetActorLocation(), Player->GetActorLocation());
			if (*It != Player && !It->IsHidden() && Dist < Best && It->ActorHasTag(SenseTag))
			{
				Best = Dist;
				Target = *It;
			}
		}
		if (Target)
		{
			FVector From = Player->GetActorLocation();
			FRotator Look = Player->GetActorRotation();
			if (PC) { PC->GetPlayerViewPoint(From, Look); }
			const float Angle = FMath::FindDeltaAngleDegrees(Look.Yaw, (Target->GetActorLocation() - From).Rotation().Yaw);
			Missions->SetGhostSense(Angle, FMath::Clamp(1.f - Best / 7000.f, 0.3f, 1.f));
			bSenseShown = true;
		}
	}
	if (!Target && bSenseShown)
	{
		bSenseShown = false;
		Missions->SetGhostSense(0.f, 0.f);
	}

	// ---- Tracked: the hunter closes in while Danny is a ghost in the open
	FDPObjective Objective;
	const bool bTracking = CVarDPTracked.GetValueOnGameThread() != 0 && Missions->GetCurrentObjective(Objective) && Objective.bTracked
		&& GetWorld()->GetMapName().Contains(TEXT("OpenWorldMap")) && !Missions->IsCutscenePlaying();
	if (WarnTime > 0.f)
	{
		WarnTime -= DeltaTime;
		if (WarnTime <= 0.f) { Missions->ShowCallout(FText::GetEmpty(), FText::GetEmpty()); }
	}
	if (!bTracking)
	{
		if (bTrackedShown)
		{
			bTrackedShown = false;
			Meter = 0.f;
			Missions->SetTracked(-1.f);
		}
		return;
	}
	const FBoolProperty* Ghost = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?"));
	const bool bGhost = Ghost && Ghost->GetPropertyValue_InContainer(Player) && !UDPOvershadowSubsystem::IsOvershadowing(this);
	Cooldown = FMath::Max(0.f, Cooldown - DeltaTime);
	Meter = FMath::Clamp(Meter + (bGhost && Cooldown <= 0.f ? DeltaTime / 12.f : -DeltaTime / 6.f), 0.f, 1.f);
	Missions->SetTracked(Meter);
	bTrackedShown = true;
	if (Meter >= 1.f)
	{
		// found: a warning and the red glow of his sights for a moment (no fight)
		Meter = 0.f;
		Cooldown = 20.f;
		WarnTime = 3.5f;
		Missions->ShowCallout(NSLOCTEXT("DP", "TrackedBig", "TRACKED"), NSLOCTEXT("DP", "TrackedHow", "The hunter has your trail. Change back or get indoors."), FLinearColor(1.f, 0.25f, 0.2f));
		if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(Player, FLinearColor(1.f, 0.05f, 0.05f), 2.f); }
		if (UGameInstance* GI = GetWorld()->GetGameInstance())
		{
			UDPDialogueSubsystem* Dialogue = GI->GetSubsystem<UDPDialogueSubsystem>();
			if (Dialogue && !Dialogue->IsPlaying()) { Dialogue->PlayDialogue(TEXT("M10_Tracked")); }
		}
	}
}
