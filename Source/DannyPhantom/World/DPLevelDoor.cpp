#include "World/DPLevelDoor.h"
#include "Audio/SndGameSound.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "DannyPhantom.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Core/DPProgressSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

// Test command for the Ops Center hatch until the mission that opens it exists.
static FAutoConsoleCommandWithWorld GDPUnlockOpsCenter(TEXT("DP.UnlockOpsCenter"), TEXT("Sets the story flag OpsCenterUnlocked, which opens the hatch to the Fenton Works Ops Center."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(World))
		{
			Progress->SetStoryFlag(TEXT("OpsCenterUnlocked"));
			UE_LOG(LogDannyPhantom, Log, TEXT("Ops Center unlocked (test command)"));
		}
	}));

ADPLevelDoor::ADPLevelDoor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("Door");
	Interactable->PromptText = NSLOCTEXT("DP", "UseDoor", "Use the door");
	Interactable->InteractRadius = 230.f;
}

void ADPLevelDoor::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPLevelDoor::HandleInteracted);
	if (!RequiredStoryFlag.IsNone())
	{
		OpenPrompt = Interactable->PromptText;
		RefreshPrompt();
		GetWorldTimerManager().SetTimer(PromptTimer, this, &ADPLevelDoor::RefreshPrompt, 1.f, true);
	}
	if (ReplacesZone)
	{
		ReplacesZone->SetActorEnableCollision(false);
		ReplacesZone->SetActorHiddenInGame(true);
	}
}

bool ADPLevelDoor::IsLocked() const
{
	if (RequiredStoryFlag.IsNone())
	{
		return false;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return !(Progress && Progress->HasStoryFlag(RequiredStoryFlag));
}

void ADPLevelDoor::RefreshPrompt()
{
	Interactable->PromptText = IsLocked() ? LockedPrompt : OpenPrompt;
}

void ADPLevelDoor::HandleInteracted(AActor* Interactor)
{
	if (bUsed || LevelName.IsNone())
	{
		return;
	}
	if (IsLocked())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (!LockedDialogue.IsNone()) { GI->GetSubsystem<UDPDialogueSubsystem>()->PlayDialogue(LockedDialogue); }
		}
		return;
	}
	bUsed = true;
	UGameSoundLibrary::PlayGameSound(this, TEXT("DoorChange"));
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->DisableInput(PC);
		}
		if (PC->PlayerCameraManager && FadeSeconds > 0.f)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, true, true);
		}
	}
	if (FadeSeconds > 0.f)
	{
		GetWorldTimerManager().SetTimer(TravelTimer, this, &ADPLevelDoor::Travel, FadeSeconds, false);
	}
	else
	{
		Travel();
	}
}

void ADPLevelDoor::Travel()
{
	UGameInstance* GI = GetGameInstance();
	FProperty* Dst = GI ? GI->GetClass()->FindPropertyByName(TEXT("Location")) : nullptr;
	if (Dst && !ArrivalLocation.IsEmpty())
	{
		Dst->ImportText_Direct(*ArrivalLocation, Dst->ContainerPtrToValuePtr<void>(GI), GI, PPF_None);
	}
	else if (!ArrivalLocation.IsEmpty())
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("Door %s: the game instance has no Location to set"), *GetName());
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Door: opening %s, arriving at %s"), *LevelName.ToString(), *ArrivalLocation);
	UGameplayStatics::OpenLevel(this, LevelName);
}
