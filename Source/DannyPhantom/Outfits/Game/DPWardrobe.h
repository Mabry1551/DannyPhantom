#pragma once

#include "CoreMinimal.h"
#include "Outfits/FitWardrobe.h"
#include "DPWardrobe.generated.h"

class UDPInteractableComponent;
class UStaticMeshComponent;

/**
 * The wardrobe for this game: walk up as Danny Fenton and use the interact button. It does not open for the ghost
 * boy, and it steps aside while a mission step needs the interact button nearby. Has a simple stand-in cabinet shape.
 */
UCLASS()
class DANNYPHANTOM_API ADPWardrobe : public AFitWardrobe
{
	GENERATED_BODY()

public:
	ADPWardrobe();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Outfits")
	TObjectPtr<UStaticMeshComponent> Cabinet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Outfits")
	TObjectPtr<UDPInteractableComponent> Interactable;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);
};
