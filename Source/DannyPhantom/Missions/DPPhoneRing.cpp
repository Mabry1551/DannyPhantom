#include "Missions/DPPhoneRing.h"

#include "Audio/SndGameSound.h"
#include "Components/SceneComponent.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"

ADPPhoneRing::ADPPhoneRing()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("AnswerPhone");
	Interactable->PromptText = NSLOCTEXT("DP", "AnswerPhone", "Answer the phone");
	Interactable->InteractRadius = 600.f;
}

void ADPPhoneRing::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ADPPhoneRing::HandleAnswered);
	Ring();
	GetWorldTimerManager().SetTimer(RingTimer, this, &ADPPhoneRing::Ring, 2.2f, true);
}

void ADPPhoneRing::Ring()
{
	UGameSoundLibrary::PlayGameSound(this, TEXT("PhoneRing"));
}

void ADPPhoneRing::HandleAnswered(AActor*)
{
	GetWorldTimerManager().ClearTimer(RingTimer);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->AnswerPhone();
	}
}
