#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FitWardrobeMenuWidget.generated.h"

class ACameraActor;
class ASkeletalMeshActor;
class UBorder;
class UFitOutfitData;
class UImage;
class UTextBlock;

/**
 * The wardrobe menu, built in code: one tab per form, the outfits for that form (locked ones greyed, with how to
 * unlock them), and a live preview: the character is replaced by a stand-in wearing the highlighted outfit and the
 * camera turns to face it. Closing puts the camera, the character and the controls back exactly.
 * Controller: stick or D-pad up/down to choose, left/right or the bumpers to change tab, bottom button to wear, right button to leave.
 * Keyboard: arrows or W/S, A/D or Q/E for tabs, Enter or E to wear, Esc to leave. Mouse: point and click; right click leaves.
 */
UCLASS()
class DANNYPHANTOM_API UFitWardrobeMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UFitWardrobeMenuWidget* Open(APlayerController* Player, FName StartForm);
	static bool IsAnyOpen();

	UFUNCTION(BlueprintCallable, Category = "Outfits")
	void Close();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	static const int32 MaxRows = 12;

	void BuildTree();
	void Refresh();
	void MoveRow(int32 Step);
	void MoveTab(int32 Step);
	void Wear();
	void StartPreview();
	void UpdatePreview();
	void Restore();
	int32 RowUnder(const FVector2D& ScreenPosition) const;
	int32 TabUnder(const FVector2D& ScreenPosition) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UFitOutfitData>> Shown;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Rows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> RowSwatches;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowNames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowStates;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Tabs;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TabLabels;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DescText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(Transient)
	TObjectPtr<ASkeletalMeshActor> Preview;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	int32 Tab = 0;
	int32 Selected = 0;
	double OpenedAt = 0.0;
	bool bRestored = false;
	bool bPawnWasHidden = false;

	static TWeakObjectPtr<UFitWardrobeMenuWidget> Current;
};
