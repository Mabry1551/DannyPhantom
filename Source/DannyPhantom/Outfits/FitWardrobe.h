#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FitWardrobe.generated.h"

/**
 * A place in a level where outfits can be changed. Call OpenWardrobe to show the menu.
 * How the player triggers it (an interact prompt, a trigger, a key) is up to the game: see the game-side wardrobe.
 */
UCLASS(Blueprintable)
class DANNYPHANTOM_API AFitWardrobe : public AActor
{
	GENERATED_BODY()

public:
	AFitWardrobe();

	/** The tab the menu opens on (a form name). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfits")
	FName StartForm;

	UFUNCTION(BlueprintCallable, Category = "Outfits")
	void OpenWardrobe(APlayerController* Player);
};
