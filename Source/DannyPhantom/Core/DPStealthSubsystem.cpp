#include "Core/DPStealthSubsystem.h"

#include "AIController.h"
#include "BrainComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"
#include "World/DPIndoorFlightComponent.h"

void UDPStealthSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GetGameInstance()->GetTimerManager().SetTimer(UpdateTimer, FTimerDelegate::CreateUObject(this, &UDPStealthSubsystem::Update), 0.25f, true);
}

void UDPStealthSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(UpdateTimer);
	}
	Super::Deinitialize();
}

UDPStealthSubsystem* UDPStealthSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UDPStealthSubsystem>() : nullptr;
}

void UDPStealthSubsystem::Update()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Player = PC ? PC->GetPawn() : nullptr;
	const FBoolProperty* Prop = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isInvisible?")) : nullptr;
	const bool bNow = Prop && Prop->GetPropertyValue_InContainer(Player);
	if (bNow && !bHidden)
	{
		LastKnown = Player->GetActorLocation();
		UE_LOG(LogDannyPhantom, Log, TEXT("Danny went invisible: ghosts lose him"));
	}
	const bool bWas = bHidden;
	bHidden = bNow;
	if (!World || (!bHidden && !bWas && Searching.Num() == 0))
	{
		return;
	}
	static const FName EnemyTag(TEXT("Enemy"));
	if (bHidden)
	{
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			APawn* Ghost = *It;
			if (!Ghost->ActorHasTag(EnemyTag) || Ghost->FindComponentByClass<UDPIndoorFlightComponent>())
			{
				continue;          // the flying kind steer themselves and ask this subsystem directly
			}
			AAIController* AI = Cast<AAIController>(Ghost->GetController());
			if (!AI)
			{
				continue;
			}
			float& Wait = Searching.FindOrAdd(Ghost, 0.f);
			if (UBrainComponent* Brain = AI->GetBrainComponent())
			{
				if (!Brain->IsPaused()) { Brain->PauseLogic(TEXT("Danny is invisible")); }
			}
			Wait -= 0.25f;
			if (Wait <= 0.f)
			{
				Wait = FMath::FRandRange(1.5f, 3.f);
				const FVector Spot = LastKnown + FVector(FMath::FRandRange(-SearchRadius, SearchRadius), FMath::FRandRange(-SearchRadius, SearchRadius), 0.f);
				AI->MoveToLocation(Spot, 60.f, false, true, true, true);
			}
		}
	}
	else
	{
		for (const TPair<TWeakObjectPtr<APawn>, float>& Pair : Searching)
		{
			AAIController* AI = Pair.Key.IsValid() ? Cast<AAIController>(Pair.Key->GetController()) : nullptr;
			if (UBrainComponent* Brain = AI ? AI->GetBrainComponent() : nullptr)
			{
				Brain->ResumeLogic(TEXT("Danny is visible"));
			}
		}
		Searching.Reset();
	}
}

void UDPStealthSubsystem::ForceVisible(float CooldownSeconds)
{
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Player = PC ? PC->GetPawn() : nullptr;
	const FBoolProperty* Prop = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("isInvisible?")) : nullptr;
	UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
	if (Prop && Prop->GetPropertyValue_InContainer(Player))
	{
		// his own toggle switches it off again
		if (UFunction* Toggle = Player->FindFunction(TEXT("ActivateInvisibility")))
		{
			if (Toggle->NumParms == 0)
			{
				if (Progress) { Progress->SetScriptedOverride(true); }
				Player->ProcessEvent(Toggle, nullptr);
				if (Progress) { Progress->SetScriptedOverride(false); }
				UE_LOG(LogDannyPhantom, Log, TEXT("Danny was forced visible"));
			}
		}
	}
	if (Progress && CooldownSeconds > 0.f)
	{
		Progress->StartPowerCooldown(EDPPower::Invisibility, CooldownSeconds);
	}
}
