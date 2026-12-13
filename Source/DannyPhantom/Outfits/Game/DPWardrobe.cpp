#include "Outfits/Game/DPWardrobe.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Missions/DPInteractableComponent.h"
#include "UObject/ConstructorHelpers.h"

ADPWardrobe::ADPWardrobe()
{
	StartForm = TEXT("Human");
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cabinet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabinet"));
	Cabinet->SetupAttachment(RootComponent);
	if (Cube.Succeeded()) { Cabinet->SetStaticMesh(Cube.Object); }
	Cabinet->SetRelativeLocation(FVector(0.f, 0.f, 105.f));
	Cabinet->SetRelativeScale3D(FVector(0.6f, 1.4f, 2.1f));      // 60 cm deep, 140 wide, 210 tall

	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("Wardrobe");
	Interactable->PromptText = NSLOCTEXT("DP", "WardrobePrompt", "Change clothes");
	Interactable->InteractRadius = 230.f;
	Interactable->bNotAsGhost = true;
	Interactable->bYieldToObjectives = true;
}

void ADPWardrobe::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPWardrobe::HandleUsed);
}

void ADPWardrobe::HandleUsed(AActor* Interactor)
{
	const APawn* Pawn = Cast<APawn>(Interactor);
	OpenWardrobe(Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr);
}
