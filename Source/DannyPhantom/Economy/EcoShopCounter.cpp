#include "Economy/EcoShopCounter.h"

#include "Components/SceneComponent.h"
#include "Economy/EcoShopData.h"
#include "Economy/EcoShopMenuWidget.h"
#include "GameFramework/PlayerController.h"

AEcoShopCounter::AEcoShopCounter()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AEcoShopCounter::OpenShop(APlayerController* Player)
{
	if (Player && Shop)
	{
		UEcoShopMenuWidget::Open(Player, Shop);
	}
}
