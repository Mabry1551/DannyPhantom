#include "World/DPAnimLoopComponent.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

UDPAnimLoopComponent::UDPAnimLoopComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

void UDPAnimLoopComponent::BeginPlay()
{
	Super::BeginPlay();
	Current = nullptr;
}

bool UDPAnimLoopComponent::ReadActionFlag() const
{
	const AActor* Owner = GetOwner();
	if (!Owner || ActionFlag.IsNone())
	{
		return false;
	}
	if (const FBoolProperty* Prop = FindFProperty<FBoolProperty>(Owner->GetClass(), ActionFlag))
	{
		return Prop->GetPropertyValue_InContainer(Owner);
	}
	return false;
}

void UDPAnimLoopComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	USkeletalMeshComponent* Mesh = Owner ? Owner->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	if (!Mesh)
	{
		return;
	}
	UAnimSequenceBase* Want = IdleAnim;
	if (ActionAnim && ReadActionFlag())
	{
		Want = ActionAnim;
	}
	else if (MoveAnim && Owner->GetVelocity().Size() > MoveSpeed)
	{
		Want = MoveAnim;
	}
	if (Want && (Want != Current || Mesh->GetAnimationMode() != EAnimationMode::AnimationSingleNode))
	{
		Mesh->PlayAnimation(Want, true);
		Current = Want;
	}
}
