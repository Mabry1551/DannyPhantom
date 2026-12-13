#include "Combat/DPPlayerGuardSubsystem.h"

#include "Core/DPPowerLibrary.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<float> CVarDPHitSafe(TEXT("DP.HitSafeSeconds"), 0.7f, TEXT("After the player is hit, more hits within this many seconds do nothing. 0 turns it off."));
static TAutoConsoleVariable<int32> CVarDPFreeFlight(TEXT("DP.FreeFlightTurning"), 1, TEXT("1: while flying outside attack mode the model faces where it flies. 0: locked to the camera as before."));

bool UDPPlayerGuardSubsystem::bRestoreOnNextWorld = false;
double UDPPlayerGuardSubsystem::CarriedHealth = -1.0;
float UDPPlayerGuardSubsystem::ExtraDamageScale = 1.f;

namespace
{
	const TCHAR* HealthStat = TEXT("NewEnumerator0");
	const TCHAR* MaxHealthStat = TEXT("NewEnumerator1");

	bool ReadBool(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}
}

void UDPPlayerGuardSubsystem::RestoreHealthAfterNextLoad()
{
	bRestoreOnNextWorld = true;
}

bool UDPPlayerGuardSubsystem::IsPlayerHitSafe(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UDPPlayerGuardSubsystem* Guard = World ? World->GetSubsystem<UDPPlayerGuardSubsystem>() : nullptr;
	return Guard && Guard->SafeTime > 0.f;
}

void UDPPlayerGuardSubsystem::MakeSafe(const UObject* WorldContextObject, float Seconds)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (UDPPlayerGuardSubsystem* Guard = World ? World->GetSubsystem<UDPPlayerGuardSubsystem>() : nullptr)
	{
		Guard->SafeTime = FMath::Max(Guard->SafeTime, Seconds);
	}
}

void UDPPlayerGuardSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (WorldAge <= 0.f && bRestoreOnNextWorld)
	{
		bRestoreOnNextWorld = false;
		bRestorePending = true;
		bRestoreToFull = true;
		CarriedHealth = -1.0;
	}
	WorldAge += DeltaTime;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		Known = nullptr;
		LastHealth = -1.0;
		return;
	}
	if (Known.Get() != Player)
	{
		Known = Player;
		LastHealth = -1.0;
		SafeTime = 0.f;
		bFreeFlightApplied = false;
	}
	TickHealth(Player, DeltaTime);
	TickFlight(Player, DeltaTime);
}

void UDPPlayerGuardSubsystem::TickHealth(APawn* Player, float DeltaTime)
{
	double Health = 0.0, Max = 0.0, Unused = 0.0;
	if (!UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Health))
	{
		return;
	}
	// The Blueprint's save keeps the health BAR fraction (0 to 1) and its LevelChange / LoadSaveData write that back as the
	// health itself, so every door or bus left him on about 1. Put back what he had when he left the last map.
	if (!bRestorePending && WorldAge < 6.f && Health > 0.0 && Health <= 1.0)
	{
		UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), MaxHealthStat, 0.0, Max);
		const double Back = CarriedHealth > 0.0 ? CarriedHealth : Health * FMath::Max(Max, 1.0);
		if (Back > Health + 0.5)
		{
			UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, Back, Unused);
			UE_LOG(LogDannyPhantom, Log, TEXT("Map change gave health as %.2f: put back to %.0f"), Health, Back);
			Health = Back;
			LastHealth = Back;
			bBarRefreshed = false;
			bRestorePending = true;      // reuse the bar redraw below; it ends by itself
		}
	}
	if (WorldAge > 6.f && Health > 1.0)
	{
		CarriedHealth = Health;          // what he takes through the next door
	}
	// back from a quickload after dying: the save carried the low health he had; fill it up once the save has been applied
	// the save is applied by the player Blueprint some moments in, and may be applied more than once: keep filling up for a while
	if (bRestorePending && WorldAge > 1.0f)
	{
		if (bRestoreToFull && UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), MaxHealthStat, 0.0, Max) && Max > Health + 0.5 && Health > 0.0)
		{
			UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, Max, Unused);
			UE_LOG(LogDannyPhantom, Log, TEXT("After a load: health %.0f -> %.0f"), Health, Max);
			Health = Max;
			LastHealth = Max;
			bBarRefreshed = false;
		}
		if (!bBarRefreshed && WorldAge > 2.5f)
		{
			// the health bar only redraws inside the Blueprint's own events: run its Heal with nothing to add
			bBarRefreshed = true;
			if (UFunction* Heal = Player->FindFunction(TEXT("Heal")))
			{
				uint8* Buffer = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Heal->ParmsSize, 1)));
				FMemory::Memzero(Buffer, Heal->ParmsSize);
				for (TFieldIterator<FProperty> It(Heal); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->InitializeValue_InContainer(Buffer); }
				Player->ProcessEvent(Heal, Buffer);
				for (TFieldIterator<FProperty> It(Heal); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->DestroyValue_InContainer(Buffer); }
			}
		}
		if (WorldAge > 6.f)
		{
			bRestorePending = false;
		}
	}
	// level start as Fenton: the camera and turning are only set up by the Blueprint's WalkingControls, which nothing has run yet
	if ((FentonFixes == 0 && WorldAge > 1.2f) || (FentonFixes == 1 && WorldAge > 3.2f))
	{
		++FentonFixes;
		if (!ReadBool(Player, TEXT("GoneGhost?")) && !ReadBool(Player, TEXT("isFightModeActive?")))
		{
			if (UFunction* Walk = Player->FindFunction(TEXT("WalkingControls")))
			{
				if (Walk->NumParms == 0) { Player->ProcessEvent(Walk, nullptr); }
			}
		}
	}
	if (LastHealth > 0.0 && Health <= 0.0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Fatal hit: health %.0f -> %.0f"), LastHealth, Health);
	}
	SafeTime = FMath::Max(0.f, SafeTime - DeltaTime);
	if (LastHealth > 0.0 && Health < LastHealth - 0.01 && Health > 0.0)
	{
		const float Window = CVarDPHitSafe.GetValueOnGameThread();
		if (SafeTime > 0.f)
		{
			// a second hit landed inside the safe moment: give it back
			UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, LastHealth, Unused);
			UE_LOG(LogDannyPhantom, Log, TEXT("Hit ignored (%.0f) - still safe from the last one"), LastHealth - Health);
			Health = LastHealth;
		}
		else
		{
			if (ToPlayer < 0.f)
			{
				ToPlayer = 1.f;
				GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("DamageToPlayer"), ToPlayer, GGameIni);
			}
			const float Soften = FMath::Clamp(ToPlayer, 0.f, 1.f) * FMath::Clamp(ExtraDamageScale, 0.f, 1.f);
			if (Soften < 0.99f)
			{
				// the balance file or an upgrade asks for softer hits: give part of it back
				const double Back = (LastHealth - Health) * (1.0 - Soften);
				UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, Health + Back, Unused);
				Health += Back;
			}
			UE_LOG(LogDannyPhantom, Log, TEXT("Player hit for %.0f (health %.0f -> %.0f)"), LastHealth - Health, LastHealth, Health);
			SafeTime = Window;
		}
	}
	LastHealth = Health;
}

void UDPPlayerGuardSubsystem::TickFlight(APawn* Player, float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(Player);
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		return;
	}
	const bool bFlying = Move->MovementMode == MOVE_Flying && ReadBool(Player, TEXT("IsFlying?"));
	const bool bFighting = ReadBool(Player, TEXT("isFightModeActive?")) || ReadBool(Player, TEXT("isLockedOn?"));
	const bool bWantFree = bFlying && !bFighting && CVarDPFreeFlight.GetValueOnGameThread() != 0;
	if (bWantFree)
	{
		// free flight: the camera orbits, the model turns toward where he is flying
		Player->bUseControllerRotationPitch = false;
		Player->bUseControllerRotationYaw = false;
		Player->bUseControllerRotationRoll = false;
		Move->bOrientRotationToMovement = true;
		bFreeFlightApplied = true;
		if (Move->GetCurrentAcceleration().IsNearlyZero())
		{
			// hovering: level out instead of staying tilted from the last dive or climb
			FRotator R = Player->GetActorRotation();
			R.Pitch = FMath::FInterpTo(R.Pitch, 0.f, DeltaTime, 5.f);
			R.Roll = FMath::FInterpTo(R.Roll, 0.f, DeltaTime, 5.f);
			Player->SetActorRotation(R);
		}
	}
	else if (bFreeFlightApplied)
	{
		bFreeFlightApplied = false;
		if (bFlying)
		{
			// attack mode or lock-on while flying: back to facing where the camera looks, as the player Blueprint sets it
			Player->bUseControllerRotationPitch = true;
			Player->bUseControllerRotationYaw = true;
			Player->bUseControllerRotationRoll = true;
			Move->bOrientRotationToMovement = false;
		}
	}
}
