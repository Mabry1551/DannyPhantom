#include "World/DPHostWardrobe.h"

#include "Audio/SndGameSound.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Powers/DPOvershadowSubsystem.h"
#include "TimerManager.h"

ADPHostWardrobe::ADPHostWardrobe()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("Wardrobe");
	Interactable->PromptText = NSLOCTEXT("DP", "ChangeClothes", "Change clothes");
	Interactable->InteractRadius = 220.f;
}

void ADPHostWardrobe::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPHostWardrobe::HandleUsed);
	Refresh();
	GetWorldTimerManager().SetTimer(RefreshTimer, this, &ADPHostWardrobe::Refresh, 0.5f, true);
}

void ADPHostWardrobe::Refresh()
{
	const bool bOwnerHere = !OwnerName.IsNone() && UDPOvershadowSubsystem::GetHostOwner(this) == OwnerName;
	if (bOwnerHere != Interactable->IsActive())
	{
		Interactable->SetActive(bOwnerHere);      // only usable while Danny is them
	}
}

void ADPHostWardrobe::HandleUsed(AActor*)
{
	ACharacter* Host = Cast<ACharacter>(UDPOvershadowSubsystem::GetHostActor(this));
	if (!Host)
	{
		return;
	}
	if (Outfits.Num() == 0)
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
		{
			Missions->ShowTip(NSLOCTEXT("DP", "NoOutfits", "Nothing else to wear in here yet."), 4.f);
		}
		return;
	}
	USkeletalMeshComponent* Mesh = Host->GetMesh();
	// start from the outfit after the one they have on
	for (int32 i = 0; i < Outfits.Num(); ++i)
	{
		if (Outfits[i] == Mesh->GetMaterial(0)) { Next = i + 1; break; }
	}
	Next %= Outfits.Num();
	if (UMaterialInterface* Outfit = Outfits[Next])
	{
		Mesh->SetMaterial(0, Outfit);
	}
	Next = (Next + 1) % Outfits.Num();
	UGameSoundLibrary::PlayGameSound(this, TEXT("OutfitChange"));
}
