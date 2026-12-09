#include "Missions/DPInteractableComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionSubsystem.h"

TArray<TWeakObjectPtr<UDPInteractableComponent>> UDPInteractableComponent::All;

UDPInteractableComponent::UDPInteractableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	// CanInteract checks IsActive(), and a component is only active if it activates itself
	bAutoActivate = true;
}

void UDPInteractableComponent::BeginPlay()
{
	Super::BeginPlay();
	All.AddUnique(this);
}

void UDPInteractableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	All.Remove(this);
	All.RemoveAll([](const TWeakObjectPtr<UDPInteractableComponent>& C) { return !C.IsValid(); });
	Super::EndPlay(EndPlayReason);
}

bool UDPInteractableComponent::CanInteract(const AActor* Interactor) const
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Interactor || Owner->IsHidden() || !IsActive())
	{
		return false;
	}
	if (FVector::DistSquared(Owner->GetActorLocation(), Interactor->GetActorLocation()) > FMath::Square(InteractRadius))
	{
		return false;
	}
	if (bOnlyDuringObjective)
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		return Missions && Missions->IsCurrentObjective(EDPObjectiveType::Interact, InteractTag);
	}
	return true;
}

void UDPInteractableComponent::Interact(AActor* Interactor)
{
	if (!DialogueScene.IsNone())
	{
		if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
		{
			GI->GetSubsystem<UDPDialogueSubsystem>()->PlayDialogue(DialogueScene);
		}
	}
	OnInteracted.Broadcast(Interactor);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ReportObjectiveEvent(EDPObjectiveType::Interact, InteractTag, 1);
	}
}
