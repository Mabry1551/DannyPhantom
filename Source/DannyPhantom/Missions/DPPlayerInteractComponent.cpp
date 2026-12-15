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
#include "UI/DPTownMapWidget.h"
#include "GameFramework/PlayerController.h"
#include "Combat/DPCombatSubsystem.h"
#include "Combat/DPPowerWheel.h"
#include "Combat/DPSprintSubsystem.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "Powers/DPOvershadowSubsystem.h"

UDPPlayerInteractComponent::UDPPlayerInteractComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	InteractAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Interact.IA_Interact")));
	DodgeAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Dodge.IA_Dodge")));
	OvershadowAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Overshadow.IA_Overshadow")));
	SwitchTargetAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_SwitchTarget.IA_SwitchTarget")));
	LockOnAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_LockOn.IA_LockOn")));
	TriggerAttackAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_TriggerAttack.IA_TriggerAttack")));
	TriggerDefenceAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_TriggerDefence.IA_TriggerDefence")));
	WheelAttackAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_WheelAttack.IA_WheelAttack")));
	WheelDefenceAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_WheelDefence.IA_WheelDefence")));
	DefenceAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Shield.IA_Shield")));
	SprintAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Sprint.IA_Sprint")));
	MapAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Map.IA_Map")));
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

void UDPPlayerInteractComponent::HandleOvershadow()
{
	if (UDPOvershadowSubsystem* Shadow = UDPOvershadowSubsystem::Get(this)) { Shadow->ButtonPressed(); }
}

void UDPPlayerInteractComponent::HandleDodge()
{
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Dodge(); }
}

void UDPPlayerInteractComponent::HandleSprint()
{
	if (UDPSprintSubsystem* Sprint = GetWorld() ? GetWorld()->GetSubsystem<UDPSprintSubsystem>() : nullptr) { Sprint->Toggle(); }
}

void UDPPlayerInteractComponent::HandleDefence()
{
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->DefencePressed(); }
}

void UDPPlayerInteractComponent::TrigAttackDown() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->TriggerPressed(true); } }
void UDPPlayerInteractComponent::TrigAttackUp() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->TriggerReleased(true); } }
void UDPPlayerInteractComponent::TrigDefenceDown() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->TriggerPressed(false); } }
void UDPPlayerInteractComponent::TrigDefenceUp() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->TriggerReleased(false); } }
void UDPPlayerInteractComponent::WheelAttackDown() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->WheelKeyPressed(true); } }
void UDPPlayerInteractComponent::WheelAttackUp() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->WheelKeyReleased(true); } }
void UDPPlayerInteractComponent::WheelDefenceDown() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->WheelKeyPressed(false); } }
void UDPPlayerInteractComponent::WheelDefenceUp() { if (UDPPowerWheelSubsystem* W = UDPPowerWheelSubsystem::Get(this)) { W->WheelKeyReleased(false); } }

void UDPPlayerInteractComponent::HandleMap()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UDPDialogueSubsystem* Talk = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr;
	if (Pawn && !(Talk && Talk->IsPlaying()))
	{
		UDPTownMapWidget::Toggle(Cast<APlayerController>(Pawn->GetController()));
	}
}

void UDPPlayerInteractComponent::HandleLockOn()
{
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->LockButtonPressed(); }
}

void UDPPlayerInteractComponent::HandleSwitchTarget()
{
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->SwitchTarget(); }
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
		if (UInputAction* ShadowInput = OvershadowAction.LoadSynchronous())
		{
			Input->BindAction(ShadowInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleOvershadow);
		}
		if (UInputAction* DodgeInput = DodgeAction.LoadSynchronous())
		{
			Input->BindAction(DodgeInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleDodge);
		}
		if (UInputAction* SwitchInput = SwitchTargetAction.LoadSynchronous())
		{
			Input->BindAction(SwitchInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleSwitchTarget);
		}
		if (UInputAction* SprintInput = SprintAction.LoadSynchronous())
		{
			Input->BindAction(SprintInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleSprint);
		}
		if (UInputAction* DefenceInput = DefenceAction.LoadSynchronous())
		{
			Input->BindAction(DefenceInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleDefence);
		}
		if (UInputAction* A = TriggerAttackAction.LoadSynchronous())
		{
			Input->BindAction(A, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::TrigAttackDown);
			Input->BindAction(A, ETriggerEvent::Completed, this, &UDPPlayerInteractComponent::TrigAttackUp);
			Input->BindAction(A, ETriggerEvent::Canceled, this, &UDPPlayerInteractComponent::TrigAttackUp);
		}
		if (UInputAction* A = TriggerDefenceAction.LoadSynchronous())
		{
			Input->BindAction(A, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::TrigDefenceDown);
			Input->BindAction(A, ETriggerEvent::Completed, this, &UDPPlayerInteractComponent::TrigDefenceUp);
			Input->BindAction(A, ETriggerEvent::Canceled, this, &UDPPlayerInteractComponent::TrigDefenceUp);
		}
		if (UInputAction* A = WheelAttackAction.LoadSynchronous())
		{
			Input->BindAction(A, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::WheelAttackDown);
			Input->BindAction(A, ETriggerEvent::Completed, this, &UDPPlayerInteractComponent::WheelAttackUp);
			Input->BindAction(A, ETriggerEvent::Canceled, this, &UDPPlayerInteractComponent::WheelAttackUp);
		}
		if (UInputAction* A = WheelDefenceAction.LoadSynchronous())
		{
			Input->BindAction(A, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::WheelDefenceDown);
			Input->BindAction(A, ETriggerEvent::Completed, this, &UDPPlayerInteractComponent::WheelDefenceUp);
			Input->BindAction(A, ETriggerEvent::Canceled, this, &UDPPlayerInteractComponent::WheelDefenceUp);
		}
		if (UInputAction* LockInput = LockOnAction.LoadSynchronous())
		{
			Input->BindAction(LockInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleLockOn);
		}
		if (UInputAction* MapInput = MapAction.LoadSynchronous())
		{
			Input->BindAction(MapInput, ETriggerEvent::Started, this, &UDPPlayerInteractComponent::HandleMap);
		}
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

void UDPPlayerInteractComponent::RebindInput()
{
	bBound = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(BindTimer, this, &UDPPlayerInteractComponent::TryBindInput, 0.25f, true, 0.05f);
	}
}

void UDPPlayerInteractComponent::UpdatePrompt()
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	if (!Missions || bSuspended)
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
				Thermos->IsAtComputer(Pawn) ? NSLOCTEXT("DP", "EmptyComputer", "Hold {2}: let Technus out into the computer (this unlocks it)")
				: Thermos->IsAtPortal(Pawn) ? (Thermos->HoldsTechnus()
				                               ? NSLOCTEXT("DP", "EmptyPortalTechnus", "Hold {2}: send Technus back through the portal (the computer stays locked)")
				                               : NSLOCTEXT("DP", "EmptyPortal2", "Hold {2}: send the ghost back through the portal ({0}/{1})"))
				                          : NSLOCTEXT("DP", "EmptyHere2", "Thermos {0}/{1}  -  Hold {2}: empty it here (the ghost will get out!)"),
				FText::AsNumber(Thermos->GetHeldCount()), FText::AsNumber(Thermos->Capacity), UDPInputDeviceSubsystem::GetInteractLabel(this)));
			return;
		}
	}
	FText Line = Best ? FText::Format(NSLOCTEXT("DP", "Prompt2", "{1}: {0}"), Best->PromptText, UDPInputDeviceSubsystem::GetInteractLabel(this)) : FText::GetEmpty();
	const UDPOvershadowSubsystem* Shadow = UDPOvershadowSubsystem::Get(this);
	const FText ShadowLine = Shadow ? Shadow->GetPrompt() : FText::GetEmpty();
	if (!ShadowLine.IsEmpty())
	{
		Line = Line.IsEmpty() ? ShadowLine : FText::Format(NSLOCTEXT("DP", "PromptBoth", "{0}      {1}"), Line, ShadowLine);
	}
	Missions->SetInteractPrompt(Line);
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
