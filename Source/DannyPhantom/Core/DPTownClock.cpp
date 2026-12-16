#include "Core/DPTownClock.h"

#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "World/DPEpisodeSystems.h"

static TAutoConsoleVariable<float> CVarDPClockSpeed(TEXT("DP.ClockSpeed"), 1.f, TEXT("Town clock: game minutes that pass each real second (1 = a 13 minute day)."));

static FAutoConsoleCommandWithWorldAndArgs CmdDPClock(TEXT("DP.Clock"), TEXT("DP.Clock <hour>: set the town clock, e.g. DP.Clock 16.9 (just before school is out). No number: says the time."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UDPTownClockSubsystem* Clock = UDPTownClockSubsystem::Get(World);
		if (!Clock)
		{
			return;
		}
		if (Args.Num() > 0)
		{
			Clock->SetHour(FCString::Atof(*Args[0]));
		}
		UE_LOG(LogDannyPhantom, Display, TEXT("Town clock: day %d, %s"), Clock->Day, *UDPTownClockSubsystem::GetTimeText(World).ToString());
	}));

void UDPTownClockSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Hours = 7.5;
}

UWorld* UDPTownClockSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

UDPTownClockSubsystem* UDPTownClockSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UDPTownClockSubsystem>() : nullptr;
}

float UDPTownClockSubsystem::GetHour(const UObject* WorldContextObject)
{
	const UDPTownClockSubsystem* Clock = Get(WorldContextObject);
	return Clock ? static_cast<float>(Clock->Hours) : 12.f;
}

FText UDPTownClockSubsystem::GetTimeText(const UObject* WorldContextObject)
{
	const float H = GetHour(WorldContextObject);
	int32 Whole = FMath::FloorToInt(H);
	int32 Minutes = FMath::FloorToInt((H - Whole) * 60.f);
	const bool bPM = Whole >= 12;
	int32 Twelve = Whole % 12;
	if (Twelve == 0) { Twelve = 12; }
	return FText::FromString(FString::Printf(TEXT("%d:%02d %s"), Twelve, Minutes, bPM ? TEXT("PM") : TEXT("AM")));
}

void UDPTownClockSubsystem::SetHour(float NewHour)
{
	Hours = FMath::Fmod(FMath::Max(0.0, static_cast<double>(NewHour)), 24.0);
	++JumpCount;
	UE_LOG(LogDannyPhantom, Log, TEXT("Town clock set to %s (day %d)"), *GetTimeText(this).ToString(), Day);
}

void UDPTownClockSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || UGameplayStatics::IsGamePaused(World))
	{
		return;
	}
	const int32 HourBefore = FMath::FloorToInt(Hours);
	Hours += DeltaTime * FMath::Max(CVarDPClockSpeed.GetValueOnGameThread(), 0.f) / 60.0;
	// the mission's night steps are night on the clock too; after a night the town wakes up at seven
	const UDPNightSubsystem* Night = World->GetSubsystem<UDPNightSubsystem>();
	const bool bNight = Night && Night->IsNight();
	if (bNight)
	{
		if (Hours >= 24.0) { Hours -= 24.0; }
		if (Hours >= 5.0 && Hours < 21.0)
		{
			if (Hours > 6.0) { SetHour(21.f); }        // night just fell: evening
			else { Hours = 5.0; }                      // a long night: the clock waits before dawn
		}
	}
	else if (Hours >= 20.0 || Hours < 7.0)
	{
		++Day;
		SetHour(7.f);                                   // a new day (after the evening, or after a night step)
	}
	if (FMath::FloorToInt(Hours) != HourBefore)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Town clock: %s (day %d)"), *GetTimeText(this).ToString(), Day);
	}
}
