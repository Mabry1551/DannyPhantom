#include "Companions/DPCompanionComponent.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "GameFramework/Pawn.h"

UDPCompanionComponent::UDPCompanionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDPCompanionComponent::BeginPlay()
{
	Super::BeginPlay();
	bFollowing = bFollowByDefault;
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->OnCompanionsChanged.AddDynamic(this, &UDPCompanionComponent::HandleCompanionsChanged);
		Progress->OnProgressLoaded.AddDynamic(this, &UDPCompanionComponent::HandleCompanionsChanged);
	}
	RefreshPresence();
	ApplyAIState();
}

void UDPCompanionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->OnCompanionsChanged.RemoveDynamic(this, &UDPCompanionComponent::HandleCompanionsChanged);
		Progress->OnProgressLoaded.RemoveDynamic(this, &UDPCompanionComponent::HandleCompanionsChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void UDPCompanionComponent::SetFollowing(bool bNewFollowing)
{
	if (bFollowing == bNewFollowing)
	{
		return;
	}
	bFollowing = bNewFollowing;
	ApplyAIState();
	OnFollowChanged.Broadcast(bFollowing);
}

void UDPCompanionComponent::ToggleFollowing()
{
	SetFollowing(!bFollowing);
}

bool UDPCompanionComponent::MakeActiveCompanion()
{
	UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	return Progress && Progress->SetActiveCompanion(Companion);
}

void UDPCompanionComponent::HandleCompanionsChanged()
{
	RefreshPresence();
}

void UDPCompanionComponent::RefreshPresence()
{
	if (!bOnlyWhenActive)
	{
		ApplyPresence(true);
		return;
	}
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	const bool bShouldBePresent = Progress && Progress->IsCompanionUnlocked(Companion) && Progress->GetActiveCompanion() == Companion;
	ApplyPresence(bShouldBePresent);
}

void UDPCompanionComponent::ApplyPresence(bool bNewPresent)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const bool bChanged = bPresent != bNewPresent;
	bPresent = bNewPresent;
	Owner->SetActorHiddenInGame(!bPresent);
	Owner->SetActorEnableCollision(bPresent);
	Owner->SetActorTickEnabled(bPresent);
	ApplyAIState();
	if (bChanged)
	{
		OnPresenceChanged.Broadcast(bPresent);
	}
}

void UDPCompanionComponent::ApplyAIState() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!AI)
	{
		return;
	}
	if (UBlackboardComponent* Blackboard = AI->GetBlackboardComponent())
	{
		if (Blackboard->GetKeyID(FollowKeyName) != FBlackboard::InvalidKey)
		{
			Blackboard->SetValueAsBool(FollowKeyName, bFollowing);
		}
	}
	const bool bRunAI = bPresent && bFollowing;
	if (UBrainComponent* Brain = AI->GetBrainComponent())
	{
		if (bRunAI)
		{
			Brain->ResumeLogic(TEXT("Companion following"));
		}
		else
		{
			Brain->PauseLogic(TEXT("Companion waiting or not active"));
		}
	}
	if (!bRunAI)
	{
		AI->StopMovement();
	}
}
