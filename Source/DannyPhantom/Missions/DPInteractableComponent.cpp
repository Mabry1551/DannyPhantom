#include "Missions/DPInteractableComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Core/DPProgressSubsystem.h"
#include "Missions/DPDialogueSubsystem.h"
#include "UObject/UnrealType.h"
#include "Reputation/DPReputationGlue.h"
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
	if (!RequiredMissionComplete.IsNone() || !BlockedByStoryFlag.IsNone())
	{
		const UDPProgressSubsystem* Story = UDPProgressSubsystem::Get(this);
		if (!Story || (!RequiredMissionComplete.IsNone() && !Story->IsMissionComplete(RequiredMissionComplete)) || (!BlockedByStoryFlag.IsNone() && Story->HasStoryFlag(BlockedByStoryFlag)))
		{
			return false;
		}
	}
	if (bNotAsGhost)
	{
		const FBoolProperty* Ghost = FindFProperty<FBoolProperty>(Interactor->GetClass(), TEXT("GoneGhost?"));
		const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		if (Ghost && Ghost->GetPropertyValue_InContainer(Interactor) && !(Progress && Progress->HasStoryFlag(TEXT("TownTrustsPhantom"))))
		{
			if (PhantomScenes.Num() == 0 || UDPReputationGlue::ReactionOf(Owner) != ERepReaction::Fan)
			{
				return false;       // people do not chat with the ghost boy, unless they are big fans of his
			}
		}
	}
	if (bYieldToObjectives)
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		FDPObjective Objective;
		if (Missions && Missions->GetCurrentObjective(Objective) && Objective.Type == EDPObjectiveType::Interact)
		{
			return false;
		}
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
	const FBoolProperty* GhostFlag = Interactor ? FindFProperty<FBoolProperty>(Interactor->GetClass(), TEXT("GoneGhost?")) : nullptr;
	const bool bAsGhost = GhostFlag && GhostFlag->GetPropertyValue_InContainer(Interactor);
	const TArray<FName>& Scenes = (bAsGhost && PhantomScenes.Num() > 0) ? PhantomScenes : RandomScenes;
	if (Scenes.Num() > 0)
	{
		int32 Pick = FMath::RandRange(0, Scenes.Num() - 1);
		if (Pick == LastRandom && Scenes.Num() > 1) { Pick = (Pick + 1) % Scenes.Num(); }
		LastRandom = Pick;
		if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
		{
			GI->GetSubsystem<UDPDialogueSubsystem>()->PlayDialogue(Scenes[Pick]);
		}
	}
	else if (!DialogueScene.IsNone())
	{
		if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
		{
			GI->GetSubsystem<UDPDialogueSubsystem>()->PlayDialogue(DialogueScene);
		}
	}
	if (!StoryFlagOnUse.IsNone())
	{
		if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this)) { Progress->SetStoryFlag(StoryFlagOnUse, true); }
	}
	OnInteracted.Broadcast(Interactor);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		if (!TipOnUse.IsEmpty()) { Missions->ShowTip(TipOnUse); }
		Missions->ReportObjectiveEvent(EDPObjectiveType::Interact, InteractTag, 1);
	}
}
