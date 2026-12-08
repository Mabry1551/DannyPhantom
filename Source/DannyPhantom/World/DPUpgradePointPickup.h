#pragma once

#include "CoreMinimal.h"
#include "World/DPPickupBase.h"
#include "DPUpgradePointPickup.generated.h"

/** A hidden upgrade-point spot. Glowing sphere stand-in until a real model or effect exists. */
UCLASS()
class DANNYPHANTOM_API ADPUpgradePointPickup : public ADPPickupBase
{
	GENERATED_BODY()

public:
	ADPUpgradePointPickup();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Points = 1;

protected:
	virtual bool IsAlreadyCollected(const FName& Id) const override;
	virtual bool Collect(const FName& Id, int32& OutNewBalance) override;
};
