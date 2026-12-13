#pragma once

#include "CoreMinimal.h"
#include "World/DPPickupBase.h"
#include "DPMoneyPickup.generated.h"

/** A coin lying about. Walk or fly through it once per save for Amount money. Stand-in look: a spinning, bobbing gold disc. */
UCLASS()
class DANNYPHANTOM_API ADPMoneyPickup : public ADPPickupBase
{
	GENERATED_BODY()

public:
	ADPMoneyPickup();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Amount = 10;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual bool IsAlreadyCollected(const FName& Id) const override;
	virtual bool Collect(const FName& Id, int32& OutNewBalance) override;

private:
	float Age = 0.f;
};
