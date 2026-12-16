#pragma once

#include "CoreMinimal.h"
#include "NiagaraActor.h"
#include "DPCameraFollowFX.generated.h"

/**
 * A Niagara effect that stays with the player's camera, for ambience that should be everywhere (the Ghost Zone's
 * drifting green specks). Use an effect whose particles are in world space: they stay where they were born while the
 * place new ones appear moves along with the player.
 */
UCLASS()
class DANNYPHANTOM_API ADPCameraFollowFX : public ANiagaraActor
{
	GENERATED_BODY()

public:
	ADPCameraFollowFX(const FObjectInitializer& ObjectInitializer);

	/** Moves in steps of this many cm (0: every frame). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Follow")
	float Step = 200.f;

	virtual void Tick(float DeltaSeconds) override;
};
