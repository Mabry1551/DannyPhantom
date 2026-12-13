#pragma once

#include "CoreMinimal.h"
#include "FitTypes.generated.h"

class UAnimationAsset;
class UMaterialInterface;
class USkeletalMesh;

/** How an outfit becomes available. Flag and Bought both wait for a flag; they only differ in the hint shown. */
UENUM(BlueprintType)
enum class EFitUnlock : uint8
{
	Free,
	Flag,
	Bought
};

/** One material put on one slot of the body mesh. */
USTRUCT(BlueprintType)
struct FFitMaterialSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	int32 SlotIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftObjectPtr<UMaterialInterface> Material;
};

/** A separate piece of clothing that follows the body's skeleton (head, top, legs, shoes, accessory ...). */
USTRUCT(BlueprintType)
struct FFitPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FName Slot;

	/** Must be skinned to the same skeleton as the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Optional: materials for the part, by slot. Empty = the mesh's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;
};

/** One form the character can be in (e.g. human, ghost). The game registers these. */
USTRUCT(BlueprintType)
struct FFitFormInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FName Form;

	/** Name of the tab in the wardrobe. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FText Label;

	/** The body this form normally uses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftObjectPtr<USkeletalMesh> BaseMesh;

	/** A standing animation for the wardrobe preview. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftObjectPtr<UAnimationAsset> PreviewAnimation;
};

/** What the outfit system remembers. Save this with the rest of the game's progress. */
USTRUCT(BlueprintType)
struct FFitSaveData
{
	GENERATED_BODY()

	/** Form name -> id of the outfit worn in that form. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Outfit")
	TMap<FName, FName> Equipped;
};
