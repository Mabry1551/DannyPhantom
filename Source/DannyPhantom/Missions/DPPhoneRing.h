#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPPhoneRing.generated.h"

class UDPInteractableComponent;

/** Danny's phone ringing: rides along with him, rings, and the interact button answers it (the mission plays the call). */
UCLASS(NotPlaceable)
class DANNYPHANTOM_API ADPPhoneRing : public AActor
{
	GENERATED_BODY()

public:
	ADPPhoneRing();

	UPROPERTY(VisibleAnywhere, Category = "Phone")
	TObjectPtr<UDPInteractableComponent> Interactable;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleAnswered(AActor* Interactor);

	void Ring();
	FTimerHandle RingTimer;
};
