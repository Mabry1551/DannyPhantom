#include "UI/DPMissionHudWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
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
	ObjectiveBox->AddChildToVerticalBox(TitleText);
	ObjectiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Objective"));
	ObjectiveText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
	ObjectiveText->SetShadowOffset(FVector2D(1.5f, 1.5f));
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
	TipBox->SetPadding(FMargin(22.f, 14.f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TipBox))
	{
		S->SetAnchors(FAnchors(0.5f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(FVector2D(0.f, 110.f));
		S->SetAutoSize(true);
	}
	UVerticalBox* TipLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TipLines"));
	TipBox->SetContent(TipLines);
	UTextBlock* TipHead = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipHead"));
	TipHead->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 16));
	TipHead->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.f, 0.45f)));
	TipHead->SetText(NSLOCTEXT("DP", "TipHead", "GAME TIP"));
	TipLines->AddChildToVerticalBox(TipHead);
	TipText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipText"));
	TipText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
	TipText->SetAutoWrapText(true);
	TipText->SetWrapTextAt(620.f);
	if (UVerticalBoxSlot* VS = TipLines->AddChildToVerticalBox(TipText))
	{
		VS->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	TipBox->SetVisibility(ESlateVisibility::Collapsed);
}

void UDPMissionHudWidget::ShowTip(const FText& Tip, float Seconds)
{
	TakeWidget();
	if (TipBox && TipText)
	{
		TipText->SetText(Tip);
		TipTime = FMath::Max(Seconds, 1.f);
		TipBox->SetVisibility(bCutsceneMode ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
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

void UDPMissionHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (TipBox && TipTime > 0.f)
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
