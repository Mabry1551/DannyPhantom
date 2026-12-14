#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DPAnimLoopComponent.generated.h"

class UAnimSequenceBase;

/**
 * Gives a character without an Anim Blueprint simple looping animations: Idle when still, Move when moving, and
 * Action while a bool on the owner is true (for example the ghost's "isAttacking?"). It plays them on the owner's
 * first skeletal mesh in single-animation mode. Used for the Meshy characters (Technus and others) that only come
 * with a handful of animations.
 */
UCLASS(ClassGroup = (DannyPhantom), meta = (BlueprintSpawnableComponent))
class DANNYPHANTOM_API UDPAnimLoopComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDPAnimLoopComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Loop")
	TObjectPtr<UAnimSequenceBase> IdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Loop")
	TObjectPtr<UAnimSequenceBase> MoveAnim;

	/** Played (looping) while the owner's ActionFlag bool is true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Loop")
	TObjectPtr<UAnimSequenceBase> ActionAnim;

	/** Name of a bool variable on the owner, e.g. isAttacking? (empty = no action state). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Loop")
	FName ActionFlag = TEXT("isAttacking?");

	/** Speed (cm/s) above which the Move animation plays. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Loop")
	float MoveSpeed = 40.f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	bool ReadActionFlag() const;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> Current;
};
