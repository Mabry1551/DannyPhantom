#include "World/DPOpsTerminal.h"

#include "Components/SceneComponent.h"
#include "Core/DPProgressSubsystem.h"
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
}

void ADPOpsTerminal::HandleInteracted(AActor*)
{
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
