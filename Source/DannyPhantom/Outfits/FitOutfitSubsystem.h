#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Outfits/FitTypes.h"
#include "FitOutfitSubsystem.generated.h"

class UFitOutfitData;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

DECLARE_DELEGATE_RetVal_OneParam(bool, FFitFlagQuery, FName);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FFitMaterialApplied, USkeletalMeshComponent*, int32, UMaterialInstanceDynamic*);
DECLARE_MULTICAST_DELEGATE(FFitEquippedChanged);

/**
 * Outfits: knows every outfit in the project, which are unlocked, and which one is worn in each form, and can put
 * an outfit onto a skeletal mesh. It knows nothing about any particular game: the game registers its forms,
 * answers what a flag means (OnQueryFlag), saves GetData() with its progress and decides when to call ApplyTo.
 */
UCLASS()
class DANNYPHANTOM_API UFitOutfitSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UFitOutfitSubsystem* Get(const UObject* WorldContextObject);

	/** Adds or replaces a form. */
	void RegisterForm(const FFitFormInfo& Info);
	const TArray<FFitFormInfo>& GetForms() const { return Forms; }
	const FFitFormInfo* FindForm(FName Form) const;

	/** Looks through the project for outfit assets again. */
	UFUNCTION(BlueprintCallable, Category = "Outfits")
	void RefreshList();

	UFUNCTION(BlueprintCallable, Category = "Outfits")
	TArray<UFitOutfitData*> GetOutfitsForForm(FName Form);

	UFUNCTION(BlueprintCallable, Category = "Outfits")
	UFitOutfitData* FindOutfit(FName OutfitId);

	UFUNCTION(BlueprintCallable, Category = "Outfits")
	bool IsUnlocked(const UFitOutfitData* Outfit) const;

	/** The outfit worn in this form: the chosen one if still unlocked, else the form's default. */
	UFUNCTION(BlueprintCallable, Category = "Outfits")
	UFitOutfitData* GetEquipped(FName Form);

	/** Chooses an outfit for a form. False if it is locked or unknown. */
	UFUNCTION(BlueprintCallable, Category = "Outfits")
	bool Equip(FName Form, FName OutfitId);

	/** Puts an outfit on a body. Form (optional) lets a whole-model outfit be undone by going back to the form's normal body. */
	bool ApplyTo(USkeletalMeshComponent* Body, const UFitOutfitData* Outfit, const FFitFormInfo* Form);

	/** True if the body already shows this outfit (same model, same materials, same parts). */
	bool IsWearing(const USkeletalMeshComponent* Body, const UFitOutfitData* Outfit, const FFitFormInfo* Form) const;

	const FFitSaveData& GetData() const { return Data; }
	void SetData(const FFitSaveData& InData);

	/** The game answers: is this flag set? */
	FFitFlagQuery OnQueryFlag;

	/** Called for every material the system puts on a body, so the game can keep its own references in step. */
	FFitMaterialApplied OnMaterialApplied;

	FFitEquippedChanged OnEquippedChanged;

private:
	static void RemoveParts(USkeletalMeshComponent* Body);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UFitOutfitData>> Outfits;

	TArray<FFitFormInfo> Forms;
	FFitSaveData Data;
	bool bListed = false;
};
