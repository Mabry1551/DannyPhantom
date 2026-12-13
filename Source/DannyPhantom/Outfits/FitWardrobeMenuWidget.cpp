#include "Outfits/FitWardrobeMenuWidget.h"
#include "Audio/SndGameSound.h"

#include "Animation/AnimationAsset.h"
#include "Animation/SkeletalMeshActor.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Outfits/FitOutfitData.h"
#include "Outfits/FitOutfitSubsystem.h"
#include "Styling/CoreStyle.h"

TWeakObjectPtr<UFitWardrobeMenuWidget> UFitWardrobeMenuWidget::Current;

namespace
{
	const FLinearColor PanelColour(0.02f, 0.05f, 0.03f, 0.94f);
	const FLinearColor RowColour(0.08f, 0.12f, 0.09f, 0.9f);
	const FLinearColor RowLit(0.16f, 0.42f, 0.2f, 1.f);
	const FLinearColor Green(0.45f, 1.f, 0.45f);
	const FLinearColor Dull(0.55f, 0.6f, 0.55f);
	const float PanelWidth = 520.f;
}

bool UFitWardrobeMenuWidget::IsAnyOpen()
{
	return Current.IsValid() && Current->IsInViewport();
}

UFitWardrobeMenuWidget* UFitWardrobeMenuWidget::Open(APlayerController* Player, FName StartForm)
{
	UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(Player);
	if (!Player || !Outfits || Outfits->GetForms().Num() == 0 || IsAnyOpen())
	{
		return nullptr;
	}
	UFitWardrobeMenuWidget* Menu = CreateWidget<UFitWardrobeMenuWidget>(Player, UFitWardrobeMenuWidget::StaticClass());
	if (!Menu)
	{
		return nullptr;
	}
	UGameSoundLibrary::PlayGameSound(Player, TEXT("MenuOpen"));
	Outfits->RefreshList();
	for (int32 i = 0; i < Outfits->GetForms().Num(); ++i)
	{
		if (Outfits->GetForms()[i].Form == StartForm) { Menu->Tab = i; }
	}
	Menu->SetIsFocusable(true);
	Menu->OpenedAt = FPlatformTime::Seconds();
	Menu->AddToViewport(60);
	Current = Menu;

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->SetInputMode(Mode);
	Player->bShowMouseCursor = true;
	Menu->StartPreview();
	Menu->Refresh();
	return Menu;
}

// The player's character steps out of view and a stand-in takes its place, so trying things on changes nothing real.
void UFitWardrobeMenuWidget::StartPreview()
{
	APlayerController* Player = GetOwningPlayer();
	ACharacter* Pawn = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	UWorld* World = GetWorld();
	if (!Pawn || !Pawn->GetMesh() || !World)
	{
		return;
	}
	const FTransform BodyAt = Pawn->GetMesh()->GetComponentTransform();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Preview = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), BodyAt, Params);
	if (Preview)
	{
		Preview->SetActorEnableCollision(false);
		Preview->SetActorScale3D(BodyAt.GetScale3D());
		Preview->GetSkeletalMeshComponent()->SetMobility(EComponentMobility::Movable);
	}
	bPawnWasHidden = Pawn->IsHidden();
	Pawn->SetActorHiddenInGame(true);

	// a camera in front of him, turned a little so he stands in the right-hand half of the screen, clear of the menu
	const FVector Centre = Pawn->GetActorLocation() + FVector(0.f, 0.f, 10.f);
	const FVector Forward = Pawn->GetActorForwardVector();
	FVector CamLoc = Centre + Forward * 330.f + FVector(0.f, 0.f, 25.f);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FitWardrobeCam), false, Pawn);
	if (Preview) { Query.AddIgnoredActor(Preview); }
	if (World->LineTraceSingleByChannel(Hit, Centre, CamLoc, ECC_Visibility, Query))
	{
		CamLoc = Hit.ImpactPoint - Forward * 25.f;      // a wall is in the way: stand just in front of it
	}
	FRotator Look = (Centre - CamLoc).Rotation();
	Look.Yaw -= 13.f;
	Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamLoc, Look, Params);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		Player->SetViewTargetWithBlend(Camera, 0.3f);
	}
}

void UFitWardrobeMenuWidget::UpdatePreview()
{
	UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	if (!Outfits || !Preview || !Outfits->GetForms().IsValidIndex(Tab))
	{
		return;
	}
	const FFitFormInfo& Form = Outfits->GetForms()[Tab];
	USkeletalMeshComponent* Body = Preview->GetSkeletalMeshComponent();
	USkeletalMesh* Base = Form.BaseMesh.LoadSynchronous();
	const bool bNewBody = Base && Body->GetSkeletalMeshAsset() != Base;
	if (bNewBody)
	{
		Body->EmptyOverrideMaterials();
		Body->SetSkeletalMeshAsset(Base);
	}
	if (Shown.IsValidIndex(Selected) && Shown[Selected])
	{
		Body->EmptyOverrideMaterials();
		Outfits->ApplyTo(Body, Shown[Selected], &Form);
	}
	if (UAnimationAsset* Idle = Form.PreviewAnimation.LoadSynchronous())
	{
		if (bNewBody || !Body->IsPlaying())
		{
			Body->PlayAnimation(Idle, true);
		}
	}
}

void UFitWardrobeMenuWidget::Restore()
{
	if (bRestored)
	{
		return;
	}
	bRestored = true;
	APlayerController* Player = GetOwningPlayer();
	APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (Pawn)
	{
		Pawn->SetActorHiddenInGame(bPawnWasHidden);
	}
	if (Player)
	{
		if (Pawn) { Player->SetViewTargetWithBlend(Pawn, 0.3f); }
		Player->SetInputMode(FInputModeGameOnly());
		Player->bShowMouseCursor = false;
		Player->FlushPressedKeys();
	}
	if (Preview) { Preview->Destroy(); Preview = nullptr; }
	if (Camera) { Camera->SetLifeSpan(0.5f); Camera = nullptr; }      // it must outlive the blend back
}

void UFitWardrobeMenuWidget::Close()
{
	UGameSoundLibrary::PlayGameSound(this, TEXT("MenuBack"));
	Restore();
	RemoveFromParent();
}

void UFitWardrobeMenuWidget::NativeDestruct()
{
	Restore();
	Super::NativeDestruct();
}

TSharedRef<SWidget> UFitWardrobeMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UFitWardrobeMenuWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(PanelColour);
	Panel->SetPadding(FMargin(28.f, 22.f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Panel))
	{
		S->SetAnchors(FAnchors(0.f, 0.5f));
		S->SetAlignment(FVector2D(0.f, 0.5f));
		S->SetPosition(FVector2D(70.f, 0.f));
		S->SetAutoSize(true);
	}
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Width"));
	Width->SetWidthOverride(PanelWidth);
	Panel->SetContent(Width);
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Lines"));
	Width->SetContent(Lines);

	auto Text = [this, Lines](const TCHAR* Name, const FText& Value, const TCHAR* Face, int32 Size, const FLinearColor& Colour, float Top) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		T->SetFont(FCoreStyle::GetDefaultFontStyle(Face, Size));
		T->SetColorAndOpacity(FSlateColor(Colour));
		T->SetAutoWrapText(true);
		T->SetText(Value);
		if (UVerticalBoxSlot* VS = Lines->AddChildToVerticalBox(T)) { VS->SetPadding(FMargin(0.f, Top, 0.f, 0.f)); }
		return T;
	};
	Text(TEXT("Title"), NSLOCTEXT("Fit", "Wardrobe", "Wardrobe"), TEXT("Bold"), 30, Green, 0.f);

	// one tab per form
	UHorizontalBox* TabLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TabLine"));
	if (UVerticalBoxSlot* VS = Lines->AddChildToVerticalBox(TabLine)) { VS->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f)); }
	const UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	for (int32 i = 0; Outfits && i < Outfits->GetForms().Num(); ++i)
	{
		UBorder* TabBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("Tab%d"), i));
		TabBox->SetPadding(FMargin(18.f, 7.f));
		if (UHorizontalBoxSlot* HS = TabLine->AddChildToHorizontalBox(TabBox)) { HS->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f)); }
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("TabLabel%d"), i));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 19));
		Label->SetText(Outfits->GetForms()[i].Label);
		TabBox->SetContent(Label);
		Tabs.Add(TabBox);
		TabLabels.Add(Label);
	}

	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("List"));
	if (UVerticalBoxSlot* VS = Lines->AddChildToVerticalBox(List)) { VS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f)); }
	for (int32 i = 0; i < MaxRows; ++i)
	{
		UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("Row%d"), i));
		Row->SetBrushColor(RowColour);
		Row->SetPadding(FMargin(12.f, 7.f));
		if (UVerticalBoxSlot* VS = List->AddChildToVerticalBox(Row)) { VS->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f)); }
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("RowLine%d"), i));
		Row->SetContent(Line);
		UImage* Swatch = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("RowSwatch%d"), i));
		Swatch->SetDesiredSizeOverride(FVector2D(26.f, 26.f));
		if (UHorizontalBoxSlot* HS = Line->AddChildToHorizontalBox(Swatch)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f)); }
		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("RowName%d"), i));
		Name->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 19));
		if (UHorizontalBoxSlot* HS = Line->AddChildToHorizontalBox(Name)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetVerticalAlignment(VAlign_Center); }
		UTextBlock* State = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("RowState%d"), i));
		State->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 16));
		if (UHorizontalBoxSlot* HS = Line->AddChildToHorizontalBox(State)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetHorizontalAlignment(HAlign_Right); }
		Rows.Add(Row);
		RowSwatches.Add(Swatch);
		RowNames.Add(Name);
		RowStates.Add(State);
	}

	DescText = Text(TEXT("Desc"), FText::GetEmpty(), TEXT("Regular"), 17, FLinearColor::White, 8.f);
	MessageText = Text(TEXT("Message"), FText::GetEmpty(), TEXT("Bold"), 18, FLinearColor(1.f, 0.85f, 0.25f), 8.f);
	Text(TEXT("Hint"), NSLOCTEXT("Fit", "WardrobeHint", "Wear: A / Enter / click     Tabs: left and right     Leave: B / Esc / right click"), TEXT("Regular"), 14, Dull, 10.f);
}

void UFitWardrobeMenuWidget::Refresh()
{
	UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	if (!Outfits || Outfits->GetForms().Num() == 0)
	{
		return;
	}
	Tab = FMath::Clamp(Tab, 0, Outfits->GetForms().Num() - 1);
	const FName Form = Outfits->GetForms()[Tab].Form;
	Shown.Reset();
	for (UFitOutfitData* Outfit : Outfits->GetOutfitsForForm(Form))
	{
		if (Shown.Num() < MaxRows) { Shown.Add(Outfit); }
	}
	Selected = Shown.Num() > 0 ? FMath::Clamp(Selected, 0, Shown.Num() - 1) : 0;
	const UFitOutfitData* Worn = Outfits->GetEquipped(Form);

	for (int32 t = 0; t < Tabs.Num(); ++t)
	{
		if (Tabs[t]) { Tabs[t]->SetBrushColor(t == Tab ? RowLit : RowColour); }
		if (TabLabels.IsValidIndex(t) && TabLabels[t]) { TabLabels[t]->SetColorAndOpacity(FSlateColor(t == Tab ? FLinearColor::White : Dull)); }
	}
	for (int32 r = 0; r < Rows.Num(); ++r)
	{
		if (!Rows[r])
		{
			continue;
		}
		if (!Shown.IsValidIndex(r))
		{
			Rows[r]->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const UFitOutfitData* Outfit = Shown[r];
		const bool bOpen = Outfits->IsUnlocked(Outfit);
		Rows[r]->SetVisibility(ESlateVisibility::Visible);
		Rows[r]->SetBrushColor(r == Selected ? RowLit : RowColour);
		if (UTexture2D* Picture = Outfit->Picture.LoadSynchronous())
		{
			RowSwatches[r]->SetBrushFromTexture(Picture);
			RowSwatches[r]->SetDesiredSizeOverride(FVector2D(26.f, 26.f));
			RowSwatches[r]->SetColorAndOpacity(bOpen ? FLinearColor::White : FLinearColor(0.35f, 0.35f, 0.35f));
		}
		else
		{
			RowSwatches[r]->SetColorAndOpacity(bOpen ? Outfit->Swatch : Outfit->Swatch * 0.35f);
		}
		RowNames[r]->SetText(Outfit->DisplayName);
		RowNames[r]->SetColorAndOpacity(FSlateColor(bOpen ? FLinearColor::White : Dull));
		RowStates[r]->SetText(Outfit == Worn ? NSLOCTEXT("Fit", "Wearing", "WEARING") : (bOpen ? FText::GetEmpty() : NSLOCTEXT("Fit", "Locked", "LOCKED")));
		RowStates[r]->SetColorAndOpacity(FSlateColor(Outfit == Worn ? Green : Dull));
	}
	if (DescText)
	{
		FText Desc;
		if (Shown.IsValidIndex(Selected))
		{
			const UFitOutfitData* Outfit = Shown[Selected];
			Desc = Outfit->Description;
			if (!Outfit->StatNote.IsEmpty()) { Desc = FText::Format(NSLOCTEXT("Fit", "DescNote", "{0}\n{1}"), Desc, Outfit->StatNote); }
			if (!Outfits->IsUnlocked(Outfit))
			{
				Desc = FText::Format(NSLOCTEXT("Fit", "DescLocked", "{0}\nLocked: {1}"), Desc, Outfit->UnlockHint.IsEmpty() ? NSLOCTEXT("Fit", "NoHint", "not available yet") : Outfit->UnlockHint);
			}
		}
		else
		{
			Desc = NSLOCTEXT("Fit", "NoOutfits", "Nothing to wear here yet.");
		}
		DescText->SetText(Desc);
	}
	UpdatePreview();
}

void UFitWardrobeMenuWidget::MoveRow(int32 Step)
{
	if (Shown.Num() > 0)
	{
		Selected = (Selected + Step + Shown.Num()) % Shown.Num();
		UGameSoundLibrary::PlayGameSound(this, TEXT("MenuMove"));
		if (MessageText) { MessageText->SetText(FText::GetEmpty()); }
		Refresh();
	}
}

void UFitWardrobeMenuWidget::MoveTab(int32 Step)
{
	const UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	const int32 Count = Outfits ? Outfits->GetForms().Num() : 0;
	if (Count > 1)
	{
		Tab = (Tab + Step + Count) % Count;
		UGameSoundLibrary::PlayGameSound(this, TEXT("MenuMove"));
		Selected = 0;
		if (MessageText) { MessageText->SetText(FText::GetEmpty()); }
		Refresh();
	}
}

void UFitWardrobeMenuWidget::Wear()
{
	UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	if (!Outfits || !Shown.IsValidIndex(Selected) || !Outfits->GetForms().IsValidIndex(Tab))
	{
		return;
	}
	const UFitOutfitData* Outfit = Shown[Selected];
	FText Message;
	if (!Outfits->IsUnlocked(Outfit))
	{
		Message = FText::Format(NSLOCTEXT("Fit", "CantWear", "Locked: {0}"), Outfit->UnlockHint.IsEmpty() ? NSLOCTEXT("Fit", "NoHint2", "not available yet") : Outfit->UnlockHint);
	}
	else if (Outfits->Equip(Outfits->GetForms()[Tab].Form, Outfit->ResolvedId()))
	{
		Message = FText::Format(NSLOCTEXT("Fit", "NowWearing", "Now wearing: {0}"), Outfit->DisplayName);
		UGameSoundLibrary::PlayGameSound(this, TEXT("ItemEquip"));
	}
	if (MessageText) { MessageText->SetText(Message); }
	Refresh();
}

FReply UFitWardrobeMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
	{
		MoveRow(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down)
	{
		MoveRow(1);
		return FReply::Handled();
	}
	if (InKeyEvent.IsRepeat())
	{
		return FReply::Handled();
	}
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Q || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftShoulder)
	{
		MoveTab(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::Gamepad_RightShoulder)
	{
		MoveTab(1);
		return FReply::Handled();
	}
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (FPlatformTime::Seconds() - OpenedAt > 0.3)      // the press that opened the wardrobe is not a choice
		{
			Wear();
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		Close();
		return FReply::Handled();
	}
	return FReply::Handled();
}

int32 UFitWardrobeMenuWidget::RowUnder(const FVector2D& ScreenPosition) const
{
	for (int32 r = 0; r < Rows.Num(); ++r)
	{
		if (Rows[r] && Shown.IsValidIndex(r) && Rows[r]->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return r;
		}
	}
	return INDEX_NONE;
}

int32 UFitWardrobeMenuWidget::TabUnder(const FVector2D& ScreenPosition) const
{
	for (int32 t = 0; t < Tabs.Num(); ++t)
	{
		if (Tabs[t] && Tabs[t]->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return t;
		}
	}
	return INDEX_NONE;
}

FReply UFitWardrobeMenuWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const int32 Row = RowUnder(InMouseEvent.GetScreenSpacePosition());
	if (Row != INDEX_NONE && Row != Selected && !InMouseEvent.GetCursorDelta().IsNearlyZero())
	{
		Selected = Row;
		if (MessageText) { MessageText->SetText(FText::GetEmpty()); }
		Refresh();
	}
	return FReply::Handled();
}

FReply UFitWardrobeMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Close();
		return FReply::Handled();
	}
	const int32 OverTab = TabUnder(InMouseEvent.GetScreenSpacePosition());
	if (OverTab != INDEX_NONE && OverTab != Tab)
	{
		MoveTab(OverTab - Tab);
		return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
	}
	const int32 Row = RowUnder(InMouseEvent.GetScreenSpacePosition());
	if (Row != INDEX_NONE)
	{
		Selected = Row;
		Wear();
	}
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}
