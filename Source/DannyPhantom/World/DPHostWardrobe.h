#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPHostWardrobe.generated.h"

class UDPInteractableComponent;
class UMaterialInterface;

/**
 * A wardrobe in someone's house. While Danny is overshadowing its owner (an actor tagged Owner:<Owner>), the interact
 * button changes their clothes to the next outfit in the list (materials for the body's first slot).
 * With no outfits listed it says there is nothing to wear yet.
 */
UCLASS()
class DANNYPHANTOM_API ADPHostWardrobe : public AActor
{
	GENERATED_BODY()

public:
	ADPHostWardrobe();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wardrobe")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Whose wardrobe it is (e.g. Paulina). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wardrobe")
	FName OwnerName;

	/** Their outfits: each one goes on the first material slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wardrobe")
	TArray<TObjectPtr<UMaterialInterface>> Outfits;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleUsed(AActor* Interactor);

	void Refresh();
	FTimerHandle RefreshTimer;
	int32 Next = 0;
};
