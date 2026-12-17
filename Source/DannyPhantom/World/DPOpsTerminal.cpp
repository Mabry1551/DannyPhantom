#include "World/DPOpsTerminal.h"

#include "Components/SceneComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "Core/DPThermosSubsystem.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "UI/DPTownMapWidget.h"
#include "World/DPZoneSubsystem.h"

ADPOpsTerminal::ADPOpsTerminal()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("OpsTerminal");
	Interactable->PromptText = NSLOCTEXT("DP", "UseConsole", "Use the console");
	Interactable->InteractRadius = 220.f;
}

void ADPOpsTerminal::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPOpsTerminal::HandleInteracted);
	if (!RequiredStoryFlag.IsNone())
	{
		OpenPrompt = Interactable->PromptText;
		RefreshPrompt();
		GetWorldTimerManager().SetTimer(PromptTimer, this, &ADPOpsTerminal::RefreshPrompt, 1.f, true);
	}
}

bool ADPOpsTerminal::IsLocked() const
{
	if (RequiredStoryFlag.IsNone())
	{
		return false;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return !(Progress && Progress->HasStoryFlag(RequiredStoryFlag));
}

void ADPOpsTerminal::RefreshPrompt()
{
	if (!IsLocked())
	{
		Interactable->PromptText = OpenPrompt;
		return;
	}
	const UDPThermosSubsystem* Thermos = UDPThermosSubsystem::Get(this);
	const bool bWantsTechnus = RequiredStoryFlag == UDPThermosSubsystem::TechnusInComputerFlag;
	Interactable->PromptText = (bWantsTechnus && Thermos && Thermos->HoldsTechnus()) ? ReleasePrompt : LockedPrompt;
}

void ADPOpsTerminal::HandleInteracted(AActor* Interactor)
{
	if (IsLocked())
	{
		UDPThermosSubsystem* Thermos = UDPThermosSubsystem::Get(this);
		APawn* Pawn = Cast<APawn>(Interactor);
		const bool bWantsTechnus = RequiredStoryFlag == UDPThermosSubsystem::TechnusInComputerFlag;
		if (bWantsTechnus && Thermos && Pawn && Thermos->HoldsTechnus() && Thermos->ReleaseTechnusInto(Pawn, this))
		{
			RefreshPrompt();
			return;
		}
		if (UDPMissionSubsystem* Tips = UDPMissionSubsystem::Get(this)) { Tips->ShowTip(LockedTip, 6.f); }
		return;
	}
	if (Mode == EDPOpsTerminalMode::TownMap)
	{
		UDPTownMapWidget::Toggle(UGameplayStatics::GetPlayerController(this, 0));
		return;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Progress || !Missions)
	{
		return;
	}
	TArray<FString> Haunted;
	for (EDPZone Zone : { EDPZone::SchoolArea, EDPZone::NastyBurgerArea, EDPZone::Subdivision, EDPZone::SamsHouseArea, EDPZone::Beach, EDPZone::Park, EDPZone::FentonWorksArea, EDPZone::EastSide })
	{
		if (Progress->GetZoneState(Zone) != EDPZoneState::Peaceful)
		{
			Haunted.Add(UDPZoneSubsystem::ZoneName(Zone).ToString());
		}
	}
	const FText Readout = Haunted.Num() == 0
		? NSLOCTEXT("DP", "ScanClear", "Scanner: no ghost activity anywhere in town. Every zone is clear.")
		: FText::Format(NSLOCTEXT("DP", "ScanHaunted", "Scanner: ghost activity in {0} zone(s) - {1}."), FText::AsNumber(Haunted.Num()), FText::FromString(FString::Join(Haunted, TEXT(", "))));
	Missions->ShowTip(Readout, 10.f);
}
