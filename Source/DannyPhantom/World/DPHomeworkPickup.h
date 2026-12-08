#pragma once

#include "CoreMinimal.h"
#include "World/DPPickupBase.h"
#include "DPHomeworkPickup.generated.h"

/** A page of lost homework, spent at Mr. Lancer's modifier shop. Flat stand-in mesh until the essay-paper model exists. */
UCLASS()
class DANNYPHANTOM_API ADPHomeworkPickup : public ADPPickupBase
{
	GENERATED_BODY()

public:
	ADPHomeworkPickup();

protected:
	virtual bool IsAlreadyCollected(const FName& Id) const override;
	virtual bool Collect(const FName& Id, int32& OutNewBalance) override;
};
