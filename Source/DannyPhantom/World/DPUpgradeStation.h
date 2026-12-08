#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/DPTypes.h"
#include "DPUpgradeStation.generated.h"

class UStaticMeshComponent;

/**
 * An upgrade station. A zone station works once its zone is Peaceful and upgrades that zone's power(s).
 * The Fenton Works station (bIsFentonWorksStation) always works and upgrades the base powers.
 * Call TryUpgrade from the station's interaction (e.g. a widget opened with IA_Interact).
 */
UCLASS()
class DANNYPHANTOM_API ADPUpgradeStation : public AActor
{
	GENERATED_BODY()

public:
	ADPUpgradeStation();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade Station")
	bool bIsFentonWorksStation = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade Station", meta = (EditCondition = "!bIsFentonWorksStation"))
	EDPZone Zone = EDPZone::SchoolArea;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Upgrade Station")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UFUNCTION(BlueprintPure, Category = "Upgrade Station")
	bool IsStationActive() const;

	/** Powers this station can upgrade (unlocked or not). */
	UFUNCTION(BlueprintPure, Category = "Upgrade Station")
	TArray<EDPPower> GetStationPowers() const;

	UFUNCTION(BlueprintPure, Category = "Upgrade Station")
	bool CanUpgrade(EDPPower Power) const;

	UFUNCTION(BlueprintCallable, Category = "Upgrade Station")
	bool TryUpgrade(EDPPower Power);
};
