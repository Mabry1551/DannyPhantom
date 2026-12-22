#include "Combat/DPCombatSubsystem.h"
#include "Combat/DPArmour.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Audio/SndGameSound.h"

#include "Combat/DPHomingSubsystem.h"
#include "Combat/DPPowerWheel.h"
#include "Core/DPProgressSubsystem.h"
#include "Combat/DPPlayerGuardSubsystem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/UserWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Economy/EcoWalletSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "Components/MeshComponent.h"
#include "InputCoreTypes.h"
#include "Core/DPPowerLibrary.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarDPHitFeel(TEXT("DP.HitFeel"), 1, TEXT("1: flashes, shoves, freezes and camera jolts on hits. 0: none."));
static TAutoConsoleVariable<int32> CVarDPAutoRetarget(TEXT("DP.AutoRetarget"), 1, TEXT("1: lock-on moves to the next enemy when the target is gone."));
static TAutoConsoleVariable<float> CVarDPAttackModeRate(TEXT("DP.AttackModeRate"), 1.5f, TEXT("How much faster attacks come out in attack mode (1 = no faster)."));
static TAutoConsoleVariable<int32> CVarDPLockCamera(TEXT("DP.LockCamera"), 1, TEXT("1: while locked on, the camera centres the target. 0: left to the Blueprint."));
static TAutoConsoleVariable<float> CVarDPGhostHealDelay(TEXT("DP.GhostHealDelay"), 10.f, TEXT("Seconds a ghost must go without being hit before it may heal itself."));
static TAutoConsoleVariable<float> CVarDPGhostHealRate(TEXT("DP.GhostHealRate"), 3.f, TEXT("Health per second a ghost may heal itself after that wait. Below 0 leaves the Blueprint's own healing alone."));
static TAutoConsoleVariable<int32> CVarDPDashLevel(TEXT("DP.DashLevel"), 0, TEXT("Testing: 1, 2 or 3 forces the dash's level. 0: the level bought at the lab computer."));
static TAutoConsoleVariable<float> CVarDPDashLevel2(TEXT("DP.DashLevel2Scale"), 1.2f, TEXT("How much faster the dash launches at level 2 (distance grows about with the square of this)."));
static TAutoConsoleVariable<float> CVarDPDashLevel3(TEXT("DP.DashLevel3Scale"), 1.4f, TEXT("How much faster the dash launches at level 3."));
static TAutoConsoleVariable<float> CVarDPDashCooldown3(TEXT("DP.DashLevel3Cooldown"), 0.7f, TEXT("Seconds between dashes at level 3 (0.9 below that)."));
static TAutoConsoleVariable<int32> CVarDPLogHits(TEXT("DP.LogHits"), 0, TEXT("1: write every attack that reaches something to the log (attack, target, how it was dealt)."));
static TAutoConsoleVariable<float> CVarDPShotGap(TEXT("DP.EnemyShotGap"), 0.5f, TEXT("Seconds that must pass between two flying ghosts' shots."));

namespace
{
	const TCHAR* HealthStat = TEXT("NewEnumerator0");
	const FName EnemyTag(TEXT("Enemy"));
	const FName BossTag(TEXT("Boss"));

	bool ReadBool(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}

	AActor* ReadLock(const APawn* Player)
	{
		const FObjectProperty* Lock = Player ? FindFProperty<FObjectProperty>(Player->GetClass(), TEXT("TargetLock")) : nullptr;
		return Lock ? Cast<AActor>(Lock->GetObjectPropertyValue_InContainer(Player)) : nullptr;
	}
}

int32 UDPCombatSubsystem::DefensiveSlot = 10;
int64 UDPCombatSubsystem::OffensiveSlot = -1;
bool UDPCombatSubsystem::bNoAttackPower = false;

namespace
{
	// The player Blueprint keeps ONE picked power ("PowerList"). These read and write it, and tell which kind it is.
	bool ReadPowerList(const APawn* Pawn, int64& Value, const UEnum*& Enum)
	{
		const FProperty* P = Pawn ? FindFProperty<FProperty>(Pawn->GetClass(), TEXT("PowerList")) : nullptr;
		if (const FByteProperty* B = CastField<FByteProperty>(P)) { Enum = B->Enum; Value = B->GetPropertyValue_InContainer(Pawn); return true; }
		if (const FEnumProperty* E = CastField<FEnumProperty>(P)) { Enum = E->GetEnum(); Value = E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Pawn)); return true; }
		return false;
	}

	void WritePowerList(APawn* Pawn, int64 Value)
	{
		const FProperty* P = Pawn ? FindFProperty<FProperty>(Pawn->GetClass(), TEXT("PowerList")) : nullptr;
		if (const FByteProperty* B = CastField<FByteProperty>(P)) { B->SetPropertyValue_InContainer(Pawn, static_cast<uint8>(Value)); }
		else if (const FEnumProperty* E = CastField<FEnumProperty>(P)) { E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Pawn), Value); }
	}

	// the N in "NewEnumeratorN", or -1
	int32 NumberOf(const UEnum* Enum, int64 Value)
	{
		if (!Enum) { return -1; }
		const FString Name = Enum->GetNameStringByValue(Value);
		int32 At = INDEX_NONE;
		if (!Name.FindLastChar(TEXT('r'), At)) { return -1; }
		const FString Digits = Name.Mid(At + 1);
		return Digits.IsNumeric() ? FCString::Atoi(*Digits) : -1;
	}

	// 8, 9 or 10 for a defensive entry, 0 for anything else
	int32 DefensiveNumber(const UEnum* Enum, int64 Value)
	{
		if (!Enum) { return 0; }
		const FString Name = Enum->GetNameStringByValue(Value);
		if (Name.EndsWith(TEXT("NewEnumerator8"))) { return 8; }
		if (Name.EndsWith(TEXT("NewEnumerator9"))) { return 9; }
		if (Name.EndsWith(TEXT("NewEnumerator10"))) { return 10; }
		return 0;
	}
}

int32 UDPCombatSubsystem::GetOffensiveNumber(const APawn* Player)
{
	int64 Value = 0;
	const UEnum* Enum = nullptr;
	if (!ReadPowerList(Player, Value, Enum) || DefensiveNumber(Enum, Value) != 0)
	{
		return -1;
	}
	return NumberOf(Enum, Value);
}

void UDPCombatSubsystem::EquipOffensive(APawn* Player, int32 Number)
{
	int64 Value = 0;
	const UEnum* Enum = nullptr;
	if (!ReadPowerList(Player, Value, Enum) || !Enum)
	{
		return;
	}
	const int64 Wanted = Enum->GetValueByNameString(FString::Printf(TEXT("NewEnumerator%d"), Number));
	if (Wanted == INDEX_NONE)
	{
		return;
	}
	WritePowerList(Player, Wanted);
	OffensiveSlot = Wanted;
	bNoAttackPower = false;
	if (ReadBool(Player, TEXT("isFightModeActive?")))
	{
		if (UFunction* Equip = Player->FindFunction(TEXT("EquipPower")))
		{
			if (Equip->NumParms == 0) { Player->ProcessEvent(Equip, nullptr); }
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Attack slot: power %d"), Number);
}

void UDPCombatSubsystem::EquipDefensive(const UObject*, int32 Number)
{
	if (Number >= 8 && Number <= 10 && DefensiveSlot != Number)
	{
		DefensiveSlot = Number;
		UE_LOG(LogDannyPhantom, Log, TEXT("Defensive slot: %s"), *GetDefensiveSlotName());
	}
}

FString UDPCombatSubsystem::GetDefensiveSlotName()
{
	return DefensiveSlot == 8 ? TEXT("Invis") : DefensiveSlot == 9 ? TEXT("Intangibility") : TEXT("Shield");
}

// Two slots from one: a defensive pick on the wheel is remembered here and the Blueprint's single pick goes back to the offensive one.
void UDPCombatSubsystem::TickPowerSlots(APawn* Player)
{
	int64 Value = 0;
	const UEnum* Enum = nullptr;
	if (!ReadPowerList(Player, Value, Enum))
	{
		return;
	}
	// the picks saved with the story: put the attack one back once the Blueprint has finished its own loading
	if (PendingOffensive >= 0)
	{
		if (SlotsAge < 3.f)
		{
			return;
		}
		EquipOffensive(Player, PendingOffensive);
		PendingOffensive = -1;
		ReadPowerList(Player, Value, Enum);
	}
	// and keep the save up to date whenever either slot changes
	const int32 OffNow = OffensiveSlot >= 0 ? NumberOf(Enum, OffensiveSlot) : -1;
	if (SlotsAge > 3.f && (OffNow != SavedOffensive || DefensiveSlot != SavedDefensive))
	{
		SavedOffensive = OffNow;
		SavedDefensive = DefensiveSlot;
		if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
		{
			Progress->SetPowerSlots(OffNow, DefensiveSlot);
		}
	}
	const int32 Def = DefensiveNumber(Enum, Value);
	if (Def == 0)
	{
		OffensiveSlot = Value;
		return;
	}
	if (ReadBool(Player, TEXT("WeaponWheel?")))
	{
		return;       // the wheel is still open: wait for the choice to be final
	}
	if (DefensiveSlot != Def)
	{
		DefensiveSlot = Def;
		UE_LOG(LogDannyPhantom, Log, TEXT("Defensive slot: %s"), *GetDefensiveSlotName());
	}
	if (OffensiveSlot >= 0)
	{
		WritePowerList(Player, OffensiveSlot);
		if (ReadBool(Player, TEXT("isFightModeActive?")))
		{
			if (UFunction* Equip = Player->FindFunction(TEXT("EquipPower")))
			{
				if (Equip->NumParms == 0) { Player->ProcessEvent(Equip, nullptr); }
			}
		}
	}
}

void UDPCombatSubsystem::DefencePressed()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || !ReadBool(Player, TEXT("GoneGhost?")))
	{
		return;       // same rule as the Blueprint: these are ghost powers
	}
	int64 Value = 0;
	const UEnum* Enum = nullptr;
	if (ReadPowerList(Player, Value, Enum) && DefensiveNumber(Enum, Value) != 0)
	{
		return;       // the Blueprint's own pick is a defensive one right now: it handles this press itself
	}
	const TCHAR* Event = DefensiveSlot == 8 ? TEXT("ActivateInvisibility") : DefensiveSlot == 9 ? TEXT("Activate Intangibility") : TEXT("ActivateShield");
	if (!UDPPowerLibrary::CanUsePowerByName(Player, GetDefensiveSlotName()))
	{
		return;
	}
	if (UFunction* Fn = Player->FindFunction(Event))
	{
		if (Fn->NumParms == 0) { Player->ProcessEvent(Fn, nullptr); }
	}
}

// The shield costs a little ghost power while it is up, and drops when the power runs out.
void UDPCombatSubsystem::TickShieldDrain(APawn* Player, float DeltaTime)
{
	if (!ReadBool(Player, TEXT("isBlocking?")))
	{
		return;
	}
	if (ShieldDrain < 0.f)
	{
		ShieldDrain = 2.f;       // power points per second; the power bar holds 100
		GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("ShieldDrainPerSecond"), ShieldDrain, GGameIni);
	}
	double Power = 0.0, Unused = 0.0;
	if (ShieldDrain <= 0.f || !UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), TEXT("NewEnumerator3"), 0.0, Power))
	{
		return;
	}
	Power = FMath::Max(0.0, Power - ShieldDrain * DeltaTime);
	UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), TEXT("NewEnumerator3"), Power, Unused);
	if (Power <= 0.0)
	{
		if (UFunction* Drop = Player->FindFunction(TEXT("Destroy Shield")))
		{
			if (Drop->NumParms == 0) { Player->ProcessEvent(Drop, nullptr); }
		}
	}
}

UDPCombatSubsystem* UDPCombatSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDPCombatSubsystem>() : nullptr;
}

void UDPCombatSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		const int32 Def = Progress->GetDefensivePowerSlot();
		if (Def >= 8 && Def <= 10) { DefensiveSlot = Def; }
		PendingOffensive = Progress->GetOffensivePowerSlot();
	}
	GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("DamageToEnemies"), ToEnemies, GGameIni);
	GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("DamageToBosses"), ToBosses, GGameIni);
}

bool UDPCombatSubsystem::DealDamage(const UObject* WorldContextObject, AActor* Target, float Amount)
{
	if (!Target || Amount <= 0.f)
	{
		return false;
	}
	const bool bPlayer = Target == UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
	if (bPlayer && UDPPlayerGuardSubsystem::IsPlayerHitSafe(WorldContextObject))
	{
		return false;
	}
	double Unused = 0.0;
	if (!UDPPowerLibrary::CallStat(Target, TEXT("Subtract Value"), HealthStat, Amount, Unused))
	{
		return false;
	}
	if (bPlayer)
	{
		if (UFunction* Check = Target->FindFunction(TEXT("HealthCheck")))
		{
			if (Check->NumParms == 0) { Target->ProcessEvent(Check, nullptr); }
		}
	}
	return true;
}

bool UDPCombatSubsystem::RequestShot(const AActor* Ghost)
{
	if (IsFrozen(Ghost))
	{
		return false;       // frozen solid: no shots
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (Now - LastShotTime < CVarDPShotGap.GetValueOnGameThread())
	{
		return false;
	}
	LastShotTime = Now;
	return true;
}

void UDPCombatSubsystem::Flash(AActor* Actor, FLinearColor Colour, float Seconds)
{
	if (!Actor || CVarDPHitFeel.GetValueOnGameThread() == 0)
	{
		return;
	}
	if (!bTriedMaterial)
	{
		bTriedMaterial = true;
		FlashMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash"));
	}
	if (!FlashMaterial)
	{
		return;
	}
	for (FFlash& F : Flashes)
	{
		if (F.Actor == Actor)
		{
			F.Time = FMath::Max(F.Time, Seconds);
			for (const TWeakObjectPtr<UMaterialInstanceDynamic>& M : F.Ours)
			{
				if (M.IsValid()) { M->SetVectorParameterValue(TEXT("Colour"), Colour); }
			}
			return;
		}
	}
	FFlash& F = Flashes.AddDefaulted_GetRef();
	F.Actor = Actor;
	F.Time = Seconds;
	TArray<UMeshComponent*> Meshes;
	Actor->GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh || !Mesh->IsVisible())
		{
			continue;
		}
		UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(FlashMaterial, this);
		Glow->SetVectorParameterValue(TEXT("Colour"), Colour);
		F.Meshes.Add(Mesh);
		F.Before.Add(Mesh->GetOverlayMaterial());
		F.Ours.Add(Glow);
		Mesh->SetOverlayMaterial(Glow);
	}
}

void UDPCombatSubsystem::JoltCamera(float Strength)
{
	if (CVarDPHitFeel.GetValueOnGameThread() == 0)
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	USpringArmComponent* Found = Player ? Player->FindComponentByClass<USpringArmComponent>() : nullptr;
	if (!Found)
	{
		return;
	}
	if (JoltTime <= 0.f || Arm.Get() != Found)
	{
		Arm = Found;
		ArmBase = Found->SocketOffset;
	}
	JoltTime = 0.22f;
	JoltStrength = FMath::Max(JoltStrength, Strength);
}

void UDPCombatSubsystem::EnemyHit(APawn* Enemy, APawn* Player, double Lost, FTracked& Track, double& Health)
{
	Track.LastHit = GetWorld()->GetTimeSeconds();
	if (Lost >= 2.0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("%s hit for %.0f (health %.0f -> %.0f)"), *Enemy->GetName(), Lost, Health + Lost, Health);
	}
	const bool bBoss = Enemy->ActorHasTag(BossTag);
	const float Scale = bBoss ? ToBosses : ToEnemies;
	double Unused = 0.0;
	if (Health > 0.0 && Scale > 1.01f)
	{
		UDPPowerLibrary::CallStat(Enemy, TEXT("Subtract Value"), HealthStat, Lost * (Scale - 1.f), Unused);
		UDPPowerLibrary::CallStat(Enemy, TEXT("Stat Check"), HealthStat, 0.0, Health);
	}
	else if (Health > 0.0 && Scale < 0.99f && Scale >= 0.f)
	{
		Health += Lost * (1.f - Scale);
		UDPPowerLibrary::CallStat(Enemy, TEXT("Set Stat Value"), HealthStat, Health, Unused);
	}
	const float Part = static_cast<float>(Lost / FMath::Max(Track.Max, 1.0));
	if (Part < 0.02f || CVarDPHitFeel.GetValueOnGameThread() == 0)
	{
		return;       // a slow drain (e.g. a weak ghost fading away) is not a hit
	}
	Flash(Enemy, FLinearColor(1.f, 1.f, 1.f), 0.12f);
	if (ACharacter* Character = Cast<ACharacter>(Enemy))
	{
		if (Health > 0.0 && Player)
		{
			FVector Away = Enemy->GetActorLocation() - Player->GetActorLocation();
			Away.Z = 0.f;
			const float Push = FMath::Clamp(Part * 4000.f, 250.f, 1100.f) * (bBoss ? 0.3f : 1.f);
			Character->LaunchCharacter(Away.GetSafeNormal() * Push + FVector(0.f, 0.f, 60.f), true, false);
		}
	}
	if (Part >= 0.1f)
	{
		Enemy->CustomTimeDilation = 0.05f;
		FFreeze& Z = Freezes.AddDefaulted_GetRef();
		Z.Actor = Enemy;
		Z.Time = 0.07f;
	}
	JoltCamera(Part >= 0.2f ? 0.6f : 0.3f);
}

void UDPCombatSubsystem::SetLock(APawn* Player, AActor* NewTarget)
{
	const FObjectProperty* Lock = Player ? FindFProperty<FObjectProperty>(Player->GetClass(), TEXT("TargetLock")) : nullptr;
	if (Lock && NewTarget && NewTarget->IsA(Lock->PropertyClass))
	{
		Lock->SetObjectPropertyValue_InContainer(Player, NewTarget);
		Flash(NewTarget, FLinearColor(1.f, 0.85f, 0.1f), 0.25f);
		UE_LOG(LogDannyPhantom, Log, TEXT("Lock-on moved to %s"), *NewTarget->GetName());
		UGameSoundLibrary::PlayGameSound(this, TEXT("LockOn"));
	}
}

void UDPCombatSubsystem::TickTargeting(APawn* Player)
{
	if (CVarDPAutoRetarget.GetValueOnGameThread() == 0 || !ReadBool(Player, TEXT("isLockedOn?")))
	{
		return;
	}
	const AActor* Current = ReadLock(Player);
	if (Current && !Current->IsHidden() && !Current->IsActorBeingDestroyed())
	{
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(Player->GetController());
	FVector From = Player->GetActorLocation();
	FRotator Look = Player->GetActorRotation();
	if (PC) { PC->GetPlayerViewPoint(From, Look); }
	if (AActor* Next = UDPHomingSubsystem::PickTarget(Player, From, Look.Vector(), 100.f, 4500.f))
	{
		SetLock(Player, Next);
	}
	else
	{
		Unlock();       // nobody left to lock on to
	}
}

void UDPCombatSubsystem::LockButtonPressed()
{
	bUnlockAsked = bWasLocked;      // acted on next frame, after the Blueprint's own handling of the press
}

void UDPCombatSubsystem::Unlock()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	if (const FBoolProperty* Locked = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isLockedOn?")))
	{
		Locked->SetPropertyValue_InContainer(Player, false);
	}
	if (const FObjectProperty* Lock = FindFProperty<FObjectProperty>(Player->GetClass(), TEXT("TargetLock")))
	{
		Lock->SetObjectPropertyValue_InContainer(Player, nullptr);
	}
	if (const FObjectProperty* Marker = FindFProperty<FObjectProperty>(Player->GetClass(), TEXT("TargetAquiredStatRef")))
	{
		if (UUserWidget* Widget = Cast<UUserWidget>(Marker->GetObjectPropertyValue_InContainer(Player)))
		{
			Widget->RemoveFromParent();
		}
	}
	if (UFunction* Reset = Player->FindFunction(TEXT("EnemyOverlayReset")))
	{
		if (Reset->NumParms == 0) { Player->ProcessEvent(Reset, nullptr); }
	}
	// on foot and out of attack mode the Blueprint's walking set-up gives the free camera back; in the air the flight code does
	if (!ReadBool(Player, TEXT("IsFlying?")) && !ReadBool(Player, TEXT("isFightModeActive?")))
	{
		if (UFunction* Walk = Player->FindFunction(TEXT("WalkingControls")))
		{
			if (Walk->NumParms == 0) { Player->ProcessEvent(Walk, nullptr); }
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Lock-on off"));
	UGameSoundLibrary::PlayGameSound(this, TEXT("LockOff"));
}

void UDPCombatSubsystem::SwitchTarget(bool bToTheRight)
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || !ReadBool(Player, TEXT("isLockedOn?")))
	{
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(Player->GetController());
	FVector From = Player->GetActorLocation();
	FRotator Look = Player->GetActorRotation();
	if (PC) { PC->GetPlayerViewPoint(From, Look); }
	const AActor* Current = ReadLock(Player);
	auto AngleOf = [&](const AActor* A)
	{
		const FVector To = A->GetActorLocation() - From;
		return FMath::FindDeltaAngleDegrees(Look.Yaw, To.Rotation().Yaw);       // negative = left of the view, positive = right
	};
	const float Sign = bToTheRight ? 1.f : -1.f;       // looking for the next one to the left is the same search, mirrored
	const float Here = Current ? AngleOf(Current) * Sign : 0.f;
	AActor* Next = nullptr;
	AActor* LeftMost = nullptr;
	float NextAngle = 1000.f, LeftAngle = 1000.f;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* P = *It;
		if (P == Player || P == Current || P->IsHidden() || !P->ActorHasTag(EnemyTag) || FVector::Dist(P->GetActorLocation(), From) > 5000.f)
		{
			continue;
		}
		const float A = AngleOf(P) * Sign;
		if (A > Here && A < NextAngle) { NextAngle = A; Next = P; }
		if (A < LeftAngle) { LeftAngle = A; LeftMost = P; }
	}
	SetLock(Player, Next ? Next : LeftMost);
}

// Attack mode: the glow on Danny's hands shows only here, and attacks come out half as fast again.
void UDPCombatSubsystem::TickAttackMode(APawn* Player)
{
	const bool bFight = ReadBool(Player, TEXT("isFightModeActive?"));
	if (bFight != bWasFightMode || GFrameCounter % 30 == 0)
	{
		TArray<USceneComponent*> Parts;
		Player->GetComponents<USceneComponent>(Parts);
		for (USceneComponent* Part : Parts)
		{
			if (Part && Part->GetName().StartsWith(TEXT("NS_Attack"), ESearchCase::IgnoreCase)) { Part->SetVisibility(bFight, true); }
		}
	}
	if (bFight && !bWasFightMode)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, TEXT("AttackModeOn"), 1);
		}
	}
	bWasFightMode = bFight;

	// the thermos sits in Danny's hand whenever it is the picked power, in attack mode or not (so he can empty it at the portal)
	if (const FObjectProperty* TP = FindFProperty<FObjectProperty>(Player->GetClass(), TEXT("Thermos")))
	{
		if (USceneComponent* ThermosPart = Cast<USceneComponent>(TP->GetObjectPropertyValue_InContainer(Player)))
		{
			const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
			const bool bShow = !bNoAttackPower && GetOffensiveNumber(Player) == 6 && ReadBool(Player, TEXT("HasThermos")) && !(Missions && Missions->IsCutscenePlaying());
			if (ThermosPart->IsVisible() != bShow)
			{
				ThermosPart->SetVisibility(bShow, true);
			}
		}
	}

	const FBoolProperty* Attacking = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isAttacking?"));
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bNow = Attacking && Attacking->GetPropertyValue_InContainer(Player);
	if (bNow && !bWasAttacking)
	{
		AttackStart = Now;
		bShortened = false;
		const float Rate = CVarDPAttackModeRate.GetValueOnGameThread();
		ACharacter* Character = Cast<ACharacter>(Player);
		UAnimInstance* Anim = (bFight && Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
		if (Anim && Anim->GetCurrentActiveMontage() && Rate > 1.f)
		{
			Anim->Montage_SetPlayRate(Anim->GetCurrentActiveMontage(), Rate);
		}
	}
	else if (!bNow && bWasAttacking && !bShortened && !bFight)
	{
		UsualAttackTime = FMath::Clamp(Now - AttackStart, 0.15f, 3.f);      // how long an attack normally ties him up
	}
	else if (bNow && bFight && Attacking && UsualAttackTime > 0.f)
	{
		const float Rate = FMath::Max(CVarDPAttackModeRate.GetValueOnGameThread(), 1.f);
		if (Now - AttackStart >= UsualAttackTime / Rate)
		{
			Attacking->SetPropertyValue_InContainer(Player, false);       // free to attack again sooner
			bShortened = true;
		}
	}
}

void UDPCombatSubsystem::TickLunge(APawn* Player)
{
	const bool bAttacking = ReadBool(Player, TEXT("isAttacking?"));
	const bool bStarted = bAttacking && !bWasAttacking;
	bWasAttacking = bAttacking;
	ACharacter* Character = Cast<ACharacter>(Player);
	if (!bStarted || !Character)
	{
		return;
	}
	AActor* Target = ReadBool(Player, TEXT("isLockedOn?")) ? ReadLock(Player) : nullptr;
	if (!Target)
	{
		Target = UDPHomingSubsystem::PickTarget(Player, Player->GetActorLocation(), Player->GetActorForwardVector(), 70.f, 380.f);
	}
	if (!Target)
	{
		return;
	}
	FVector To = Target->GetActorLocation() - Player->GetActorLocation();
	const float Dist = To.Size();
	if (Dist < 150.f || Dist > 380.f)
	{
		return;
	}
	// a short step in, so a punch thrown from just out of reach still lands
	Character->LaunchCharacter(To.GetSafeNormal() * FMath::Min((Dist - 110.f) / 0.15f, 1100.f), true, Character->GetCharacterMovement()->IsFlying());
	if (!Player->bUseControllerRotationYaw)
	{
		Player->SetActorRotation(FRotator(0.f, To.Rotation().Yaw, 0.f));
	}
}

void UDPCombatSubsystem::TickBeamPose(APawn* Player)
{
	if (!ReadBool(Player, TEXT("BeamActive")) && !ReadBool(Player, TEXT("IceBeamActive")))
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(Player);
	UAnimInstance* Anim = (Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || Anim->IsAnyMontagePlaying())
	{
		return;       // his Blueprint's own start and loop are still running
	}
	if (!BeamPose)
	{
		BeamPose = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Characters/danny/DannyPhantom/Animations/BeamLoop.BeamLoop"));
	}
	if (BeamPose)
	{
		Anim->Montage_Play(BeamPose, 1.f);       // the loop ran out while the beam is still firing: hold the pose
	}
}

float UDPCombatSubsystem::LastDashTime = -100.f;

int32 UDPCombatSubsystem::GetDashLevel(const UObject* WorldContextObject)
{
	const int32 Forced = CVarDPDashLevel.GetValueOnGameThread();
	if (Forced > 0)
	{
		return FMath::Clamp(Forced, 1, 3);
	}
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UEcoWalletSubsystem* Wallet = (World && World->GetGameInstance()) ? World->GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>() : nullptr;
	return FMath::Clamp(1 + FMath::RoundToInt(Wallet ? Wallet->GetEffectTotal(TEXT("DashLevel")) : 0.f), 1, 3);
}

void UDPCombatSubsystem::TickEnemyTraceBlock(float DeltaTime)
{
	EnemyBlockClock -= DeltaTime;
	if (EnemyBlockClock > 0.f)
	{
		return;
	}
	EnemyBlockClock = 0.5f;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* C = *It;
		UCapsuleComponent* Capsule = C->GetCapsuleComponent();
		if (!Capsule || C == Player)
		{
			continue;
		}
		const bool bEnemy = (C->ActorHasTag(TEXT("Enemy")) || C->ActorHasTag(TEXT("Boss"))) && !C->IsHidden() && C->GetActorEnableCollision();
		const bool bMine = EnemyBlockers.Contains(Capsule);
		if (bEnemy && Capsule->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Block)
		{
			Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			EnemyBlockers.Add(Capsule);
			UE_LOG(LogDannyPhantom, Verbose, TEXT("%s can now be hit by beams"), *C->GetName());
		}
		else if (!bEnemy && bMine)
		{
			Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);     // hidden, cloaked or friendly again: beams pass
			EnemyBlockers.Remove(Capsule);
		}
	}
}

void UDPCombatSubsystem::Dodge()
{
	ACharacter* Character = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Character || DodgeCooldown > 0.f || !Character->GetCharacterMovement() || Character->GetCharacterMovement()->MovementMode == MOVE_None)
	{
		return;
	}
	FVector Dir = Character->GetLastMovementInputVector();
	if (Dir.IsNearlyZero())
	{
		Dir = -Character->GetActorForwardVector();
	}
	const bool bFlying = Character->GetCharacterMovement()->IsFlying();
	if (!bFlying) { Dir.Z = 0.f; }
	Dir = Dir.GetSafeNormal();
	const int32 Level = GetDashLevel(this);
	const float Scale = Level >= 3 ? CVarDPDashLevel3.GetValueOnGameThread() : (Level == 2 ? CVarDPDashLevel2.GetValueOnGameThread() : 1.f);
	Character->LaunchCharacter(Dir * (bFlying ? 2600.f : 1500.f) * Scale + FVector(0.f, 0.f, bFlying ? 0.f : 140.f), true, !bFlying);
	UDPPlayerGuardSubsystem::MakeSafe(this, 0.4f * FMath::Max(Scale, 1.f));        // safe for the whole (longer) dash
	Flash(Character, FLinearColor(0.3f, 0.9f, 1.f), 0.3f + 0.1f * (Level - 1));
	DodgeCooldown = Level >= 3 ? CVarDPDashCooldown3.GetValueOnGameThread() : 0.9f;
	LastDashTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogDannyPhantom, Log, TEXT("Dash (level %d)"), Level);
	UGameSoundLibrary::PlayGameSound(this, TEXT("DashWhoosh"), Character->GetActorLocation(), true);
	if (UNiagaraSystem* Trail = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Dash/NS_DashTrail.NS_DashTrail"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		// a burst of ghost light where he left from; bigger the higher the dash level
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Trail, Character->GetActorLocation(), Dir.Rotation(), FVector(0.8f + 0.2f * Level));
	}
}

void UDPCombatSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	DodgeCooldown = FMath::Max(0.f, DodgeCooldown - DeltaTime);
	SlotsAge += DeltaTime;
	TickEnemyTraceBlock(DeltaTime);
	TickIce(DeltaTime);

	// flashes and freezes run out
	for (int32 i = Flashes.Num() - 1; i >= 0; --i)
	{
		FFlash& F = Flashes[i];
		F.Time -= DeltaTime;
		if (F.Time <= 0.f || !F.Actor.IsValid())
		{
			for (int32 m = 0; m < F.Meshes.Num(); ++m)
			{
				UMeshComponent* Mesh = F.Meshes[m].Get();
				if (Mesh && Mesh->GetOverlayMaterial() == F.Ours[m].Get())
				{
					Mesh->SetOverlayMaterial(F.Before[m].Get());     // only if nobody else changed it meanwhile
				}
			}
			Flashes.RemoveAtSwap(i);
		}
	}
	for (int32 i = Freezes.Num() - 1; i >= 0; --i)
	{
		Freezes[i].Time -= DeltaTime;
		if (Freezes[i].Time <= 0.f)
		{
			if (AActor* A = Freezes[i].Actor.Get()) { A->CustomTimeDilation = 1.f; }
			Freezes.RemoveAtSwap(i);
		}
	}
	if (JoltTime > 0.f)
	{
		JoltTime -= DeltaTime;
		if (USpringArmComponent* A = Arm.Get())
		{
			if (JoltTime > 0.f)
			{
				const float Amp = 14.f * JoltStrength * (JoltTime / 0.22f);
				A->SocketOffset = ArmBase + FVector(0.f, FMath::FRandRange(-Amp, Amp), FMath::FRandRange(-Amp, Amp));
			}
			else
			{
				A->SocketOffset = ArmBase;
				JoltStrength = 0.f;
			}
		}
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	// the player being hit
	double Health = 0.0;
	if (UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Health))
	{
		if (PlayerHealth > 0.0 && Health < PlayerHealth - 0.5 && !UDPPlayerGuardSubsystem::IsPlayerHitSafe(this))
		{
			Flash(Player, FLinearColor(1.f, 0.1f, 0.05f), 0.18f);
			JoltCamera(1.f);
		}
		PlayerHealth = Health;
	}
	// enemies being hit
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* P = *It;
		if (P == Player || P->IsHidden() || !P->ActorHasTag(EnemyTag))
		{
			continue;
		}
		double H = 0.0;
		if (!UDPPowerLibrary::CallStat(P, TEXT("Stat Check"), HealthStat, 0.0, H))
		{
			continue;
		}
		FTracked& T = Enemies.FindOrAdd(P);
		if (T.Health < 0.0)
		{
			T.Health = H;
			T.Max = FMath::Max(H, 1.0);
			continue;
		}
		// The ghost Blueprint heals itself every frame once it has gone a few seconds without a hit (so the speed depends on the
		// frame rate, and a room of three could out-heal Danny's weaker powers). Hold that to a fair wait and a steady rate.
		const double Gain = H - T.Health;
		if (Gain > 0.001 && Gain < 60.0 && T.LastHit > -999.f && CVarDPGhostHealRate.GetValueOnGameThread() >= 0.f)
		{
			const float Since = GetWorld()->GetTimeSeconds() - T.LastHit;
			const double Allowed = Since < CVarDPGhostHealDelay.GetValueOnGameThread() ? 0.0 : static_cast<double>(CVarDPGhostHealRate.GetValueOnGameThread()) * DeltaTime;
			if (Gain > Allowed)
			{
				double Unused = 0.0;
				H = T.Health + Allowed;
				UDPPowerLibrary::CallStat(P, TEXT("Set Stat Value"), HealthStat, H, Unused);
			}
		}
		T.Max = FMath::Max(T.Max, H);
		if (H < T.Health - 0.01)
		{
			EnemyHit(P, Player, T.Health - H, T, H);
		}
		T.Health = H;
	}
	if (Enemies.Num() > 64)
	{
		for (auto It = Enemies.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid()) { It.RemoveCurrent(); }
		}
	}
	if (bUnlockAsked)
	{
		bUnlockAsked = false;
		if (ReadBool(Player, TEXT("isLockedOn?"))) { Unlock(); }
	}
	TickTargeting(Player);
	if (CVarDPLockCamera.GetValueOnGameThread() != 0 && ReadBool(Player, TEXT("isLockedOn?")))
	{
		const AActor* Locked = ReadLock(Player);
		APlayerController* PC = Cast<APlayerController>(Player->GetController());
		if (IsValid(Locked) && PC)
		{
			// the camera swings round a point above Danny; looking from that point at the target puts it dead centre
			const USpringArmComponent* Boom = Player->FindComponentByClass<USpringArmComponent>();
			const FVector Pivot = Boom ? Boom->GetComponentLocation() + Boom->TargetOffset : Player->GetPawnViewLocation();
			const FVector To = UDPPowerLibrary::GetAimPointOn(Locked) - Pivot;
			if (To.SizeSquared() > 2500.f) { PC->SetControlRotation(To.Rotation()); }
		}
	}
	TickPowerSlots(Player);
	TickShieldDrain(Player, DeltaTime);
	TickBeamPose(Player);
	TickAttackMode(Player);       // before the lunge: both look at whether an attack has just begun
	TickMelee(Player);
	TickLunge(Player);
	bWasLocked = ReadBool(Player, TEXT("isLockedOn?"));
	// while locked on, a flick of the right stick moves the lock that way
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		const float X = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
		if (FMath::Abs(X) < 0.3f) { bFlickArmed = true; }
		else if (bFlickArmed && FMath::Abs(X) > 0.75f && bWasLocked && !UDPPowerWheelSubsystem::IsBusy(this))
		{
			bFlickArmed = false;
			SwitchTarget(X > 0.f);
		}
	}
}

// =====================================================================================================================
// The balance table and the one damage call
// =====================================================================================================================

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Bosses/DPSkulkerBoss.h"
#include "DrawDebugHelpers.h"
#include "Engine/DataTable.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LatentActions.h"
#include "Bosses/DPLunchLadyBoss.h"
#include "Bosses/DPEmberBoss.h"
#include "Combat/DPHittable.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Core/DPStealthSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "World/DPTraffic.h"
#include "Reputation/DPReputationGlue.h"

static TAutoConsoleVariable<int32> CVarDPShowDamage(TEXT("DP.ShowDamage"), 0, TEXT("1: every hit shows as a floating number over the target, with the attack's name."));
static TAutoConsoleVariable<int32> CVarDPEnemyWarnings(TEXT("DP.EnemyWarnings"), 1, TEXT("1: enemies on foot glow before attacking and take turns. 0: they attack at once as before."));
static TAutoConsoleVariable<int32> CVarDPEnemyAttackers(TEXT("DP.EnemyAttackers"), 2, TEXT("How many enemies on foot may be attacking at the same moment."));
static TAutoConsoleVariable<int32> CVarDPMelee(TEXT("DP.Melee"), 1, TEXT("1: punches land hits and the third one is a finisher. 0: punches are animation only, as before."));

namespace
{
	UDataTable* AttackTable()
	{
		static TWeakObjectPtr<UDataTable> Table;
		if (!Table.IsValid())
		{
			Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Balance/DT_Attacks.DT_Attacks"));
		}
		return Table.Get();
	}

	bool ReadDouble(const UObject* Object, const TCHAR* Name, double& Out)
	{
		const FProperty* P = Object ? FindFProperty<FProperty>(Object->GetClass(), Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) { Out = D->GetPropertyValue_InContainer(Object); return true; }
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) { Out = F->GetPropertyValue_InContainer(Object); return true; }
		return false;
	}

	void CallNoParams(AActor* Actor, const TCHAR* Name)
	{
		if (UFunction* Fn = Actor ? Actor->FindFunction(Name) : nullptr)
		{
			if (Fn->NumParms == 0) { Actor->ProcessEvent(Fn, nullptr); }
		}
	}
}

bool UDPCombatSubsystem::FindAttack(FName AttackName, FDPAttackRow& OutRow)
{
	const UDataTable* Table = AttackTable();
	const FDPAttackRow* Row = (Table && !AttackName.IsNone()) ? Table->FindRow<FDPAttackRow>(AttackName, TEXT("DealAttack"), false) : nullptr;
	if (Row)
	{
		OutRow = *Row;
		return true;
	}
	return false;
}

// The Blueprints' own damage event ("DamagePawn(Enum)"), with one of its fixed sizes. Returns false if the target has none.
bool UDPCombatSubsystem::CallOldDamageEvent(AActor* Target, int32 Size)
{
	UFunction* Fn = Target ? Target->FindFunction(TEXT("DamagePawn(Enum)")) : nullptr;
	if (!Fn)
	{
		return false;
	}
	const FString SizeName = FString::Printf(TEXT("NewEnumerator%d"), Size);
	uint8* Buffer = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Fn->ParmsSize, 1)));
	FMemory::Memzero(Buffer, Fn->ParmsSize);
	for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		It->InitializeValue_InContainer(Buffer);
		if (const FByteProperty* B = CastField<FByteProperty>(*It))
		{
			const int64 Value = B->Enum ? B->Enum->GetValueByNameString(SizeName) : Size;
			B->SetPropertyValue_InContainer(Buffer, static_cast<uint8>(Value == INDEX_NONE ? Size : Value));
		}
		else if (const FEnumProperty* E = CastField<FEnumProperty>(*It))
		{
			const int64 Value = E->GetEnum() ? E->GetEnum()->GetValueByNameString(SizeName) : Size;
			E->GetUnderlyingProperty()->SetIntPropertyValue(It->ContainerPtrToValuePtr<void>(Buffer), Value == INDEX_NONE ? static_cast<int64>(Size) : Value);
		}
	}
	Target->ProcessEvent(Fn, Buffer);
	for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->DestroyValue_InContainer(Buffer); }
	return true;
}

void UDPCombatSubsystem::ShowDamageNumber(const AActor* Target, float Amount, const FString& Label, bool bOnPlayer)
{
	// every landed hit on an enemy also sounds: the hit itself (beam sizzle, ecto splash) and the ghost's cry, a few a second at most
	if (Target && !bOnPlayer && Amount > 0.f)
	{
		static double LastCry = 0.0;
		const double Now = FPlatformTime::Seconds();
		const FName Hit = Label.Contains(TEXT("Beam")) ? FName(TEXT("BeamHit")) : (Label.Contains(TEXT("Orb")) || Label.Contains(TEXT("Ball"))) ? FName(TEXT("EctoBlastHit")) : NAME_None;
		if (!Hit.IsNone()) { UGameSoundLibrary::PlayGameSound(this, Hit, Target->GetActorLocation(), true); }
		if (Now - LastCry > 0.3 && Target->ActorHasTag(TEXT("Enemy")) && !IsBossActor(Target))      // (bosses have their own voices)
		{
			LastCry = Now;
			UGameSoundLibrary::PlayGameSound(this, FName(*FString::Printf(TEXT("GhostHurt%d"), FMath::RandRange(1, 2))), Target->GetActorLocation(), true);
		}
	}
#if ENABLE_DRAW_DEBUG
	if (Target && CVarDPShowDamage.GetValueOnGameThread() != 0 && GetWorld())
	{
		const FVector At = Target->GetActorLocation() + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), Target->GetSimpleCollisionHalfHeight() + 40.f);
		const FString Text = Label.IsEmpty() ? FString::Printf(TEXT("%.0f"), Amount) : FString::Printf(TEXT("%.0f  %s"), Amount, *Label);
		DrawDebugString(GetWorld(), At, Text, nullptr, bOnPlayer ? FColor(255, 70, 50) : FColor(255, 235, 90), 1.3f, true, 1.5f);
	}
#endif
}

// Danny being hurt: the Blueprint's own chain still redraws his bar and checks for defeat.
bool UDPCombatSubsystem::HurtPlayer(APawn* Player, const FDPAttackRow& Row, FName Name, bool bUnblockable)
{
	if (!bUnblockable && (UDPPlayerGuardSubsystem::IsPlayerHitSafe(Player) || ReadBool(Player, TEXT("isBlocking?"))))
	{
		if (ReadBool(Player, TEXT("isBlocking?"))) { UGameSoundLibrary::PlayGameSound(this, TEXT("ShieldBlock"), Player->GetActorLocation(), true); }
		return false;       // inside the safe moment after a hit, or the shield took it (the Blueprint's own rule)
	}
	if (Row.Damage <= 0.f)
	{
		return true;
	}
	double Health = 0.0, Max = 100.0, Unused = 0.0;
	if (!UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Health))
	{
		return false;
	}
	// the Blueprint starts its "begin healing in 8 seconds" clock again on every hit: do the same
	if (Player->FindFunction(TEXT("Start Healing")))
	{
		FTimerDynamicDelegate Heal;
		Heal.BindUFunction(Player, TEXT("Start Healing"));
		UKismetSystemLibrary::K2_SetTimerDelegate(Heal, 8.f, false);
	}
	const float Taken = UDPArmourComponent::IsWearing(Player) ? Row.Damage * 0.5f : Row.Damage;      // the armour takes half
	const double Final = FMath::Max(Health - Taken, 0.0);
	double Amp = 0.0;
	UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), TEXT("NewEnumerator1"), 0.0, Max);
	if (Player->FindFunction(TEXT("Damage Minor")) && ReadDouble(Player, TEXT("DamageAmplifier"), Amp))
	{
		// its small-hit event takes (max health x its small-hit share) and then redraws the bar and checks for defeat:
		// leave exactly that much extra on so the health lands on our number
		UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, Final + Max * Amp, Unused);
		CallNoParams(Player, TEXT("Damage Minor"));
	}
	else
	{
		UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), HealthStat, Final, Unused);
		CallNoParams(Player, TEXT("HealthCheck"));
	}
	ShowDamageNumber(Player, Row.Damage, Name.ToString(), true);
	UGameSoundLibrary::PlayGameSound(this, *FString::Printf(TEXT("PlayerHurt%d"), FMath::RandRange(1, 3)), Player->GetActorLocation(), true);
	return true;
}

bool UDPCombatSubsystem::DealAttack(const UObject* WorldContextObject, AActor* Target, FName AttackName, AActor* Causer)
{
	UDPCombatSubsystem* Combat = Get(WorldContextObject ? WorldContextObject : Target);
	if (!IsValid(Target) || !Combat)
	{
		return false;
	}
	FName Name = AttackName;
	if (Causer)
	{
		for (const FName& Tag : Causer->Tags)
		{
			const FString T = Tag.ToString();
			if (T.StartsWith(TEXT("Attack:"))) { Name = FName(*T.RightChop(7)); break; }
		}
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(Target, 0);
	const bool bPlayer = Target == Player;
	FDPAttackRow Row;
	bool bFound = false;
	if (bPlayer)
	{
		// the same projectile can be Danny's or a ghost's: "Name_Enemy" is the row for when it hits Danny
		const FName EnemyName(*(Name.ToString() + TEXT("_Enemy")));
		if (FindAttack(EnemyName, Row)) { Name = EnemyName; bFound = true; }
	}
	if (!bFound) { bFound = FindAttack(Name, Row); }
	if (CVarDPLogHits.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Hit: %s on %s (%s)"), *Name.ToString(), *Target->GetName(),
			bPlayer ? TEXT("the player") : Cast<ADPSkulkerBoss>(Target) ? TEXT("Skulker's own health") : Cast<ADPLunchLadyBoss>(Target) ? TEXT("Lunch Lady's own health")
			: Target->FindFunction(TEXT("DamagePawn(Enum)")) ? TEXT("its Blueprint's damage event") : TEXT("NOTHING TAKES IT"));
	}
	if (!bFound)
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("No row '%s' in the balance table: dealt as an old small hit"), *Name.ToString());
		Row = FDPAttackRow();
		Row.Damage = bPlayer ? 6.f : 20.f;
	}
	if (bPlayer)
	{
		return Combat->HurtPlayer(Player, Row, Name);
	}
	// deliberately protected right now (Technus behind his screens, a boss between phases): show it, do nothing
	if (Target->ActorHasTag(TEXT("Immune")))
	{
		Combat->ShowImmune(Target);
		return false;
	}
	// the Ice Beam freezes; a solid hit on a frozen enemy shatters the ice for double damage
	if (Name == TEXT("IceBeam") && !(Cast<IDPHittable>(Target) && !Target->IsA<ACharacter>()))      // (not things like the rift)
	{
		Combat->AddIce(Target);
	}
	else if (IsFrozen(Target) && (Name.ToString().StartsWith(TEXT("Punch")) || Name == TEXT("EctoOrb") || Name == TEXT("FingerBlast")))
	{
		Row.Damage *= 2.f;
		Combat->EndIce(Target, Combat->Ice.FindChecked(Target), true);
	}
	// newer enemies keep their own health and only need this one entry point
	if (IDPHittable* Hittable = Cast<IDPHittable>(Target))
	{
		const bool bTook = Hittable->TakePlayerHit(Row.Damage, Name, Causer);
		if (bTook) { Combat->ShowDamageNumber(Target, Row.Damage, Name.ToString(), false); }
		else { Combat->ShowImmune(Target); }
		return bTook;
	}
	// a boss that keeps its own health: scaled against the ecto orb, which is what its fight was tuned with
	if (ADPSkulkerBoss* Skulker = Cast<ADPSkulkerBoss>(Target))
	{
		FDPAttackRow Orb;
		const float Reference = (FindAttack(TEXT("EctoOrb"), Orb) && Orb.Damage > 0.f) ? Orb.Damage : 20.f;
		Skulker->ReceiveScaledHit(Row.Damage / Reference);
		Combat->ShowDamageNumber(Target, Row.Damage, Name.ToString(), false);
		return true;
	}
	if (ADPLunchLadyBoss* Lady = Cast<ADPLunchLadyBoss>(Target))
	{
		FDPAttackRow Orb;
		const float Reference = (FindAttack(TEXT("EctoOrb"), Orb) && Orb.Damage > 0.f) ? Orb.Damage : 20.f;
		Lady->ReceiveScaledHit(Row.Damage / Reference);
		Combat->ShowDamageNumber(Target, Row.Damage, Name.ToString(), false);
		return true;
	}
	if (ADPTrafficCar* Car = Cast<ADPTrafficCar>(Target))
	{
		Car->TakeHit(Row.Damage, Car->GetActorLocation());
		return true;
	}
	double Health = 0.0, Unused = 0.0;
	const bool bHasOld = Target->FindFunction(TEXT("DamagePawn(Enum)")) != nullptr;
	if (bHasOld && UDPPowerLibrary::CallStat(Target, TEXT("Stat Check"), HealthStat, 0.0, Health))
	{
		// A ghost on the stat system. Its Blueprint reacts to being hit (ice, freeze, hurt flag) and takes a fixed amount:
		// let it react with health to spare, then put the health exactly where the table says and let it redraw its bar
		// and check for defeat (its smallest size takes 5, so leave 5 on for that second pass).
		UDPPowerLibrary::CallStat(Target, TEXT("Set Stat Value"), HealthStat, Health + 100000.0, Unused);
		CallOldDamageEvent(Target, FMath::Clamp(Row.Effect, 0, 3));
		if (!IsValid(Target))
		{
			return true;
		}
		double Final = FMath::Max(Health - Row.Damage, 0.0);
		const bool bBossTarget = Target->ActorHasTag(BossTag);
		if (bBossTarget && Final < 1.0)
		{
			Final = 1.0;       // a named ghost is never killed outright: it waits, beaten, for the thermos
		}
		// size 0 takes 20 and then checks for defeat (death animation and destroy) or redraws the bar; size 7 never checks
		UDPPowerLibrary::CallStat(Target, TEXT("Set Stat Value"), HealthStat, Final + 20.0, Unused);
		const FString TargetName = Target->GetName();
		const FVector TargetAt = Target->GetActorLocation();
		CallOldDamageEvent(Target, 0);
		if (Final <= 0.0)
		{
			UE_LOG(LogDannyPhantom, Log, TEXT("%s defeated (%s)"), *TargetName, IsValid(Target) && !Target->IsActorBeingDestroyed() ? TEXT("its Blueprint did not remove it") : TEXT("removed"));
			UDPReputationGlue::Fire(Combat, TEXT("GhostDefeated"), TargetAt);
			if (UDPReputationGlue::AnyoneNear(Combat, TargetAt, 1500.f))
			{
				UDPReputationGlue::Fire(Combat, TEXT("PersonProtected"), TargetAt);       // and there were people about it could have hurt
			}
		}
		Combat->ShowDamageNumber(Target, Row.Damage, Name.ToString(), false);
		if (IsValid(Target) && Row.Shove > 1.01f && Player)
		{
			if (ACharacter* Character = Cast<ACharacter>(Target))
			{
				FVector Away = Target->GetActorLocation() - Player->GetActorLocation();
				Away.Z = 0.f;
				Character->LaunchCharacter(Away.GetSafeNormal() * 520.f * Row.Shove + FVector(0.f, 0.f, 140.f), true, true);
			}
		}
		return true;
	}
	// anything else that listens to the old event (Ember, loudspeakers, targets): one hit, as before. A beam deals a
	// small amount many times a second, so its ticks add up and count as a hit each time they reach an Ecto Ball's worth.
	if (bHasOld)
	{
		int32 Hits = 1;
		if (Name.ToString().Contains(TEXT("Beam")))
		{
			FDPAttackRow Orb;
			const float Reference = (FindAttack(TEXT("EctoOrb"), Orb) && Orb.Damage > 0.f) ? Orb.Damage : 20.f;
			float& Credit = Combat->HitCredit.FindOrAdd(Target);
			Credit += Row.Damage / Reference;
			Hits = FMath::FloorToInt(Credit);
			Credit -= Hits;
		}
		for (int32 i = 0; i < Hits && IsValid(Target); ++i)
		{
			CallOldDamageEvent(Target, FMath::Clamp(Row.Effect, 0, 3));
		}
		Combat->ShowDamageNumber(Target, Row.Damage, Name.ToString(), false);
		return true;
	}
	return false;
}

void UDPCombatSubsystem::ShowImmune(AActor* Target)
{
	if (!IsValid(Target) || !GetWorld())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	float& Last = ImmuneShownAt.FindOrAdd(Target);
	if (Now - Last < 0.35f)
	{
		return;
	}
	Last = Now;
	Flash(Target, FLinearColor(0.45f, 0.5f, 0.6f), 0.12f);
	UGameSoundLibrary::PlayGameSound(this, TEXT("NoEffect"), Target->GetActorLocation(), true);
	ShowDamageNumber(Target, 0.f, TEXT("no effect"), false);
}

bool UDPCombatSubsystem::IsBossActor(const AActor* Actor)
{
	if (!Actor)
	{
		return false;
	}
	if (const IDPHittable* Hittable = Cast<IDPHittable>(Actor))
	{
		return Hittable->IsBossForHits();
	}
	return Actor->ActorHasTag(TEXT("Boss")) || Actor->IsA<ADPSkulkerBoss>() || Actor->IsA<ADPLunchLadyBoss>() || Actor->IsA<ADPEmberBoss>();
}

bool UDPCombatSubsystem::HurtPlayerUnblockable(const UObject* WorldContextObject, FName AttackName)
{
	UDPCombatSubsystem* Combat = Get(WorldContextObject);
	APawn* Player = Combat ? UGameplayStatics::GetPlayerPawn(Combat, 0) : nullptr;
	FDPAttackRow Row;
	if (!Player || !FindAttack(AttackName, Row))
	{
		return false;
	}
	return Combat->HurtPlayer(Player, Row, AttackName, true);
}

void UDPCombatSubsystem::StripPlayerPowers(const UObject* WorldContextObject)
{
	UDPCombatSubsystem* Combat = Get(WorldContextObject);
	APawn* Player = Combat ? UGameplayStatics::GetPlayerPawn(Combat, 0) : nullptr;
	if (!Player)
	{
		return;
	}
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Player);
	if (Progress) { Progress->SetScriptedOverride(true); }        // (his toggles check the power rules; these are forced)
	if (ReadBool(Player, TEXT("isBlocking?"))) { CallNoParams(Player, TEXT("Destroy Shield")); }
	if (ReadBool(Player, TEXT("isIntangible?"))) { CallNoParams(Player, TEXT("Activate Intangibility")); }     // a toggle: switches it off
	if (Progress) { Progress->SetScriptedOverride(false); }
	if (UDPStealthSubsystem* Stealth = UDPStealthSubsystem::Get(Player)) { Stealth->ForceVisible(0.f); }
	if (ReadBool(Player, TEXT("GoneGhost?")))
	{
		if (Progress) { Progress->SetScriptedOverride(true); }
		CallNoParams(Player, TEXT("GoGhost"));                  // also a toggle: back to Danny Fenton
		if (Progress) { Progress->SetScriptedOverride(false); }
	}
	UDPPlayerGuardSubsystem::MakeSafe(Player, 1.f);              // nothing else lands while he changes back
	UE_LOG(LogDannyPhantom, Log, TEXT("Danny's powers were knocked out of him"));
}

bool UDPCombatSubsystem::IsFrozen(const AActor* Actor)
{
	const UDPCombatSubsystem* Combat = Actor ? Get(Actor) : nullptr;
	const FIce* S = Combat ? Combat->Ice.Find(Actor) : nullptr;
	return S && S->FrozenLeft > 0.f;
}

void UDPCombatSubsystem::AddIce(AActor* Target)
{
	if (!IsValid(Target) || !GetWorld())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	FIce& S = Ice.FindOrAdd(Target);
	if (S.FrozenLeft > 0.f || S.SlowLeft > 0.f)
	{
		S.LastHit = Now;
		return;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Target);
	const int32 Level = FMath::Clamp(Progress ? Progress->GetPowerLevel(EDPPower::IceBeam) : 1, 1, 3);
	static const float FillSeconds[3] = { 1.5f, 1.1f, 0.8f };
	S.Meter += FMath::Clamp(Now - S.LastHit, 0.05f, 0.3f) / FillSeconds[Level - 1];
	S.LastHit = Now;
	if (S.Meter < 1.f)
	{
		return;
	}
	S.Meter = 0.f;
	if (IsBossActor(Target))
	{
		S.SlowLeft = 2.f;                                    // a boss is only slowed: its fight cannot be skipped
		Target->CustomTimeDilation = 0.5f;
		Flash(Target, FLinearColor(0.55f, 0.85f, 1.f), 2.f);
		UGameSoundLibrary::PlayGameSound(this, TEXT("IceSlow"), Target->GetActorLocation(), true);
		return;
	}
	FreezeSolid(Target, S);
}

void UDPCombatSubsystem::FreezeSolid(AActor* Target, FIce& S)
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Target);
	const int32 Level = FMath::Clamp(Progress ? Progress->GetPowerLevel(EDPPower::IceBeam) : 1, 1, 3);
	static const float FrozenFor[3] = { 4.f, 5.f, 6.f };
	S.FrozenLeft = FrozenFor[Level - 1];
	Target->CustomTimeDilation = 0.001f;
	Target->Tags.AddUnique(TEXT("Frozen"));
	if (APawn* Pawn = Cast<APawn>(Target))
	{
		if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
		{
			AI->StopMovement();
			if (UBrainComponent* Brain = AI->GetBrainComponent()) { Brain->PauseLogic(TEXT("Frozen")); }
		}
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FX/Ice/SM_IceBlock.SM_IceBlock"));
	if (Mesh && Target->GetRootComponent())
	{
		UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(Target, NAME_None, RF_Transient);
		Block->SetStaticMesh(Mesh);
		Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Block->SetCastShadow(false);
		Block->SetupAttachment(Target->GetRootComponent());
		Block->RegisterComponent();
		FVector Origin, Extent;
		Target->GetActorBounds(true, Origin, Extent);
		Block->SetWorldLocation(Origin);
		Block->SetWorldRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
		Block->SetWorldScale3D(FVector(FMath::Max(Extent.X, Extent.Y) * 2.4f / 100.f, FMath::Max(Extent.X, Extent.Y) * 2.4f / 100.f, Extent.Z * 2.3f / 100.f).ComponentMax(FVector(0.6f)));
		S.Block = Block;
		S.BlockMat = Block->CreateAndSetMaterialInstanceDynamic(0);
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("IceFreeze"), Target->GetActorLocation(), true);
	UE_LOG(LogDannyPhantom, Log, TEXT("%s frozen solid for %.0f s"), *Target->GetName(), S.FrozenLeft);
}

void UDPCombatSubsystem::EndIce(AActor* Target, FIce& S, bool bShatter)
{
	const FVector At = S.Block.IsValid() ? S.Block->GetComponentLocation() : (Target ? Target->GetActorLocation() : FVector::ZeroVector);
	if (S.Block.IsValid()) { S.Block->DestroyComponent(); }
	S.Block = nullptr;
	S.BlockMat = nullptr;
	S.FrozenLeft = 0.f;
	S.Meter = 0.f;
	if (IsValid(Target))
	{
		Target->CustomTimeDilation = 1.f;
		Target->Tags.Remove(TEXT("Frozen"));
		if (APawn* Pawn = Cast<APawn>(Target))
		{
			if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
			{
				if (UBrainComponent* Brain = AI->GetBrainComponent()) { Brain->ResumeLogic(TEXT("Frozen")); }
			}
		}
	}
	if (bShatter)
	{
		if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Layered/NS_IceShatter.NS_IceShatter")))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, At);
		}
		UGameSoundLibrary::PlayGameSound(this, TEXT("IceShatter"), At, true);
		JoltCamera(0.5f);
	}
	else
	{
		UGameSoundLibrary::PlayGameSound(this, TEXT("IceThaw"), At, true);
	}
}

void UDPCombatSubsystem::TickIce(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (auto It = Ice.CreateIterator(); It; ++It)
	{
		AActor* A = It.Key().Get();
		FIce& S = It.Value();
		if (!A)
		{
			if (S.Block.IsValid()) { S.Block->DestroyComponent(); }
			It.RemoveCurrent();
			continue;
		}
		if (S.FrozenLeft > 0.f)
		{
			S.FrozenLeft -= DeltaTime;
			A->CustomTimeDilation = 0.001f;               // stays frozen even if a punch's short freeze put time back
			if (UMaterialInstanceDynamic* M = S.BlockMat.Get())
			{
				// the last second it cracks and flickers before it breaks
				M->SetScalarParameterValue(TEXT("Fade"), S.FrozenLeft < 1.f ? 0.55f + 0.45f * FMath::Abs(FMath::Sin(S.FrozenLeft * 18.f)) : 1.f);
			}
			if (S.FrozenLeft <= 0.f)
			{
				EndIce(A, S, false);
				It.RemoveCurrent();
			}
			continue;
		}
		if (S.SlowLeft > 0.f)
		{
			S.SlowLeft -= DeltaTime;
			if (S.SlowLeft <= 0.f)
			{
				A->CustomTimeDilation = 1.f;
				It.RemoveCurrent();
			}
			continue;
		}
		if (Now - S.LastHit > 0.6f)
		{
			S.Meter -= DeltaTime;                         // the beam moved off it: the frost melts away
			if (S.Meter <= 0.f) { It.RemoveCurrent(); }
		}
	}
}

void UDPCombatSubsystem::GhostlyWail(AActor* Danny)
{
	UWorld* World = Danny ? Danny->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const float Reach = 850.f;       // the same reach as the wail's own ring in his Blueprint
	TArray<AActor*> Caught;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (A != Danny && !A->IsHidden() && A->ActorHasTag(TEXT("Enemy")) && FVector::Dist(A->GetActorLocation(), Danny->GetActorLocation()) <= Reach + A->GetSimpleCollisionRadius())
		{
			Caught.Add(A);
		}
	}
	for (AActor* A : Caught)
	{
		if (IsValid(A))
		{
			DealAttack(Danny, A, IsBossActor(A) ? FName(TEXT("WailBoss")) : FName(TEXT("Wail")), Danny);
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Ghostly Wail: %d enemies caught"), Caught.Num());
}

// =====================================================================================================================
// Punches: one, two, finisher
// =====================================================================================================================

void UDPCombatSubsystem::StartPunch(APawn* Player, int32 Step, float HitDelay)
{
	if (Player) { UGameSoundLibrary::PlayGameSound(this, *FString::Printf(TEXT("PunchSwing%d"), FMath::Clamp(Step, 1, 3)), Player->GetActorLocation(), true); }
	const float Now = GetWorld()->GetTimeSeconds();
	ComboStep = Step;
	PendingPunchStep = Step;
	LastPunchStart = Now;
	PunchHitAt = Now + HitDelay;
}

void UDPCombatSubsystem::NotifyPunch(AActor* Puncher)
{
	UDPCombatSubsystem* Combat = Get(Puncher);
	ACharacter* Character = Cast<ACharacter>(Puncher);
	if (!Combat || !Character || CVarDPMelee.GetValueOnGameThread() == 0 || ReadBool(Puncher, TEXT("GoneGhost?")))
	{
		return;       // ghost Danny's punches are played by his Blueprint and picked up in TickMelee
	}
	const float Now = Combat->GetWorld()->GetTimeSeconds();
	if (Now - Combat->LastPunchStart < 0.38f)
	{
		return;       // one swing at a time
	}
	const bool bChain = Now - Combat->LastPunchStart < 1.25f;
	const int32 Step = (bChain && Combat->ComboStep == 1) ? 2 : (bChain && Combat->ComboStep == 2) ? 3 : 1;
	// human Danny has two punch animations and no finisher yet: the third hit replays the first, slower
	static const TCHAR* Paths[2] = { TEXT("/Game/Characters/danny/DannyFenton/Animations/Punching.Punching"), TEXT("/Game/Characters/danny/DannyFenton/Animations/Punching__1_.Punching__1_") };
	UAnimSequenceBase* Swing = LoadObject<UAnimSequenceBase>(nullptr, Paths[Step == 2 ? 1 : 0]);
	UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (Swing && Anim)
	{
		Anim->PlaySlotAnimationAsDynamicMontage(Swing, TEXT("DefaultSlot"), 0.08f, 0.15f, Step == 3 ? 1.1f : 1.6f);
	}
	Combat->StartPunch(Character, Step, Step == 3 ? 0.36f : 0.22f);
}

void UDPCombatSubsystem::TickMelee(APawn* Player)
{
	if (CVarDPMelee.GetValueOnGameThread() == 0)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	ACharacter* Character = Cast<ACharacter>(Player);
	UAnimInstance* Anim = (Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	const FString Name = Montage ? Montage->GetName() : FString();
	// ghost Danny: his Blueprint plays Punching_Montage then Punching2_Montage in turn
	const int32 Which = !Name.StartsWith(TEXT("Punching")) ? 0 : Name.Contains(TEXT("Punching2")) ? 2 : 1;
	if (Which != 0 && ReadBool(Player, TEXT("GoneGhost?")))
	{
		const float Position = Anim->Montage_GetPosition(Montage);
		const bool bNewSwing = Montage != LastPunchMontage.Get() || Position < LastPunchPosition - 0.05f;
		LastPunchMontage = Montage;
		LastPunchPosition = Position;
		if (bNewSwing)
		{
			// a first punch thrown straight after the second is the finisher: the same swing, slower and heavier
			const bool bFinisher = Which == 1 && ComboStep == 2 && Now - LastPunchStart < 1.4f;
			if (bFinisher)
			{
				Anim->Montage_SetPlayRate(Montage, 0.75f);
			}
			StartPunch(Player, bFinisher ? 3 : Which, bFinisher ? 0.36f : 0.2f);
		}
	}
	else if (Which == 0)
	{
		LastPunchMontage = nullptr;
		LastPunchPosition = 0.f;
	}
	if (PunchHitAt > 0.f && Now >= PunchHitAt)
	{
		PunchHitAt = -1.f;
		LandPunch(Player);
	}
	if (ComboStep != 0 && Now - LastPunchStart > 1.6f)
	{
		ComboStep = 0;       // too slow: the count starts again
	}
}

void UDPCombatSubsystem::LandPunch(APawn* Player)
{
	const int32 Step = FMath::Clamp(PendingPunchStep, 1, 3);
	const FVector From = Player->GetActorLocation();
	const FVector Forward = Player->GetActorForwardVector();
	const float Reach = Step == 3 ? 230.f : 190.f;
	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (A == Player || A->IsHidden() || !A->ActorHasTag(EnemyTag))
		{
			continue;
		}
		const FVector To = A->GetActorLocation() - From;
		const float Dist = To.Size() - A->GetSimpleCollisionRadius();
		if (Dist > Reach || FVector::DotProduct(To.GetSafeNormal(), Forward) < 0.35f)
		{
			continue;       // out of reach, or not in front
		}
		if (Dist < BestScore) { BestScore = Dist; Best = A; }
	}
	if (!Best)
	{
		return;
	}
	static const FName Rows[3] = { TEXT("Punch1"), TEXT("Punch2"), TEXT("Punch3") };
	DealAttack(Player, Best, UDPArmourComponent::IsWearing(Player) ? FName(TEXT("SuitPunch")) : ReadBool(Player, TEXT("GoneGhost?")) ? Rows[Step - 1] : FName(TEXT("FentonPunch")), Player);     // human Danny hits much softer; the armour much harder
	if (IsValid(Best)) { UGameSoundLibrary::PlayGameSound(this, *FString::Printf(TEXT("PunchHit%d"), Step), Best->GetActorLocation(), true); }
	JoltCamera(Step == 3 ? 0.8f : 0.3f);
	if (Step == 3 && IsValid(Best))
	{
		// the finisher lands with a longer freeze
		Best->CustomTimeDilation = 0.05f;
		FFreeze& Z = Freezes.AddDefaulted_GetRef();
		Z.Actor = Best;
		Z.Time = 0.12f;
		Flash(Best, FLinearColor(1.f, 1.f, 1.f), 0.2f);
	}
}

// =====================================================================================================================
// Enemies on foot: a glow before the attack, and taking turns
// =====================================================================================================================

bool UDPCombatSubsystem::RequestAttackTurn(const AActor* Attacker)
{
	if (IsFrozen(Attacker))
	{
		return false;
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	AttackTurns.RemoveAll([Now](float T) { return Now - T > 1.2f; });
	if (AttackTurns.Num() >= FMath::Max(CVarDPEnemyAttackers.GetValueOnGameThread(), 1))
	{
		return false;
	}
	AttackTurns.Add(Now);
	return true;
}

class FDPWindupAction : public FPendingLatentAction
{
public:
	TWeakObjectPtr<AActor> Attacker;
	float Windup = 0.4f;
	float Waited = 0.f;
	float Left = 0.f;
	bool bGranted = false;
	FName ExecutionFunction;
	int32 OutputLink = 0;
	FWeakObjectPtr CallbackTarget;

	FDPWindupAction(AActor* InAttacker, float InWindup, const FLatentActionInfo& Info)
		: Attacker(InAttacker), Windup(InWindup), ExecutionFunction(Info.ExecutionFunction), OutputLink(Info.Linkage), CallbackTarget(Info.CallbackTarget)
	{
	}

	virtual void UpdateOperation(FLatentResponse& Response) override
	{
		AActor* A = Attacker.Get();
		UDPCombatSubsystem* Combat = A ? UDPCombatSubsystem::Get(A) : nullptr;
		if (!A || !Combat)
		{
			Response.DoneIf(true);       // the attacker is gone: nothing carries on
			return;
		}
		if (!bGranted)
		{
			Waited += Response.ElapsedTime();
			// wait for a turn, but never hold an enemy up for long (its own behaviour is waiting on this attack)
			if (Combat->RequestAttackTurn(A) || Waited > 1.5f)
			{
				bGranted = true;
				Left = Windup;
				Combat->Flash(A, FLinearColor(1.f, 0.45f, 0.05f), Windup);
			}
			return;
		}
		Left -= Response.ElapsedTime();
		Response.FinishAndTriggerIf(Left <= 0.f, ExecutionFunction, OutputLink, CallbackTarget);
	}
};

void UDPCombatSubsystem::AttackWindup(const UObject* WorldContextObject, AActor* Attacker, FLatentActionInfo LatentInfo, float Seconds)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return;
	}
	FLatentActionManager& Latent = World->GetLatentActionManager();
	if (Latent.FindExistingAction<FDPWindupAction>(LatentInfo.CallbackTarget, LatentInfo.UUID) == nullptr)
	{
		const float Windup = CVarDPEnemyWarnings.GetValueOnGameThread() != 0 ? FMath::Max(Seconds, 0.f) : 0.f;
		FDPWindupAction* Action = new FDPWindupAction(Attacker, Windup, LatentInfo);
		if (CVarDPEnemyWarnings.GetValueOnGameThread() == 0) { Action->bGranted = true; }
		Latent.AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, Action);
	}
}
