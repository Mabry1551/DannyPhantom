#include "Outfits/FitWardrobe.h"

#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Outfits/FitWardrobeMenuWidget.h"

AFitWardrobe::AFitWardrobe()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AFitWardrobe::OpenWardrobe(APlayerController* Player)
{
	if (Player)
	{
		UFitWardrobeMenuWidget::Open(Player, StartForm);
	}
}
