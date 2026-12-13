#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EcoShopMenuWidget.generated.h"

class UBorder;
class UEcoShopData;
class UTextBlock;
class UVerticalBox;

/**
 * The buy menu, built in code: shop name and greeting, the items with prices, a description of the highlighted one,
 * your money and a message line. The game is paused while it is open.
 * Controller: stick or D-pad to move, bottom face button to buy, right face button to leave.
 * Keyboard: arrows or W/S, Enter or E to buy, Esc to leave. Mouse: point, click to buy, right click to leave.
 */
UCLASS()
class DANNYPHANTOM_API UEcoShopMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UEcoShopMenuWidget* Open(APlayerController* Player, UEcoShopData* InShop);
	static bool IsAnyOpen();

	UFUNCTION(BlueprintCallable, Category = "Shop")
	void Close();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void BuildTree();
	void Refresh();
	void Move(int32 Step);
	void Buy();
	int32 RowUnder(const FVector2D& ScreenPosition) const;
	void Restore();

	UPROPERTY(Transient)
	TObjectPtr<UEcoShopData> Shop;

	/** Indices into Shop->Items of the items on offer, in menu order. */
	TArray<int32> Offered;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Rows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowNames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowPrices;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DescText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;

	int32 Selected = 0;
	double OpenedAt = 0.0;
	bool bRestored = false;

	static TWeakObjectPtr<UEcoShopMenuWidget> Current;
};
