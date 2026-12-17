#include "World/DPUnlockables.h"

#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "TimerManager.h"

// ---- swap -----------------------------------------------------------------------------------------------------

ADPUnlockSwap::ADPUnlockSwap()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPUnlockSwap::BeginPlay()
{
	Super::BeginPlay();
	Check();
	GetWorldTimerManager().SetTimer(Timer, this, &ADPUnlockSwap::Check, 0.5f, true);
}

void ADPUnlockSwap::Check()
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const bool bUnlocked = Progress && !UnlockFlag.IsNone() && Progress->HasStoryFlag(UnlockFlag);
	if (State != static_cast<int32>(bUnlocked))
	{
		State = static_cast<int32>(bUnlocked);
		Apply(bUnlocked);
	}
}

void ADPUnlockSwap::Apply(bool bUnlocked)
{
	auto Show = [](AActor* Actor, bool bShow)
	{
		if (Actor)
		{
			Actor->SetActorHiddenInGame(!bShow);
			Actor->SetActorEnableCollision(bShow);
		}
	};
	for (AActor* Actor : ShownWhileLocked) { Show(Actor, !bUnlocked); }
	for (AActor* Actor : ShownWhenUnlocked) { Show(Actor, bUnlocked); }
	UE_LOG(LogDannyPhantom, Log, TEXT("%s: %s (%s)"), *GetActorNameOrLabel(), bUnlocked ? TEXT("unlocked") : TEXT("locked"), *UnlockFlag.ToString());
}

// ---- cryo pod -------------------------------------------------------------------------------------------------

ADPCryoPod::ADPCryoPod()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPCryoPod::BeginPlay()
{
	Super::BeginPlay();
	TInlineComponentArray<USceneComponent*> Parts(this);
	for (USceneComponent* C : Parts)
	{
		FPart Part;
		Part.Component = C;
		Part.Home = C->GetRelativeLocation();
		if (const ULightComponent* Light = Cast<ULightComponent>(C)) { Part.Intensity = Light->Intensity; }
		if (C->ComponentHasTag(TEXT("PodCanopy"))) { Canopy.Add(Part); }
		if (C->ComponentHasTag(TEXT("PodSuit"))) { Suit.Add(Part); }
		if (C->ComponentHasTag(TEXT("PodPulse"))) { Pulse.Add(Part); }
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	bUnlocked = Progress && Progress->HasStoryFlag(UnlockFlag);
	Open = bUnlocked ? 1.f : 0.f;           // already open when the level loads: no opening show
	ShowState();
	GetWorldTimerManager().SetTimer(Timer, this, &ADPCryoPod::Check, 0.5f, true);
}

void ADPCryoPod::Check()
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const bool bNow = Progress && Progress->HasStoryFlag(UnlockFlag);
	if (bNow != bUnlocked)
	{
		bUnlocked = bNow;
		ShowState();
		UE_LOG(LogDannyPhantom, Log, TEXT("%s: %s (%s)"), *GetActorNameOrLabel(), bUnlocked ? TEXT("opening") : TEXT("sealing"), *UnlockFlag.ToString());
	}
}

void ADPCryoPod::ShowState()
{
	TInlineComponentArray<USceneComponent*> Parts(this);
	for (USceneComponent* C : Parts)
	{
		if (C->ComponentHasTag(TEXT("PodLocked"))) { C->SetVisibility(!bUnlocked, false); }
		if (C->ComponentHasTag(TEXT("PodUnlocked"))) { C->SetVisibility(bUnlocked, false); }
	}
}

void ADPCryoPod::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bUnlocked ? 1.f : 0.f;
	if (Open != Target)
	{
		Open = FMath::FInterpConstantTo(Open, Target, DeltaSeconds, 1.f / FMath::Max(OpenSeconds, 0.2f));
	}
	const float Ease = FMath::InterpEaseInOut(0.f, 1.f, Open, 2.f);
	for (const FPart& Part : Canopy)
	{
		if (USceneComponent* C = Part.Component.Get()) { C->SetRelativeLocation(Part.Home + CanopyOpenOffset * Ease); }
	}
	const float Time = GetWorld()->GetTimeSeconds();
	for (const FPart& Part : Suit)
	{
		if (USceneComponent* C = Part.Component.Get()) { C->SetRelativeLocation(Part.Home + FVector(0.f, 0.f, 2.5f * FMath::Sin(Time * 0.9f))); }
	}
	for (const FPart& Part : Pulse)
	{
		if (ULightComponent* Light = Cast<ULightComponent>(Part.Component.Get())) { Light->SetIntensity(Part.Intensity * (0.72f + 0.28f * FMath::Sin(Time * 1.7f))); }
	}
}
