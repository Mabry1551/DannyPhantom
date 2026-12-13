#include "Combat/DPSprintSubsystem.h"

#include "DannyPhantom.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

static TAutoConsoleVariable<float> CVarDPSprint(TEXT("DP.SprintFactor"), 1.6f, TEXT("How much faster sprinting is than normal movement, on foot and flying."));

void UDPSprintSubsystem::Toggle()
{
	ACharacter* Character = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move || Move->MovementMode == MOVE_None)
	{
		return;
	}
	if (bSprinting)
	{
		Stop(Move);
		return;
	}
	Runner = Character;
	BaseWalk = Move->MaxWalkSpeed;
	BaseFly = Move->MaxFlySpeed;
	StillTime = 0.f;
	bSprinting = true;
	UE_LOG(LogDannyPhantom, Log, TEXT("Sprint on (walk %.0f, fly %.0f)"), BaseWalk, BaseFly);
}

void UDPSprintSubsystem::Stop(UCharacterMovementComponent* Move)
{
	bSprinting = false;
	if (Move)
	{
		Move->MaxWalkSpeed = BaseWalk;
		Move->MaxFlySpeed = BaseFly;
	}
}

void UDPSprintSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bSprinting)
	{
		return;
	}
	ACharacter* Character = Runner.Get();
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move || Character != UGameplayStatics::GetPlayerPawn(this, 0))
	{
		bSprinting = false;
		return;
	}
	const float Factor = FMath::Clamp(CVarDPSprint.GetValueOnGameThread(), 1.f, 4.f);
	// the Blueprint sometimes sets the flying speed itself (letting go of the attack-mode button): hold ours while sprinting
	Move->MaxWalkSpeed = BaseWalk * Factor;
	Move->MaxFlySpeed = BaseFly * Factor;
	const bool bPushing = !Move->GetCurrentAcceleration().IsNearlyZero() && Move->MovementMode != MOVE_None;
	StillTime = bPushing ? 0.f : StillTime + DeltaTime;
	if (StillTime > 0.25f)
	{
		Stop(Move);       // stopped moving: back to normal speed
	}
}
