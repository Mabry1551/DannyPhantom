#include "World/DPLevelDoor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "DannyPhantom.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPInteractableComponent.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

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
	if (ReplacesZone)
	{
		ReplacesZone->SetActorEnableCollision(false);
		ReplacesZone->SetActorHiddenInGame(true);
	}
}

void ADPLevelDoor::HandleInteracted(AActor* Interactor)
{
	if (bUsed || LevelName.IsNone())
	{
		return;
	}
	bUsed = true;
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
