#include "Economy/Game/DPShopCounter.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Missions/DPInteractableComponent.h"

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

void ADPShopCounter::HandleUsed(AActor* Interactor)
{
	const APawn* Pawn = Cast<APawn>(Interactor);
	OpenShop(Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr);
}
