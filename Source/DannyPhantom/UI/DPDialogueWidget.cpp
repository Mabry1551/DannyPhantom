#include "UI/DPDialogueWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UDPDialogueWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UDPDialogueWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.02f, 0.82f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PanelSlot->SetPosition(FVector2D(0.f, -40.f));
		PanelSlot->SetSize(FVector2D(1100.f, 190.f));
	}

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	Panel->SetContent(Row);

	USizeBox* PortraitBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PortraitBox"));
	PortraitBox->SetWidthOverride(150.f);
	PortraitBox->SetHeightOverride(150.f);
	PortraitImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Portrait"));
	PortraitBox->SetContent(PortraitImage);
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(PortraitBox))
	{
		S->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
		S->SetVerticalAlignment(VAlign_Center);
	}

	UVerticalBox* Texts = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Texts"));
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Texts))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	SpeakerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Speaker"));
	SpeakerText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 24));
	SpeakerText->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.f, 0.45f)));
	Texts->AddChildToVerticalBox(SpeakerText);

	LineText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Line"));
	LineText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 21));
	LineText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = Texts->AddChildToVerticalBox(LineText))
	{
		S->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
}

void UDPDialogueWidget::SetLine(const FText& Speaker, const FText& Line, UTexture2D* Portrait)
{
	TakeWidget();
	if (SpeakerText) { SpeakerText->SetText(Speaker); }
	if (LineText) { LineText->SetText(Line); }
	if (PortraitImage)
	{
		if (Portrait)
		{
			PortraitImage->SetBrushFromTexture(Portrait);
			PortraitImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			PortraitImage->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}
