#include "Economy/Game/DPShopCounter.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Missions/DPInteractableComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "Missions/DPMissionSubsystem.h"

ADPShopCounter::ADPShopCounter()
{
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("Shop");
	Interactable->PromptText = NSLOCTEXT("DP", "ShopPrompt", "Shop");
	Interactable->InteractRadius = 260.f;
	Interactable->bNotAsGhost = true;
	Interactable->bYieldToObjectives = true;
}

void ADPShopCounter::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPShopCounter::HandleUsed);
}

bool ADPShopCounter::IsUnlocked() const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return RequiredStoryFlag.IsNone() || (Progress && Progress->HasStoryFlag(RequiredStoryFlag));
}

void ADPShopCounter::HandleUsed(AActor* Interactor)
{
	if (!IsUnlocked())
	{
		const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		const bool bNever = Progress && Progress->HasStoryFlag(TEXT("TechnusDestroyed")) && RequiredStoryFlag == TEXT("UpgradesUnlocked");
		const FText& Tip = bNever ? NeverOpenTip : LockedTip;
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this); Missions && !Tip.IsEmpty()) { Missions->ShowTip(Tip, 8.f); }
		return;
	}
	const APawn* Pawn = Cast<APawn>(Interactor);
	OpenShop(Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr);
}
