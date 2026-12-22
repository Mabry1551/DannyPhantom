#include "Economy/Game/DPSecureComputer.h"

#include "Components/BillboardComponent.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Core/DPProgressSubsystem.h"
#include "TimerManager.h"

ADPSecureComputer::ADPSecureComputer()
{
	Interactable->InteractTag = UploadTag;
	Interactable->PromptText = UpgradesPrompt;
	Interactable->InteractRadius = 220.f;
	Interactable->bYieldToObjectives = false;     // it is the objective itself during the upload step
	LockedTip = FText::GetEmpty();
#if WITH_EDITORONLY_DATA
	EditorIcon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	if (EditorIcon)
	{
		EditorIcon->SetupAttachment(RootComponent);
		EditorIcon->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	}
#endif
}

void ADPSecureComputer::BeginPlay()
{
	Super::BeginPlay();
	Interactable->InteractTag = UploadTag;
	Refresh();
	GetWorldTimerManager().SetTimer(RefreshTimer, this, &ADPSecureComputer::Refresh, 0.25f, true);
}

bool ADPSecureComputer::IsUploadStep() const
{
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	return Missions && Missions->IsCurrentObjective(EDPObjectiveType::Interact, UploadTag);
}

void ADPSecureComputer::Refresh()
{
	const bool bUpload = IsUploadStep();
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const bool bUsable = bUpload || IsUnlocked() || (Progress && Progress->HasStoryFlag(TEXT("TechnusDestroyed")));     // (it says why it stays locked)
	Interactable->PromptText = bUpload ? UploadPrompt : UpgradesPrompt;
	if (bUsable != Interactable->IsActive())
	{
		Interactable->SetActive(bUsable);
	}
}

void ADPSecureComputer::HandleUsed(AActor* Interactor)
{
	if (IsUploadStep())
	{
		return;     // the interactable reports the upload to the mission itself; the step sets UpgradesUnlocked
	}
	Super::HandleUsed(Interactor);
}
