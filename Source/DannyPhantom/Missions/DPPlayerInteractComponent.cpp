#include "Missions/DPPlayerInteractComponent.h"

#include "EnhancedInputComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "InputAction.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"
#include "Core/DPThermosSubsystem.h"
#include "Core/DPInputDeviceSubsystem.h"

UDPPlayerInteractComponent::UDPPlayerInteractComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	InteractAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Interact.IA_Interact")));
}

void UDPPlayerInteractComponent::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetTimerManager().SetTimer(BindTimer, this, &UDPPlayerInteractComponent::TryBindInput, 0.25f, true, 0.f);
	GetWorld()->GetTimerManager().SetTimer(PromptTimer, this, &UDPPlayerInteractComponent::UpdatePrompt, 0.15f, true);
}

void UDPPlayerInteractComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BindTimer);
		World->GetTimerManager().ClearTimer(PromptTimer);
		World->GetTimerManager().ClearTimer(HoldTimer);
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->SetInteractPrompt(FText::GetEmpty());
	}
	Super::EndPlay(EndPlayReason);
}

void UDPPlayerInteractComponent::TryBindInput()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	UEnhancedInputComponent* Input = Pawn ? Cast<UEnhancedInputComponent>(Pawn->InputComponent) : nullptr;
	UInputAction* Action = InteractAction.LoadSynchronous();
	if (Input && Action)
	{
		Input->BindAction(Action, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::TryInteract);
		Input->BindAction(Action, ETriggerEvent::Completed, this, &UDPPlayerInteractComponent::StopHold);
		Input->BindAction(Action, ETriggerEvent::Canceled, this, &UDPPlayerInteractComponent::StopHold);
		bBound = true;
		GetWorld()->GetTimerManager().ClearTimer(BindTimer);
	}
}

UDPInteractableComponent* UDPPlayerInteractComponent::FindBest() const
{
	const AActor* Owner = GetOwner();
	UDPInteractableComponent* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<UDPInteractableComponent>& Weak : UDPInteractableComponent::GetAll())
	{
		UDPInteractableComponent* C = Weak.Get();
		if (C && C->GetWorld() == GetWorld() && C->CanInteract(Owner))
		{
			const float D = FVector::DistSquared(C->GetOwner()->GetActorLocation(), Owner->GetActorLocation());
			if (D < BestDist)
			{
				BestDist = D;
				Best = C;
			}
		}
	}
	return Best;
}

void UDPPlayerInteractComponent::UpdatePrompt()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions)
	{
		return;
	}
	Missions->SetSkipKeyLabel(UDPInputDeviceSubsystem::GetInteractLabel(this));
	if (Missions->IsCutscenePlaying())
	{
		Missions->SetInteractPrompt(FText::GetEmpty());
		return;
	}
	const UGameInstance* GI = GetWorld()->GetGameInstance();
	const bool bTalking = GI && GI->GetSubsystem<UDPDialogueSubsystem>()->IsPlaying();
	const UDPInteractableComponent* Best = bTalking ? nullptr : FindBest();
	if (!Best && !bTalking)
	{
		const APawn* Pawn = Cast<APawn>(GetOwner());
		const UDPThermosSubsystem* Thermos = UDPThermosSubsystem::Get(this);
		if (Thermos && Thermos->CanEmpty(Pawn))
		{
			Missions->SetInteractPrompt(FText::Format(
				Thermos->IsAtPortal(Pawn) ? NSLOCTEXT("DP", "EmptyPortal2", "Hold {2}: send the ghost back through the portal ({0}/{1})")
				                          : NSLOCTEXT("DP", "EmptyHere2", "Thermos {0}/{1}  -  Hold {2}: empty it here (the ghost will get out!)"),
				FText::AsNumber(Thermos->GetHeldCount()), FText::AsNumber(Thermos->Capacity), UDPInputDeviceSubsystem::GetInteractLabel(this)));
			return;
		}
	}
	Missions->SetInteractPrompt(Best ? FText::Format(NSLOCTEXT("DP", "Prompt2", "{1}: {0}"), Best->PromptText, UDPInputDeviceSubsystem::GetInteractLabel(this)) : FText::GetEmpty());
}

void UDPPlayerInteractComponent::TryInteract()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (Missions && Missions->TrySkipCutscene())
	{
		return;
	}
	UGameInstance* GI = GetWorld()->GetGameInstance();
	UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
	if (Dialogue && Dialogue->IsPlaying())
	{
		Dialogue->AdvanceLine();
		return;
	}
	if (UDPInteractableComponent* Best = FindBest())
	{
		Best->Interact(GetOwner());
		return;
	}
	const UDPThermosSubsystem* Thermos = UDPThermosSubsystem::Get(this);
	if (Thermos && Thermos->CanEmpty(Cast<APawn>(GetOwner())))
	{
		GetWorld()->GetTimerManager().SetTimer(HoldTimer, this, &UDPPlayerInteractComponent::FinishHold, EmptyThermosHoldTime, false);
	}
}

void UDPPlayerInteractComponent::StopHold()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HoldTimer);
	}
}

void UDPPlayerInteractComponent::FinishHold()
{
	UDPThermosSubsystem* Thermos = UDPThermosSubsystem::Get(this);
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (Thermos && Thermos->CanEmpty(Pawn))
	{
		Thermos->Empty(Pawn);
	}
}
