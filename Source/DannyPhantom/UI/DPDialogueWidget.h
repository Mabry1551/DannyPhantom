#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DPDialogueWidget.generated.h"

class UTextBlock;
class UImage;
class UBorder;

/** Bottom-of-screen dialogue box (speaker, line, portrait). Built in code, no widget Blueprint needed. */
UCLASS()
class DANNYPHANTOM_API UDPDialogueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLine(const FText& Speaker, const FText& Line, UTexture2D* Portrait);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpeakerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LineText;

	UPROPERTY(Transient)
	TObjectPtr<UImage> PortraitImage;
};
