#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Outfits/FitTypes.h"
#include "FitOutfitData.generated.h"

class UTexture2D;

/**
 * One outfit. Either a whole body model (WholeMesh), or materials put on the normal body (Materials),
 * or separate clothing parts that follow the body (Parts) - or a mix. Everything must use the same skeleton as
 * the body of the form it is for. Make one of these per outfit and put it anywhere under /Game/Outfits.
 */
UCLASS(BlueprintType)
class DANNYPHANTOM_API UFitOutfitData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Saved name. Leave empty to use the asset's own name. Do not change it once players have saves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FName OutfitId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit", meta = (MultiLine = true))
	FText Description;

	/** Optional picture for the list. Without one, a square of Swatch is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FLinearColor Swatch = FLinearColor(0.6f, 0.6f, 0.6f);

	/** Which form wears it (the game's form names, e.g. Human or Ghost). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FName Form;

	/** The outfit worn when nothing else has been chosen for this form. One per form. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	bool bIsDefault = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	int32 SortOrder = 100;

	/** A complete body model that replaces the normal one. Same skeleton as the normal body, or it is refused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<USkeletalMesh> WholeMesh;

	/** Materials put on the body's material slots (colour variants). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<FFitMaterialSlot> Materials;

	/** Separate clothing pieces that follow the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<FFitPart> Parts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock")
	EFitUnlock Unlock = EFitUnlock::Free;

	/** For Flag and Bought: the flag that unlocks it. The game decides what a flag name means. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock")
	FName UnlockFlag;

	/** Shown while locked, e.g. "Sold at the beach shack". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock")
	FText UnlockHint;

	/** Optional extra line, for display only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FText StatNote;

	FName ResolvedId() const { return OutfitId.IsNone() ? GetFName() : OutfitId; }
};
