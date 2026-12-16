#include "Core/DPPowerLibrary.h"
#include "Combat/DPCombatSubsystem.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"

#include "Core/DPProgressSubsystem.h"
#include "Core/DPThermosSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/UnrealType.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

static TAutoConsoleVariable<int32> CVarDPPowerLocks(
	TEXT("DP.PowerLocks"), 1,
	TEXT("1 (default) = powers must be unlocked through progress before they work. 0 = every power works (for testing)."),
	ECVF_Default);

EDPPower UDPPowerLibrary::PowerFromPowerListName(const FString& PowerListName)
{
	static const TMap<FString, EDPPower> Map = {
		{ TEXT("EctoBall"), EDPPower::EctoBall },
		{ TEXT("EctoBeam"), EDPPower::EctoBeam },
		{ TEXT("IceBeam"), EDPPower::IceBeam },
		{ TEXT("IceSpikes"), EDPPower::IceSpikes },
		{ TEXT("GhostlyWhale"), EDPPower::GhostlyWail },
		{ TEXT("GhostlyWail"), EDPPower::GhostlyWail },
		{ TEXT("FingerGun"), EDPPower::FingerZap },
		{ TEXT("FingerZap"), EDPPower::FingerZap },
		{ TEXT("Thermos"), EDPPower::Thermos },
		{ TEXT("Invis"), EDPPower::Invisibility },
		{ TEXT("Invisibility"), EDPPower::Invisibility },
		{ TEXT("Intangibility"), EDPPower::Intangibility },
		{ TEXT("Shield"), EDPPower::EctoShield },
		{ TEXT("GoingGhost"), EDPPower::GoingGhost },
		{ TEXT("Flight"), EDPPower::Flight },
		{ TEXT("EctoTeleport"), EDPPower::EctoTeleport },
	};
	const EDPPower* Found = Map.Find(PowerListName.TrimStartAndEnd());
	return Found ? *Found : EDPPower::None;
}

bool UDPPowerLibrary::CanUseDPPower(const UObject* WorldContextObject, EDPPower Power)
{
	if (Power == EDPPower::None)
	{
		return true;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(WorldContextObject);
	if (CVarDPPowerLocks.GetValueOnGameThread() == 0)
	{
		return !(Progress && Progress->IsPowerCoolingDown(Power));
	}
	return Progress && Progress->CanUsePower(Power);
}

bool UDPPowerLibrary::CanUsePowerByName(const UObject* WorldContextObject, const FString& PowerListName)
{
	const EDPPower Power = PowerFromPowerListName(PowerListName);
	if (!CanUseDPPower(WorldContextObject, Power))
	{
		return false;
	}
	if (UDPCombatSubsystem::HasNoAttackPower() && Power != EDPPower::None && Power != EDPPower::GoingGhost && Power != EDPPower::Flight
		&& Power != EDPPower::Invisibility && Power != EDPPower::Intangibility && Power != EDPPower::EctoShield)
	{
		return false;       // the attack wheel was closed with nothing picked
	}
	if (Power == EDPPower::Thermos)
	{
		// a full thermos will not fire (taking it out of his pocket is still allowed)
		if (UDPThermosSubsystem* Thermos = UDPThermosSubsystem::Get(WorldContextObject))
		{
			return Thermos->AllowUse(WorldContextObject);
		}
	}
	return true;
}

int32 UDPPowerLibrary::GetPowerLevelByName(const UObject* WorldContextObject, const FString& PowerListName)
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(WorldContextObject);
	return Progress ? Progress->GetPowerLevel(PowerFromPowerListName(PowerListName)) : 0;
}

void UDPPowerLibrary::ApplyPowerLocksToWidget(UUserWidget* Widget)
{
	if (!Widget || !GConfig)
	{
		return;
	}
	// DefaultGame.ini, section [DannyPhantom.WheelLocks]: <widget name>=<power name>, one line per wheel slot
	TArray<FString> Lines;
	GConfig->GetSection(TEXT("DannyPhantom.WheelLocks"), Lines, GGameIni);
	for (const FString& Line : Lines)
	{
		FString WidgetName, PowerName;
		if (!Line.Split(TEXT("="), &WidgetName, &PowerName))
		{
			continue;
		}
		if (UWidget* Slot = Widget->GetWidgetFromName(FName(*WidgetName.TrimStartAndEnd())))
		{
			if (!CanUsePowerByName(Widget, PowerName))
			{
				Slot->SetVisibility(ESlateVisibility::Hidden);
			}
		}
	}
}

bool UDPPowerLibrary::GetReticleRay(const APawn* Pawn, FVector& Origin, FVector& Direction)
{
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	Origin = PC->PlayerCameraManager->GetCameraLocation();
	Direction = PC->PlayerCameraManager->GetCameraRotation().Vector();
	// the crosshair is a picture in the player's attack-mode widget; if it is on screen, look through its real position
	const FObjectProperty* Prop = FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("WBAttackModeREF"));
	const UUserWidget* Widget = Prop ? Cast<UUserWidget>(Prop->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	const UWidget* Cross = (Widget && Widget->IsInViewport() && Widget->WidgetTree) ? Widget->WidgetTree->FindWidget(TEXT("CrossHair")) : nullptr;
	if (Cross && Cross->IsVisible())
	{
		const FGeometry& G = Cross->GetCachedGeometry();
		if (G.GetLocalSize().X > 1.f && G.GetLocalSize().Y > 1.f)
		{
			FVector2D Pixel, InViewport;
			USlateBlueprintLibrary::LocalToViewport(Pawn->GetWorld(), G, G.GetLocalSize() * 0.5f, Pixel, InViewport);
			FVector O, Dir;
			if (PC->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, O, Dir))
			{
				Origin = O;
				Direction = Dir;
			}
		}
	}
	return true;
}

FVector UDPPowerLibrary::GetAimPointOn(const AActor* Target)
{
	if (!Target)
	{
		return FVector::ZeroVector;
	}
	FVector Centre, Extent;
	Target->GetActorBounds(true, Centre, Extent);
	return Extent.IsNearlyZero() ? Target->GetActorLocation() : Centre;
}

FVector UDPPowerLibrary::GetAimDirection(const UObject* WorldContextObject)
{
	const APawn* Pawn = Cast<APawn>(WorldContextObject);
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Pawn)
	{
		return FVector::ForwardVector;
	}
	if (!PC || !PC->PlayerCameraManager)
	{
		return Pawn->GetActorForwardVector();
	}
	FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	FVector CamDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	GetReticleRay(Pawn, CamLoc, CamDir);
	FVector Hand = Pawn->GetActorLocation();
	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		static const FName HandSocket(TEXT("NS_Attack_right"));
		if (Character->GetMesh() && Character->GetMesh()->DoesSocketExist(HandSocket))
		{
			Hand = Character->GetMesh()->GetSocketLocation(HandSocket);
		}
	}
	// locked on: every power goes at the locked target
	{
		const FBoolProperty* Locked = FindFProperty<FBoolProperty>(Pawn->GetClass(), TEXT("isLockedOn?"));
		const FObjectProperty* TargetProp = FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("TargetLock"));
		const AActor* Target = (Locked && TargetProp && Locked->GetPropertyValue_InContainer(Pawn)) ? Cast<AActor>(TargetProp->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
		if (IsValid(Target))
		{
			const FVector ToTarget = (GetAimPointOn(Target) - Hand).GetSafeNormal();
			if (!ToTarget.IsNearlyZero())
			{
				return ToTarget;
			}
		}
	}
	// start the look-ray level with Danny so things between the camera and his back are not picked
	const float Skip = FMath::Max(0.f, FVector::DotProduct(Hand - CamLoc, CamDir));
	const FVector Start = CamLoc + CamDir * Skip;
	const FVector End = CamLoc + CamDir * 8000.f;
	FVector Target = End;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPAim), false, Pawn);
	if (Pawn->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query))
	{
		Target = Hit.ImpactPoint;
	}
	const FVector Dir = (Target - Hand).GetSafeNormal();
	return Dir.IsNearlyZero() ? CamDir : Dir;
}

FRotator UDPPowerLibrary::GetAimRotation(const UObject* WorldContextObject)
{
	return GetAimDirection(WorldContextObject).Rotation();
}

bool UDPPowerLibrary::CallStat(const AActor* Owner, const TCHAR* Function, const TCHAR* Stat, double In, double& Out)
{
	const FObjectProperty* CompProp = Owner ? FindFProperty<FObjectProperty>(Owner->GetClass(), TEXT("AC_StatSystem")) : nullptr;
	UObject* Stats = CompProp ? CompProp->GetObjectPropertyValue_InContainer(Owner) : nullptr;
	UFunction* Fn = Stats ? Stats->FindFunction(Function) : nullptr;
	if (!Fn)
	{
		return false;
	}
	uint8* Buffer = static_cast<uint8*>(FMemory_Alloca(Fn->ParmsSize));
	FMemory::Memzero(Buffer, Fn->ParmsSize);
	for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		It->InitializeValue_InContainer(Buffer);
		const bool bOut = It->HasAnyPropertyFlags(CPF_OutParm) && !It->HasAnyPropertyFlags(CPF_ReferenceParm);
		if (bOut)
		{
			continue;
		}
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(*It)) { D->SetPropertyValue_InContainer(Buffer, In); }
		else if (const FFloatProperty* F = CastField<FFloatProperty>(*It)) { F->SetPropertyValue_InContainer(Buffer, static_cast<float>(In)); }
		else if (const FByteProperty* B = CastField<FByteProperty>(*It))
		{
			const int64 Value = B->Enum ? B->Enum->GetValueByNameString(Stat) : INDEX_NONE;
			B->SetPropertyValue_InContainer(Buffer, static_cast<uint8>(Value == INDEX_NONE ? 0 : Value));
		}
		else if (const FEnumProperty* E = CastField<FEnumProperty>(*It))
		{
			const int64 Value = E->GetEnum() ? E->GetEnum()->GetValueByNameString(Stat) : INDEX_NONE;
			E->GetUnderlyingProperty()->SetIntPropertyValue(It->ContainerPtrToValuePtr<void>(Buffer), Value == INDEX_NONE ? static_cast<int64>(0) : Value);
		}
	}
	Stats->ProcessEvent(Fn, Buffer);
	bool bGot = false;
	for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		const bool bOut = It->HasAnyPropertyFlags(CPF_OutParm) && !It->HasAnyPropertyFlags(CPF_ReferenceParm);
		if (bOut && !bGot)
		{
			if (const FDoubleProperty* D = CastField<FDoubleProperty>(*It)) { Out = D->GetPropertyValue_InContainer(Buffer); bGot = true; }
			else if (const FFloatProperty* F = CastField<FFloatProperty>(*It)) { Out = F->GetPropertyValue_InContainer(Buffer); bGot = true; }
		}
		It->DestroyValue_InContainer(Buffer);
	}
	return bGot;
}
