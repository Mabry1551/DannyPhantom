#include "UI/DPMissionHudWidget.h"
#include "UI/DPTownMapWidget.h"
#include "Audio/SndGameSound.h"

#include "Combat/DPCombatSubsystem.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPMissionSubsystem.h"
#include "Core/DPSecretSubsystem.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor MarkerGreen(0.35f, 1.f, 0.45f, 0.95f);
	const float MarkerHeight = 60.f;     // cm above the target's origin
	const float EdgeMargin = 56.f;       // px kept clear at the screen edge
}

TSharedRef<SWidget> UDPMissionHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UDPMissionHudWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// boss bar: name, a wide bar and phase pips, above everything else at the top middle
	BossBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BossBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(BossBox))
	{
		S->SetAnchors(FAnchors(0.5f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(FVector2D(0.f, 18.f));
		S->SetAutoSize(true);
	}
	BossName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossName"));
	BossName->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
	BossName->SetShadowOffset(FVector2D(1.5f, 1.5f));
	BossName->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* VS = BossBox->AddChildToVerticalBox(BossName)) { VS->SetHorizontalAlignment(HAlign_Center); }
	USizeBox* BossSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BossSize"));
	BossSize->SetWidthOverride(520.f);
	BossSize->SetHeightOverride(16.f);
	BossBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BossBar"));
	BossBar->SetFillColorAndOpacity(FLinearColor(0.9f, 0.12f, 0.1f));
	BossSize->SetContent(BossBar);
	if (UVerticalBoxSlot* VS = BossBox->AddChildToVerticalBox(BossSize)) { VS->SetHorizontalAlignment(HAlign_Center); VS->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f)); }
	UHorizontalBox* PipRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BossPips"));
	for (int32 i = 0; i < 4; ++i)
	{
		BossPip[i] = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("BossPip%d"), i));
		BossPip[i]->SetDesiredSizeOverride(FVector2D(12.f, 12.f));
		BossPip[i]->SetRenderTransformAngle(45.f);
		if (UHorizontalBoxSlot* HS = PipRow->AddChildToHorizontalBox(BossPip[i])) { HS->SetPadding(FMargin(7.f, 0.f)); }
	}
	if (UVerticalBoxSlot* VS = BossBox->AddChildToVerticalBox(PipRow)) { VS->SetHorizontalAlignment(HAlign_Center); }
	BossBox->SetVisibility(ESlateVisibility::Collapsed);

	// Ghost Sense: one small mark that slides round a ring at the middle of the screen
	SenseMark = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SenseMark"));
	SenseMark->SetDesiredSizeOverride(FVector2D(16.f, 16.f));
	SenseMark->SetRenderTransformAngle(45.f);
	SenseMark->SetColorAndOpacity(FLinearColor(0.45f, 0.9f, 1.f, 0.9f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(SenseMark))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}
	SenseMark->SetVisibility(ESlateVisibility::Collapsed);

	// someone can see Danny: an eye at the top right (the Tracked meter sits under it)
	SeenEye = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SeenEye"));
	if (UTexture2D* EyeTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Textures/T_SeenEye.T_SeenEye"))) { SeenEye->SetBrushFromTexture(EyeTex); }
	SeenEye->SetDesiredSizeOverride(FVector2D(64.f, 40.f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(SeenEye))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(1.f, 0.f));
		S->SetPosition(FVector2D(-40.f, 50.f));
		S->SetAutoSize(true);
	}
	SeenEye->SetVisibility(ESlateVisibility::Collapsed);

	// Tracked meter, top right
	TrackedBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TrackedBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TrackedBox))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(1.f, 0.f));
		S->SetPosition(FVector2D(-40.f, 120.f));
		S->SetAutoSize(true);
	}
	UTextBlock* TrackedLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TrackedLabel"));
	TrackedLabel->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 13));
	TrackedLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.35f, 0.3f)));
	TrackedLabel->SetShadowOffset(FVector2D(1.f, 1.f));
	TrackedLabel->SetText(NSLOCTEXT("DP", "Tracked", "TRACKED"));
	if (UVerticalBoxSlot* VS = TrackedBox->AddChildToVerticalBox(TrackedLabel)) { VS->SetHorizontalAlignment(HAlign_Right); }
	USizeBox* TrackedSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TrackedSize"));
	TrackedSize->SetWidthOverride(150.f);
	TrackedSize->SetHeightOverride(10.f);
	TrackedBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("TrackedBar"));
	TrackedBar->SetFillColorAndOpacity(FLinearColor(1.f, 0.2f, 0.15f));
	TrackedSize->SetContent(TrackedBar);
	TrackedBox->AddChildToVerticalBox(TrackedSize);
	TrackedBox->SetVisibility(ESlateVisibility::Collapsed);

	ObjectiveBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ObjectiveBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(ObjectiveBox))
	{
		S->SetAnchors(FAnchors(0.f, 0.f));
		S->SetPosition(FVector2D(40.f, 40.f));
		S->SetAutoSize(true);
	}
	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	TitleText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 22));
	TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.f, 0.45f)));
	TitleText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	TitleText->SetAutoWrapText(true);
	TitleText->SetWrapTextAt(560.f);
	ObjectiveBox->AddChildToVerticalBox(TitleText);
	ObjectiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Objective"));
	ObjectiveText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
	ObjectiveText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	ObjectiveText->SetAutoWrapText(true);       // long steps fold onto a second line instead of running across the screen
	ObjectiveText->SetWrapTextAt(560.f);
	ObjectiveBox->AddChildToVerticalBox(ObjectiveText);

	PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Prompt"));
	PromptText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 20));
	PromptText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	PromptText->SetJustification(ETextJustify::Center);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PromptText))
	{
		S->SetAnchors(FAnchors(0.5f, 0.68f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}

	// objective marker: a green diamond with the distance under it
	MarkerBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MarkerBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(MarkerBox))
	{
		S->SetAnchors(FAnchors(0.f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.25f));
		S->SetAutoSize(true);
	}
	UImage* Diamond = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MarkerDiamond"));
	Diamond->SetDesiredSizeOverride(FVector2D(18.f, 18.f));
	Diamond->SetColorAndOpacity(MarkerGreen);
	Diamond->SetRenderTransformAngle(45.f);
	if (UVerticalBoxSlot* VS = MarkerBox->AddChildToVerticalBox(Diamond))
	{
		VS->SetHorizontalAlignment(HAlign_Center);
	}
	DistanceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MarkerDistance"));
	DistanceText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 14));
	DistanceText->SetColorAndOpacity(FSlateColor(MarkerGreen));
	DistanceText->SetShadowOffset(FVector2D(1.f, 1.f));
	DistanceText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* VS = MarkerBox->AddChildToVerticalBox(DistanceText))
	{
		VS->SetHorizontalAlignment(HAlign_Center);
		VS->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	MarkerBox->SetVisibility(ESlateVisibility::Collapsed);

	SkipText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SkipHint"));
	SkipText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 16));
	SkipText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	SkipText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.8f)));
	SkipText->SetText(NSLOCTEXT("DP", "SkipCutscene", "Press E to skip"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(SkipText))
	{
		S->SetAnchors(FAnchors(1.f, 1.f));
		S->SetAlignment(FVector2D(1.f, 1.f));
		S->SetPosition(FVector2D(-40.f, -40.f));
		S->SetAutoSize(true);
	}
	SkipText->SetVisibility(ESlateVisibility::Collapsed);

	// game tip: a dark box at the top middle with a green heading
	TipBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TipBox"));
	TipBox->SetBrushColor(FLinearColor(0.02f, 0.05f, 0.03f, 0.85f));
	TipBox->SetBrushColor(FLinearColor(0.01f, 0.03f, 0.02f, 0.94f));
	TipBox->SetPadding(FMargin(48.f, 32.f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TipBox))
	{
		S->SetAnchors(FAnchors(0.5f, 0.45f));          // the middle of the screen: the game stops while it is up
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}
	SetIsFocusable(true);
	UVerticalBox* TipLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TipLines"));
	TipBox->SetContent(TipLines);
	UTextBlock* TipHead = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipHead"));
	TipHead->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 30));
	TipHead->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.f, 0.45f)));
	TipHead->SetText(NSLOCTEXT("DP", "TipHead", "GAME TIP"));
	TipLines->AddChildToVerticalBox(TipHead);
	TipText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipText"));
	TipText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 24));
	TipText->SetAutoWrapText(true);
	TipText->SetWrapTextAt(900.f);
	if (UVerticalBoxSlot* VS = TipLines->AddChildToVerticalBox(TipText))
	{
		VS->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	TipContinue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipContinue"));
	TipContinue->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
	TipContinue->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.75f)));
	if (UVerticalBoxSlot* VS = TipLines->AddChildToVerticalBox(TipContinue))
	{
		VS->SetHorizontalAlignment(HAlign_Right);
		VS->SetPadding(FMargin(0.f, 22.f, 0.f, 0.f));
	}
	TipBox->SetVisibility(ESlateVisibility::Collapsed);

	// call-out: one big line and a small one under it
	CalloutBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CalloutBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(CalloutBox))
	{
		S->SetAnchors(FAnchors(0.5f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(FVector2D(0.f, 230.f));       // moved each frame by KeepApart()
		S->SetAutoSize(true);
	}
	CalloutBig = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CalloutBig"));
	CalloutBig->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 40));
	CalloutBig->SetShadowOffset(FVector2D(3.f, 3.f));
	CalloutBig->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	CalloutBig->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* VS = CalloutBox->AddChildToVerticalBox(CalloutBig)) { VS->SetHorizontalAlignment(HAlign_Center); }
	CalloutSmall = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CalloutSmall"));
	CalloutSmall->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
	CalloutSmall->SetShadowOffset(FVector2D(1.5f, 1.5f));
	CalloutSmall->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* VS = CalloutBox->AddChildToVerticalBox(CalloutSmall)) { VS->SetHorizontalAlignment(HAlign_Center); }
	CalloutBox->SetVisibility(ESlateVisibility::Collapsed);

	// "caught" notice: covers the whole screen
	// money: bottom right, clear of everything else on screen; a "+25" line floats up from it when money comes in
	MoneyBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MoneyBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(MoneyBox))
	{
		S->SetAnchors(FAnchors(1.f, 1.f));
		S->SetAlignment(FVector2D(1.f, 1.f));
		S->SetPosition(FVector2D(-40.f, -36.f));
		S->SetAutoSize(true);
	}
	MoneyFloat = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MoneyFloat"));
	MoneyFloat->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
	MoneyFloat->SetShadowOffset(FVector2D(1.5f, 1.5f));
	MoneyFloat->SetJustification(ETextJustify::Right);
	if (UVerticalBoxSlot* VS = MoneyBox->AddChildToVerticalBox(MoneyFloat)) { VS->SetHorizontalAlignment(HAlign_Right); }
	MoneyFloat->SetRenderOpacity(0.f);
	MoneyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MoneyText"));
	MoneyText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 24));
	MoneyText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.86f, 0.3f)));
	MoneyText->SetShadowOffset(FVector2D(2.f, 2.f));
	MoneyText->SetRenderTransformPivot(FVector2D(1.f, 1.f));
	if (UVerticalBoxSlot* VS = MoneyBox->AddChildToVerticalBox(MoneyText)) { VS->SetHorizontalAlignment(HAlign_Right); }
	MoneyBox->SetVisibility(ESlateVisibility::Collapsed);

	CaughtBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CaughtBox"));
	CaughtBox->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.88f));
	CaughtBox->SetHorizontalAlignment(HAlign_Center);
	CaughtBox->SetVerticalAlignment(VAlign_Center);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(CaughtBox))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
		S->SetZOrder(50);
	}
	UVerticalBox* CaughtLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CaughtLines"));
	CaughtBox->SetContent(CaughtLines);
	CaughtTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CaughtTitle"));
	CaughtTitle->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 54));
	CaughtTitle->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.2f, 0.15f)));
	CaughtTitle->SetShadowOffset(FVector2D(3.f, 3.f));
	CaughtTitle->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* VS = CaughtLines->AddChildToVerticalBox(CaughtTitle)) { VS->SetHorizontalAlignment(HAlign_Center); }
	CaughtLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CaughtLine"));
	CaughtLine->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 24));
	CaughtLine->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* VS = CaughtLines->AddChildToVerticalBox(CaughtLine)) { VS->SetHorizontalAlignment(HAlign_Center); VS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f)); }
	CaughtBox->SetVisibility(ESlateVisibility::Collapsed);

	// the two powers in hand (attack mode only)
	PowerBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PowerBox"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PowerBox))
	{
		S->SetAnchors(FAnchors(0.f, 0.f));
		S->SetPosition(FVector2D(40.f, 130.f));
		S->SetAutoSize(true);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("PowerFrame%d"), i));
		Frame->SetBrushColor(i == 0 ? FLinearColor(0.1f, 0.6f, 0.15f, 0.9f) : FLinearColor(0.1f, 0.35f, 0.7f, 0.9f));       // green = attack, blue = defence
		Frame->SetPadding(FMargin(3.f));
		if (UHorizontalBoxSlot* HS = PowerBox->AddChildToHorizontalBox(Frame)) { HS->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f)); }
		UBorder* Back = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("PowerBack%d"), i));
		Back->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.03f, 0.9f));
		Back->SetPadding(FMargin(2.f));
		Frame->SetContent(Back);
		UVerticalBox* Inside = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("PowerInside%d"), i));
		Back->SetContent(Inside);
		PowerImage[i] = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("PowerImage%d"), i));
		PowerImage[i]->SetDesiredSizeOverride(FVector2D(52.f, 52.f));
		Inside->AddChildToVerticalBox(PowerImage[i]);
		PowerLabel[i] = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("PowerLabel%d"), i));
		PowerLabel[i]->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
		PowerLabel[i]->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* VS = Inside->AddChildToVerticalBox(PowerLabel[i])) { VS->SetHorizontalAlignment(HAlign_Center); }
	}
	PowerBox->SetVisibility(ESlateVisibility::Collapsed);
}

FString UDPMissionHudWidget::TexturePathFor(const FString& PowerName, bool& bDefensive)
{
	const FString N = PowerName.ToLower().Replace(TEXT(" "), TEXT(""));
	bDefensive = N.Contains(TEXT("shield")) || N.Contains(TEXT("invis")) || N.Contains(TEXT("intang")) || N.Contains(TEXT("intag"));
	if (N.Contains(TEXT("icebeam"))) { return TEXT("/Game/Artwork/IceBeam.IceBeam"); }
	if (N.Contains(TEXT("spike"))) { return TEXT("/Game/Artwork/IceSpikes.IceSpikes"); }
	if (N.Contains(TEXT("beam"))) { return TEXT("/Game/Artwork/Beam.Beam"); }
	if (N.Contains(TEXT("orb")) || N.Contains(TEXT("ball"))) { return TEXT("/Game/Artwork/GlowingGreenOrb.GlowingGreenOrb"); }
	if (N.Contains(TEXT("shield"))) { return TEXT("/Game/Artwork/ShieldSprite.ShieldSprite"); }
	if (N.Contains(TEXT("invis"))) { return TEXT("/Game/Artwork/danny/InvisibleSprite.InvisibleSprite"); }
	if (N.Contains(TEXT("intang")) || N.Contains(TEXT("intag"))) { return TEXT("/Game/Artwork/danny/IntagibleSprite.IntagibleSprite"); }
	return FString();
}

void UDPMissionHudWidget::SetPowerSlot(int32 Index, const FString& PowerName)
{
	if (PowerShown[Index] == PowerName || !PowerImage[Index] || !PowerLabel[Index])
	{
		return;
	}
	PowerShown[Index] = PowerName;
	bool bUnused = false;
	const FString Path = TexturePathFor(PowerName, bUnused);
	UTexture2D* Texture = nullptr;
	if (!Path.IsEmpty())
	{
		TObjectPtr<UTexture2D>& Cached = PowerTextures.FindOrAdd(Path);
		if (!Cached) { Cached = LoadObject<UTexture2D>(nullptr, *Path); }
		Texture = Cached;
	}
	if (Texture)
	{
		PowerImage[Index]->SetBrushFromTexture(Texture, false);
		PowerImage[Index]->SetDesiredSizeOverride(FVector2D(52.f, 52.f));
		PowerImage[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
		PowerLabel[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		// no picture for this one yet: show its name in the box
		PowerImage[Index]->SetVisibility(ESlateVisibility::Collapsed);
		PowerLabel[Index]->SetText(FText::FromString(PowerName.IsEmpty() ? FString(TEXT("-")) : PowerName));
		PowerLabel[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UDPMissionHudWidget::UpdatePowerIcons(float DeltaTime)
{
	if (!PowerBox)
	{
		return;
	}
	PowerTimer -= DeltaTime;
	if (PowerTimer > 0.f)
	{
		return;
	}
	PowerTimer = 0.15f;
	const APawn* Pawn = GetOwningPlayerPawn();
	const FBoolProperty* Fight = Pawn ? FindFProperty<FBoolProperty>(Pawn->GetClass(), TEXT("isFightModeActive?")) : nullptr;
	const bool bShow = Fight && Fight->GetPropertyValue_InContainer(Pawn) && !bCutsceneMode;
	PowerBox->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		return;
	}
	// the power picked on the wheel (the player Blueprint keeps one: "PowerList")
	FString Picked;
	if (const FProperty* P = FindFProperty<FProperty>(Pawn->GetClass(), TEXT("PowerList")))
	{
		const UEnum* Enum = nullptr;
		int64 Value = 0;
		if (const FByteProperty* B = CastField<FByteProperty>(P)) { Enum = B->Enum; Value = B->GetPropertyValue_InContainer(Pawn); }
		else if (const FEnumProperty* E = CastField<FEnumProperty>(P)) { Enum = E->GetEnum(); Value = E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Pawn)); }
		if (Enum) { Picked = Enum->GetDisplayNameTextByValue(Value).ToString(); }
	}
	bool bDefensive = false;
	TexturePathFor(Picked, bDefensive);
	if (!Picked.IsEmpty())
	{
		(bDefensive ? LastDefensive : LastOffensive) = Picked;
	}
	LastDefensive = UDPCombatSubsystem::GetDefensiveSlotName();      // the real second slot
	SetPowerSlot(0, LastOffensive);
	SetPowerSlot(1, LastDefensive);

	// sit just to the right of the player Blueprint's health bar, wherever that HUD puts it
	const FObjectProperty* HudProp = FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("WB_HUD_REF"));
	const UUserWidget* Hud = HudProp ? Cast<UUserWidget>(HudProp->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	const UWidget* Bar = (Hud && Hud->WidgetTree) ? Hud->WidgetTree->FindWidget(TEXT("HealthBar")) : nullptr;
	if (Bar && Bar->GetCachedGeometry().GetLocalSize().X > 1.f)
	{
		FVector2D Pixel, InViewport;
		const FGeometry& G = Bar->GetCachedGeometry();
		USlateBlueprintLibrary::LocalToViewport(GetWorld(), G, FVector2D(G.GetLocalSize().X + 14.f, -8.f), Pixel, InViewport);
		if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(PowerBox->Slot)) { S->SetPosition(InViewport); }
		bPowerBesideBar = true;
	}
	else
	{
		bPowerBesideBar = false;
	}
}

void UDPMissionHudWidget::SetCaught(const FText& Title, const FText& Line)
{
	TakeWidget();
	if (CaughtBox && CaughtTitle && CaughtLine)
	{
		CaughtTitle->SetText(Title);
		CaughtLine->SetText(Line);
		CaughtBox->SetVisibility(Title.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UDPMissionHudWidget::ShowZoneBanner(const FText& Name, const FText& State, FLinearColor Colour)
{
	TakeWidget();
	UCanvasPanel* Root = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (!Root)
	{
		return;
	}
	if (!ZoneBox)
	{
		ZoneBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ZoneBox"));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(ZoneBox))
		{
			S->SetAnchors(FAnchors(0.f, 1.f));
			S->SetAlignment(FVector2D(0.f, 1.f));
			S->SetPosition(FVector2D(40.f, -40.f));
			S->SetAutoSize(true);
		}
		ZoneName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ZoneName"));
		ZoneName->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 24));
		ZoneName->SetShadowOffset(FVector2D(2.f, 2.f));
		ZoneBox->AddChildToVerticalBox(ZoneName);
		ZoneState = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ZoneState"));
		ZoneState->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 16));
		ZoneState->SetShadowOffset(FVector2D(1.5f, 1.5f));
		ZoneBox->AddChildToVerticalBox(ZoneState);
	}
	ZoneName->SetText(Name);
	ZoneState->SetText(State);
	ZoneState->SetColorAndOpacity(FSlateColor(Colour));
	ZoneTime = 4.5f;
	ZoneBox->SetRenderOpacity(1.f);
	ZoneBox->SetVisibility(bCutsceneMode ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::SetReputationNote(const FText& Line, bool bUp)
{
	TakeWidget();
	UCanvasPanel* Root = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (!Root)
	{
		return;
	}
	if (!RepNote)
	{
		// bottom right, just above the money
		RepNote = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RepNote"));
		RepNote->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 16));
		RepNote->SetShadowOffset(FVector2D(1.5f, 1.5f));
		RepNote->SetJustification(ETextJustify::Right);
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(RepNote))
		{
			S->SetAnchors(FAnchors(1.f, 1.f));
			S->SetAlignment(FVector2D(1.f, 1.f));
			S->SetPosition(FVector2D(-40.f, -112.f));
			S->SetAutoSize(true);
		}
	}
	RepNote->SetText(FText::Format(NSLOCTEXT("DP", "RepNote", "{0}  {1}"), FText::FromString(bUp ? TEXT("\u2191") : TEXT("\u2193")), Line));
	RepNote->SetColorAndOpacity(FSlateColor(bUp ? FLinearColor(0.55f, 1.f, 0.7f) : FLinearColor(1.f, 0.62f, 0.5f)));
	RepNoteTime = 3.5f;
	RepNote->SetRenderOpacity(1.f);
	RepNote->SetVisibility(bCutsceneMode ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::ShowTimeCard(const FText& Line, float Seconds)
{
	TakeWidget();
	UCanvasPanel* Root = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (!Root)
	{
		return;
	}
	if (!CardBox)
	{
		CardBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TimeCard"));
		CardBox->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 1.f));
		CardBox->SetHorizontalAlignment(HAlign_Center);
		CardBox->SetVerticalAlignment(VAlign_Center);
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(CardBox))
		{
			S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			S->SetOffsets(FMargin(0.f));
			S->SetZOrder(80);
		}
		CardText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TimeCardText"));
		CardText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 46));
		CardText->SetJustification(ETextJustify::Center);
		CardBox->SetContent(CardText);
	}
	CardText->SetText(Line);
	CardHold = FMath::Max(Seconds, 1.f);
	CardAge = 0.f;
	CardBox->SetRenderOpacity(0.f);
	CardBox->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::SetCallout(const FText& Big, const FText& Small, FLinearColor Colour)
{
	TakeWidget();
	if (!CalloutBox || !CalloutBig || !CalloutSmall)
	{
		return;
	}
	if (!Big.IsEmpty() && !Big.EqualTo(CalloutBig->GetText())) { UGameSoundLibrary::PlayGameSound(this, TEXT("CalloutShown")); }
	CalloutBig->SetText(Big);
	CalloutBig->SetColorAndOpacity(FSlateColor(Colour));
	CalloutSmall->SetText(Small);
	CalloutAge = 0.f;
	CalloutBox->SetVisibility(Big.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::ShowTip(const FText& Tip, float Seconds)
{
	TakeWidget();
	if (TipBox && TipText)
	{
		if (!Tip.IsEmpty() && !Tip.EqualTo(TipText->GetText())) { UGameSoundLibrary::PlayGameSound(this, TEXT("TipShown")); }
		TipText->SetText(Tip);
		TipTime = 0.f;                      // no timer: the player closes it
		if (bCutsceneMode || bTipModal) { bTipPending = true; }        // shown when the cutscene ends
		else { OpenModalTip(); }
	}
}

TWeakObjectPtr<UDPMissionHudWidget> UDPMissionHudWidget::TipOwner;

bool UDPMissionHudWidget::IsConfirmKey(const FKey& Key)
{
	return Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::E
		|| Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Virtual_Accept;
}

bool UDPMissionHudWidget::IsTipUp()
{
	const UDPMissionHudWidget* Hud = TipOwner.Get();
	return Hud && Hud->bTipModal && Hud->IsInViewport();
}

bool UDPMissionHudWidget::HandleKeyWhileTipUp(const FKeyEvent& Event)
{
	UDPMissionHudWidget* Hud = TipOwner.Get();
	if (!Hud || !Hud->bTipModal || !Hud->IsInViewport() || Event.IsRepeat() || !IsConfirmKey(Event.GetKey()))
	{
		return false;
	}
	if (FPlatformTime::Seconds() - Hud->TipOpenedAt > 0.4)        // a short moment so a held button does not skip it
	{
		Hud->CloseModalTip();
	}
	return true;
}

void UDPMissionHudWidget::OpenModalTip()
{
	APlayerController* PC = GetOwningPlayer();
	if (!TipBox || !PC)
	{
		return;
	}
	bTipPending = false;
	bTipModal = true;
	TipOwner = this;
	TipOpenedAt = FPlatformTime::Seconds();
	if (TipContinue)
	{
		TipContinue->SetText(UDPInputDeviceSubsystem::IsUsingGamepad(this) ? NSLOCTEXT("DP", "TipGoPad", "Press A to continue") : NSLOCTEXT("DP", "TipGoKeys", "Press Enter to continue"));
	}
	TipBox->SetVisibility(ESlateVisibility::Visible);
	bTipPausedGame = !UGameplayStatics::IsGamePaused(this);
	if (bTipPausedGame) { UGameplayStatics::SetGamePaused(this, true); }
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(TakeWidget());
	PC->SetInputMode(Mode);
	SetKeyboardFocus();
}

void UDPMissionHudWidget::CloseModalTip()
{
	if (!bTipModal)
	{
		return;
	}
	bTipModal = false;
	if (TipOwner.Get() == this) { TipOwner = nullptr; }
	if (TipBox) { TipBox->SetVisibility(ESlateVisibility::Collapsed); }
	if (bTipPausedGame) { UGameplayStatics::SetGamePaused(this, false); }
	bTipPausedGame = false;
	if (APlayerController* PC = GetOwningPlayer()) { PC->SetInputMode(FInputModeGameOnly()); }
	UGameSoundLibrary::PlayGameSound(this, TEXT("MenuConfirm"));
}

FReply UDPMissionHudWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!bTipModal)
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (IsConfirmKey(InKeyEvent.GetKey()) && FPlatformTime::Seconds() - TipOpenedAt > 0.4)        // a short moment so a held button does not skip it
	{
		CloseModalTip();
	}
	return FReply::Handled();               // nothing else reaches the game while the tip is up
}

FReply UDPMissionHudWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bTipModal && FPlatformTime::Seconds() - TipOpenedAt > 0.4)
	{
		CloseModalTip();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UDPMissionHudWidget::NativeDestruct()
{
	if (bTipModal && bTipPausedGame) { UGameplayStatics::SetGamePaused(this, false); }      // never leave the game frozen
	bTipModal = false;
	if (TipOwner.Get() == this) { TipOwner = nullptr; }
	Super::NativeDestruct();
}

void UDPMissionHudWidget::SetObjective(const FText& Title, const FText& Objective)
{
	TakeWidget();
	if (TitleText) { TitleText->SetText(Title); }
	if (ObjectiveText) { ObjectiveText->SetText(Objective); }
}

void UDPMissionHudWidget::SetSkipKey(const FText& KeyLabel)
{
	if (SkipText && !KeyLabel.IsEmpty())
	{
		SkipText->SetText(FText::Format(NSLOCTEXT("DP", "SkipCutscene2", "Press {0} to skip"), KeyLabel));
	}
}

void UDPMissionHudWidget::SetPrompt(const FText& Prompt)
{
	TakeWidget();
	if (PromptText) { PromptText->SetText(Prompt); }
}

void UDPMissionHudWidget::SetMoney(int32 Amount, int32 Change, const FText& Reason)
{
	TakeWidget();
	if (!MoneyText || !MoneyFloat)
	{
		return;
	}
	if (!bMoneyKnown)
	{
		bMoneyKnown = true;
		MoneyShown = static_cast<float>(Amount - Change);      // a fresh HUD starts on the right number, then counts
	}
	MoneyTarget = Amount;
	if (Amount > 0 || Change != 0)
	{
		bMoneySeen = true;
	}
	if (Change != 0)
	{
		MoneyPop = 1.f;
		MoneyFloatAge = 0.f;
		const FText Sum = FText::Format(Change > 0 ? NSLOCTEXT("DP", "MoneyUp", "+${0}") : NSLOCTEXT("DP", "MoneyDown", "-${0}"), FText::AsNumber(FMath::Abs(Change)));
		MoneyFloat->SetText(Reason.IsEmpty() ? Sum : FText::Format(NSLOCTEXT("DP", "MoneyWhy", "{0}  {1}"), Sum, Reason));
		MoneyFloat->SetColorAndOpacity(FSlateColor(Change > 0 ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(1.f, 0.55f, 0.45f)));
	}
}

void UDPMissionHudWidget::SetCutsceneMode(bool bOn)
{
	TakeWidget();
	bCutsceneMode = bOn;
	if (ObjectiveBox) { ObjectiveBox->SetVisibility(bOn ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible); }
	if (PromptText) { PromptText->SetVisibility(bOn ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible); }
	if (SkipText) { SkipText->SetVisibility(bOn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }
	if (bOn && MarkerBox) { MarkerBox->SetVisibility(ESlateVisibility::Collapsed); }
	MarkerTarget = nullptr;
	ResolveTimer = 0.f;
}

// Nothing of mine may sit on top of anything else: not on the player Blueprint's bars, and not on each other.
void UDPMissionHudWidget::KeepApart()
{
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	const FVector2D Screen = UWidgetLayoutLibrary::GetViewportSize(this) / Scale;
	auto RectOf = [this](const UWidget* W, FVector2D& Min, FVector2D& Max)
	{
		if (!W || !W->IsVisible()) { return false; }
		const FGeometry& G = W->GetCachedGeometry();
		if (G.GetLocalSize().X < 1.f || G.GetLocalSize().Y < 1.f) { return false; }
		FVector2D Pixel;
		USlateBlueprintLibrary::LocalToViewport(GetWorld(), G, FVector2D::ZeroVector, Pixel, Min);
		USlateBlueprintLibrary::LocalToViewport(GetWorld(), G, G.GetLocalSize(), Pixel, Max);
		return true;
	};
	// 1) the objective goes under the player's own bars if they live in the same corner
	float ObjectiveY = 40.f;
	const APawn* Pawn = GetOwningPlayerPawn();
	const FObjectProperty* HudProp = Pawn ? FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("WB_HUD_REF")) : nullptr;
	const UUserWidget* Hud = HudProp ? Cast<UUserWidget>(HudProp->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	FVector2D ObjMin, ObjMax;
	const bool bHaveObj = RectOf(ObjectiveBox, ObjMin, ObjMax);
	const FVector2D ObjSize = bHaveObj ? ObjMax - ObjMin : FVector2D(560.f, 70.f);
	if (Hud && Hud->IsInViewport() && Hud->WidgetTree)
	{
		for (const TCHAR* Name : { TEXT("HealthBar"), TEXT("PowerBar"), TEXT("MissionTitle"), TEXT("MissionDescription"), TEXT("MissionProgress") })     // the last three are the player HUD's own old mission lines, top-left, normally hidden
		{
			FVector2D Min, Max;
			if (RectOf(Hud->WidgetTree->FindWidget(Name), Min, Max))
			{
				// would the objective, at its usual spot, touch this bar?
				const bool bTouch = Min.X < 40.f + ObjSize.X + 12.f && Max.X > 28.f && Min.Y < ObjectiveY + ObjSize.Y + 12.f && Max.Y > ObjectiveY - 12.f;
				if (bTouch && Max.Y < Screen.Y * 0.5f) { ObjectiveY = FMath::Max(ObjectiveY, Max.Y + 14.f); }
			}
		}
	}
	if (UCanvasPanelSlot* S = ObjectiveBox ? Cast<UCanvasPanelSlot>(ObjectiveBox->Slot) : nullptr) { S->SetPosition(FVector2D(40.f, ObjectiveY)); }
	const float ObjectiveBottom = ObjectiveY + ObjSize.Y;
	// 2) the power icons, when they could not be put beside the health bar, go under the objective rather than on it
	if (PowerBox && !bPowerBesideBar)
	{
		if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(PowerBox->Slot)) { S->SetPosition(FVector2D(40.f, ObjectiveBottom + 12.f)); }
	}
	// 3) the call-out sits a fifth of the way down, or under the tip box if that is showing and reaches lower
	float CalloutY = Screen.Y * 0.2f;
	FVector2D TipMin, TipMax;
	if (TipBox && TipBox->GetVisibility() != ESlateVisibility::Collapsed && RectOf(TipBox, TipMin, TipMax)) { CalloutY = FMath::Max(CalloutY, TipMax.Y + 18.f); }
	if (UCanvasPanelSlot* S = CalloutBox ? Cast<UCanvasPanelSlot>(CalloutBox->Slot) : nullptr) { S->SetPosition(FVector2D(0.f, CalloutY)); }
}

void UDPMissionHudWidget::SetBossBar(const FText& Name, float Fraction, int32 PipsLit, int32 PipsTotal)
{
	TakeWidget();
	if (!BossBox || !BossBar || !BossName)
	{
		return;
	}
	if (Name.IsEmpty())
	{
		BossBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	BossName->SetText(Name);
	BossBar->SetPercent(FMath::Clamp(Fraction, 0.f, 1.f));
	for (int32 i = 0; i < 4; ++i)
	{
		if (!BossPip[i]) { continue; }
		BossPip[i]->SetVisibility(i < PipsTotal ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		BossPip[i]->SetColorAndOpacity(i < PipsLit ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor(0.25f, 0.25f, 0.25f, 0.8f));
	}
	BossBox->SetVisibility(bCutsceneMode ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::SetGhostSense(float AngleDegrees, float Strength)
{
	TakeWidget();
	if (!SenseMark)
	{
		return;
	}
	SenseStrength = Strength;
	if (Strength <= 0.f || bCutsceneMode)
	{
		SenseMark->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const float A = FMath::DegreesToRadians(AngleDegrees);
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(SenseMark->Slot))
	{
		S->SetPosition(FVector2D(FMath::Sin(A) * 190.f, -FMath::Cos(A) * 190.f));
	}
	SenseMark->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::SetTracked(float Fraction)
{
	TakeWidget();
	if (!TrackedBox || !TrackedBar)
	{
		return;
	}
	if (Fraction < 0.f || bCutsceneMode)
	{
		TrackedBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	TrackedBar->SetPercent(FMath::Clamp(Fraction, 0.f, 1.f));
	TrackedBox->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UDPMissionHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (SeenEye)
	{
		const int32 Seen = bCutsceneMode ? 0 : UDPSecretSubsystem::GetWatchState(this);
		SeenEye->SetVisibility(Seen > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Seen > 0)
		{
			SeenAge += InDeltaTime;
			const float Pulse = 1.f + (Seen == 2 ? 0.14f : 0.07f) * FMath::Sin(SeenAge * (Seen == 2 ? 9.f : 5.f));
			SeenEye->SetRenderScale(FVector2D(Pulse, Pulse));
			SeenEye->SetColorAndOpacity(Seen == 2 ? FLinearColor(1.f, 0.15f, 0.1f, 1.f) : FLinearColor(1.f, 0.95f, 0.75f, 0.85f));
		}
		else
		{
			SeenAge = 0.f;
		}
	}
	if (ZoneBox && ZoneTime > 0.f)
	{
		ZoneTime -= InDeltaTime;
		ZoneBox->SetRenderOpacity(FMath::Clamp(ZoneTime / 1.2f, 0.f, 1.f));
		if (ZoneTime <= 0.f || bCutsceneMode) { ZoneBox->SetVisibility(ESlateVisibility::Collapsed); }
	}
	if (RepNote && RepNoteTime > 0.f)
	{
		RepNoteTime -= InDeltaTime;
		RepNote->SetRenderOpacity(FMath::Clamp(RepNoteTime, 0.f, 1.f));       // fades over its last second
		if (RepNoteTime <= 0.f || bCutsceneMode) { RepNote->SetVisibility(ESlateVisibility::Collapsed); }
	}
	if (CardBox && CardAge >= 0.f)
	{
		// half a second in, hold, most of a second out
		CardAge += InDeltaTime;
		const float Out = CardAge - 0.5f - CardHold;
		CardBox->SetRenderOpacity(CardAge < 0.5f ? CardAge / 0.5f : (Out > 0.f ? 1.f - Out / 0.8f : 1.f));
		if (Out >= 0.8f)
		{
			CardAge = -1.f;
			CardBox->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (MoneyBox && MoneyText && MoneyFloat)
	{
		// real seconds, so the count still runs while a shop has the game paused
		const float Step = FMath::Clamp(FApp::GetDeltaTime(), 0.f, 0.1f);
		MoneyBox->SetVisibility((bMoneySeen && !bCutsceneMode) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		const float Gap = static_cast<float>(MoneyTarget) - MoneyShown;
		if (FMath::Abs(Gap) > 0.01f)
		{
			const float Move = FMath::Max(FMath::Abs(Gap) * 6.f, 25.f) * Step;
			MoneyShown = FMath::Abs(Gap) <= Move ? static_cast<float>(MoneyTarget) : MoneyShown + FMath::Sign(Gap) * Move;
		}
		MoneyText->SetText(FText::Format(NSLOCTEXT("DP", "MoneyAmount", "${0}"), FText::AsNumber(FMath::RoundToInt(MoneyShown))));
		MoneyPop = FMath::Max(0.f, MoneyPop - Step * 2.5f);
		const float Scale = 1.f + 0.35f * MoneyPop;
		MoneyText->SetRenderScale(FVector2D(Scale, Scale));
		if (MoneyFloatAge >= 0.f)
		{
			MoneyFloatAge += Step;
			MoneyFloat->SetRenderOpacity(FMath::Clamp(2.2f - MoneyFloatAge, 0.f, 1.f));
			MoneyFloat->SetRenderTranslation(FVector2D(0.f, -18.f * MoneyFloatAge));
			if (MoneyFloatAge > 2.2f) { MoneyFloatAge = -1.f; }
		}
	}
	if (SenseMark && SenseStrength > 0.f)
	{
		SenseAge += InDeltaTime;
		SenseMark->SetRenderOpacity(FMath::Clamp(SenseStrength, 0.25f, 1.f) * (0.65f + 0.35f * FMath::Sin(SenseAge * 5.f)));
	}
	KeepApart();
	if (CalloutBox && CalloutBox->GetVisibility() != ESlateVisibility::Collapsed)
	{
		CalloutAge += InDeltaTime;
		const float Pulse = 1.f + 0.06f * FMath::Sin(CalloutAge * 6.f);
		CalloutBox->SetRenderScale(FVector2D(Pulse, Pulse));
	}
	UpdatePowerIcons(InDeltaTime);
	if (bTipPending && !bCutsceneMode && !bTipModal && !UDPTownMapWidget::IsOpen())      // not under the map: it waits until the map is shut
	{
		OpenModalTip();
	}
	if (bTipModal && !UDPTownMapWidget::IsOpen() && !UGameplayStatics::IsGamePaused(this))
	{
		// something else let the game run on while a tip is up (a menu closing): pause again and take the keys back
		bTipPausedGame = true;
		UGameplayStatics::SetGamePaused(this, true);
		if (APlayerController* PC = GetOwningPlayer())
		{
			FInputModeUIOnly Mode;
			Mode.SetWidgetToFocus(TakeWidget());
			PC->SetInputMode(Mode);
		}
		SetKeyboardFocus();
	}
	if (TipBox && TipTime > 0.f && !bTipModal)
	{
		TipBox->SetVisibility(bCutsceneMode ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		if (!bCutsceneMode)
		{
			TipTime -= InDeltaTime;     // the clock waits while a cutscene hides it
			if (TipTime <= 0.f) { TipBox->SetVisibility(ESlateVisibility::Collapsed); }
		}
	}
	UpdateMarker(InDeltaTime);
}

void UDPMissionHudWidget::UpdateMarker(float DeltaTime)
{
	if (!MarkerBox)
	{
		return;
	}
	// look the target up again twice a second, so it follows objective changes and map loads
	ResolveTimer -= DeltaTime;
	if (ResolveTimer <= 0.f)
	{
		ResolveTimer = 0.5f;
		UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		MarkerTarget = (Missions && !bCutsceneMode) ? Missions->ResolveWaypointActor(GetWorld()) : nullptr;
	}
	APlayerController* PC = GetOwningPlayer();
	AActor* Target = MarkerTarget.Get();
	if (!Target || !PC || bCutsceneMode)
	{
		MarkerBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FVector WorldLoc = Target->GetActorLocation() + FVector(0.f, 0.f, MarkerHeight);
	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Local = CamRot.UnrotateVector(WorldLoc - CamLoc);   // X forward, Y right, Z up

	const FVector2D Viewport = UWidgetLayoutLibrary::GetViewportSize(this);
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	if (Viewport.X < 1.f || Viewport.Y < 1.f)
	{
		return;
	}
	const FVector2D Center = Viewport * 0.5f;
	const FVector2D Half = Center - FVector2D(EdgeMargin * Scale, EdgeMargin * Scale);

	FVector2D Screen;
	const bool bProjected = Local.X > 1.f && UGameplayStatics::ProjectWorldToScreen(PC, WorldLoc, Screen, false);
	const bool bInside = bProjected && FMath::Abs(Screen.X - Center.X) <= Half.X && FMath::Abs(Screen.Y - Center.Y) <= Half.Y;
	if (!bInside)
	{
		// off screen or behind the camera: pin to the screen edge in the target's direction
		FVector2D Dir = bProjected ? (Screen - Center) : FVector2D(Local.Y, -Local.Z);
		if (!bProjected && Local.X <= 1.f && FMath::Abs(Dir.Y) > FMath::Abs(Dir.X))
		{
			Dir.Y = FMath::Abs(Dir.Y);   // behind you: keep it on the bottom edge rather than flipping to the top
		}
		if (Dir.IsNearlyZero())
		{
			Dir = FVector2D(0.f, 1.f);
		}
		Dir.Normalize();
		const float T = FMath::Min(Half.X / FMath::Max(FMath::Abs(Dir.X), KINDA_SMALL_NUMBER), Half.Y / FMath::Max(FMath::Abs(Dir.Y), KINDA_SMALL_NUMBER));
		Screen = Center + Dir * T;
	}
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(MarkerBox->Slot))
	{
		S->SetPosition(Screen / Scale);
	}
	const APawn* Pawn = PC->GetPawn();
	const float Meters = FVector::Dist(Pawn ? Pawn->GetActorLocation() : CamLoc, Target->GetActorLocation()) / 100.f;
	DistanceText->SetText(FText::FromString(FString::Printf(TEXT("%d m"), FMath::RoundToInt(Meters))));
	MarkerBox->SetVisibility(ESlateVisibility::HitTestInvisible);
}
