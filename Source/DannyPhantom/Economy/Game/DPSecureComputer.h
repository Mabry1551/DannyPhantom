#pragma once

#include "CoreMinimal.h"
#include "Economy/Game/DPShopCounter.h"
#include "DPSecureComputer.generated.h"

class UBillboardComponent;

/**
 * The Fentons' secure computer in the lab. Place it on the lab computer.
 * During the "upload Technus" step (Interact with UploadTag) the interact button uploads him; that step sets the
 * UpgradesUnlocked flag, and from then on the same button opens the upgrades menu (the Shop data asset).
 * Before that it does nothing and shows no prompt.
 */
UCLASS()
class DANNYPHANTOM_API ADPSecureComputer : public ADPShopCounter
{
	GENERATED_BODY()

public:
	ADPSecureComputer();

	/** The mission step tag for the upload (an Interact step). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secure Computer")
	FName UploadTag = TEXT("M11_Upload");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secure Computer")
	FText UploadPrompt = NSLOCTEXT("DP", "UploadTechnus", "Upload Technus");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secure Computer")
	FText UpgradesPrompt = NSLOCTEXT("DP", "UpgradesPrompt", "Upgrades");

protected:
	virtual void BeginPlay() override;
	virtual void HandleUsed(AActor* Interactor) override;

private:
	void Refresh();
	bool IsUploadStep() const;
	FTimerHandle RefreshTimer;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> EditorIcon;
#endif
};
