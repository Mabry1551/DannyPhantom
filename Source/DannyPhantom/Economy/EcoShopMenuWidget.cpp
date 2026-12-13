#include "Economy/EcoShopMenuWidget.h"
#include "Audio/SndGameSound.h"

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
#include "Economy/EcoShopData.h"
#include "Economy/EcoWalletSubsystem.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"

TWeakObjectPtr<UEcoShopMenuWidget> UEcoShopMenuWidget::Current;

namespace
{
	const FLinearColor PanelColour(0.02f, 0.05f, 0.03f, 0.96f);
	const FLinearColor RowColour(0.08f, 0.12f, 0.09f, 0.9f);
	const FLinearColor RowLit(0.16f, 0.42f, 0.2f, 1.f);
	const FLinearColor Green(0.45f, 1.f, 0.45f);
	const FLinearColor Dull(0.55f, 0.6f, 0.55f);
	const float PanelWidth = 720.f;
}

bool UEcoShopMenuWidget::IsAnyOpen()
{
	return Current.IsValid() && Current->IsInViewport();
}

UEcoShopMenuWidget* UEcoShopMenuWidget::Open(APlayerController* Player, UEcoShopData* InShop)
{
	if (!Player || !InShop || IsAnyOpen())
	{
		return nullptr;
	}
	UEcoShopMenuWidget* Menu = CreateWidget<UEcoShopMenuWidget>(Player, UEcoShopMenuWidget::StaticClass());
	if (!Menu)
	{
		return nullptr;
	}
	UGameSoundLibrary::PlayGameSound(Player, TEXT("ShopOpen"));
	Menu->Shop = InShop;
	Menu->SetIsFocusable(true);
	Menu->OpenedAt = FPlatformTime::Seconds();
	Menu->AddToViewport(60);
	Current = Menu;

	UGameplayStatics::SetGamePaused(Player, true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->SetInputMode(Mode);
	Player->bShowMouseCursor = true;
	Menu->Refresh();
	return Menu;
}

void UEcoShopMenuWidget::Restore()
{
	if (bRestored)
	{
		return;
	}
	bRestored = true;
	if (APlayerController* Player = GetOwningPlayer())
	{
		UGameplayStatics::SetGamePaused(Player, false);
		Player->SetInputMode(FInputModeGameOnly());
		Player->bShowMouseCursor = false;
		Player->FlushPressedKeys();
	}
}

void UEcoShopMenuWidget::Close()
{
	UGameSoundLibrary::PlayGameSound(this, TEXT("ShopClose"));
	Restore();
	RemoveFromParent();
}

void UEcoShopMenuWidget::NativeDestruct()
{
	Restore();      // however it went away, the game gets its controls and its clock back
	Super::NativeDestruct();
}

TSharedRef<SWidget> UEcoShopMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UEcoShopMenuWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dim))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(PanelColour);
	Panel->SetPadding(FMargin(30.f, 24.f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Panel))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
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
	Text(TEXT("Title"), Shop ? Shop->ShopName : FText::GetEmpty(), TEXT("Bold"), 30, Green, 0.f);
	Text(TEXT("Greeting"), Shop ? Shop->Greeting : FText::GetEmpty(), TEXT("Italic"), 16, FLinearColor(0.85f, 0.9f, 0.85f), 4.f);

	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("List"));
	if (UVerticalBoxSlot* VS = Lines->AddChildToVerticalBox(List)) { VS->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f)); }

	const UEcoWalletSubsystem* Wallet = UEcoWalletSubsystem::Get(this);
	Offered.Reset();
	for (int32 i = 0; Shop && i < Shop->Items.Num(); ++i)
	{
		const FEcoShopItem& Item = Shop->Items[i];
		if (Wallet && !Wallet->IsItemOffered(Item))
		{
			continue;
		}
		Offered.Add(i);
		UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("Row%d"), i));
		Row->SetBrushColor(RowColour);
		Row->SetPadding(FMargin(12.f, 7.f));
		if (UVerticalBoxSlot* VS = List->AddChildToVerticalBox(Row)) { VS->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f)); }
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("RowLine%d"), i));
		Row->SetContent(Line);

		UImage* Swatch = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("RowIcon%d"), i));
		Swatch->SetDesiredSizeOverride(FVector2D(26.f, 26.f));
		if (UTexture2D* Icon = Item.Icon.LoadSynchronous()) { Swatch->SetBrushFromTexture(Icon); Swatch->SetDesiredSizeOverride(FVector2D(26.f, 26.f)); }
		else { Swatch->SetColorAndOpacity(Item.Colour); }
		if (UHorizontalBoxSlot* HS = Line->AddChildToHorizontalBox(Swatch)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f)); }

		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("RowName%d"), i));
		Name->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 19));
		Name->SetText(Item.Name);
		if (UHorizontalBoxSlot* HS = Line->AddChildToHorizontalBox(Name)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetVerticalAlignment(VAlign_Center); }

		UTextBlock* Price = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("RowPrice%d"), i));
		Price->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 19));
		if (UHorizontalBoxSlot* HS = Line->AddChildToHorizontalBox(Price)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetHorizontalAlignment(HAlign_Right); }

		Rows.Add(Row);
		RowNames.Add(Name);
		RowPrices.Add(Price);
	}
	if (Offered.Num() == 0)
	{
		Text(TEXT("Empty"), NSLOCTEXT("Eco", "NothingToSell", "Nothing for sale right now."), TEXT("Regular"), 18, Dull, 6.f);
	}

	DescText = Text(TEXT("Desc"), FText::GetEmpty(), TEXT("Regular"), 17, FLinearColor::White, 10.f);
	DescText->SetMinDesiredWidth(PanelWidth);
	MessageText = Text(TEXT("Message"), FText::GetEmpty(), TEXT("Bold"), 18, FLinearColor(1.f, 0.85f, 0.25f), 10.f);
	MoneyText = Text(TEXT("Money"), FText::GetEmpty(), TEXT("Bold"), 20, Green, 12.f);
	Text(TEXT("Hint"), NSLOCTEXT("Eco", "ShopHint", "Buy: A / Enter / click      Leave: B / Esc / right click"), TEXT("Regular"), 14, Dull, 8.f);
}

void UEcoShopMenuWidget::Refresh()
{
	const UEcoWalletSubsystem* Wallet = UEcoWalletSubsystem::Get(this);
	if (!Wallet || !Shop)
	{
		return;
	}
	Selected = Offered.Num() > 0 ? FMath::Clamp(Selected, 0, Offered.Num() - 1) : 0;
	for (int32 r = 0; r < Offered.Num(); ++r)
	{
		const FEcoShopItem& Item = Shop->Items[Offered[r]];
		const FText Why = Wallet->WhyNot(Item);
		const bool bCan = Why.IsEmpty();
		const bool bSoldOut = Item.MaxPurchases > 0 && Wallet->GetPurchaseCount(Item.ResolvedId()) >= Item.MaxPurchases;
		if (Rows.IsValidIndex(r) && Rows[r]) { Rows[r]->SetBrushColor(r == Selected ? RowLit : RowColour); }
		if (RowNames.IsValidIndex(r) && RowNames[r])
		{
			FText Label = Item.Name;
			if (Item.MaxPurchases > 1)
			{
				Label = FText::Format(NSLOCTEXT("Eco", "Owned", "{0}  ({1} of {2})"), Item.Name, FText::AsNumber(Wallet->GetPurchaseCount(Item.ResolvedId())), FText::AsNumber(Item.MaxPurchases));
			}
			RowNames[r]->SetText(Label);
			RowNames[r]->SetColorAndOpacity(FSlateColor(bCan ? FLinearColor::White : Dull));
		}
		if (RowPrices.IsValidIndex(r) && RowPrices[r])
		{
			RowPrices[r]->SetText(bSoldOut ? NSLOCTEXT("Eco", "SoldOutShort", "SOLD OUT") : FText::Format(NSLOCTEXT("Eco", "Price", "${0}"), FText::AsNumber(Item.Price)));
			RowPrices[r]->SetColorAndOpacity(FSlateColor(bCan ? Green : (bSoldOut ? Dull : FLinearColor(1.f, 0.4f, 0.35f))));
		}
	}
	if (DescText)
	{
		if (Offered.IsValidIndex(Selected))
		{
			const FEcoShopItem& Item = Shop->Items[Offered[Selected]];
			const FText Why = Wallet->WhyNot(Item);
			DescText->SetText(Why.IsEmpty() ? Item.Description : FText::Format(NSLOCTEXT("Eco", "DescWhy", "{0}\n({1})"), Item.Description, Why));
		}
		else
		{
			DescText->SetText(FText::GetEmpty());
		}
	}
	if (MoneyText)
	{
		MoneyText->SetText(FText::Format(NSLOCTEXT("Eco", "YourMoney", "Your money: ${0}"), FText::AsNumber(Wallet->GetMoney())));
	}
}

void UEcoShopMenuWidget::Move(int32 Step)
{
	if (Offered.Num() > 0)
	{
		Selected = (Selected + Step + Offered.Num()) % Offered.Num();
		UGameSoundLibrary::PlayGameSound(this, TEXT("MenuMove"));
		if (MessageText) { MessageText->SetText(FText::GetEmpty()); }
		Refresh();
	}
}

void UEcoShopMenuWidget::Buy()
{
	UEcoWalletSubsystem* Wallet = UEcoWalletSubsystem::Get(this);
	if (!Wallet || !Shop || !Offered.IsValidIndex(Selected))
	{
		return;
	}
	FText Message;
	if (!Wallet->TryBuy(Shop->Items[Offered[Selected]], Message)) { UGameSoundLibrary::PlayGameSound(this, TEXT("CantAfford")); }
	if (MessageText) { MessageText->SetText(Message); }
	Refresh();
}

FReply UEcoShopMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
	{
		Move(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down)
	{
		Move(1);
		return FReply::Handled();
	}
	if (InKeyEvent.IsRepeat())
	{
		return FReply::Handled();      // a held key must not buy or leave over and over
	}
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (FPlatformTime::Seconds() - OpenedAt > 0.3)      // the press that opened the shop is not a purchase
		{
			Buy();
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		Close();
		return FReply::Handled();
	}
	return FReply::Handled();          // nothing reaches the paused game from here
}

int32 UEcoShopMenuWidget::RowUnder(const FVector2D& ScreenPosition) const
{
	for (int32 r = 0; r < Rows.Num(); ++r)
	{
		if (Rows[r] && Rows[r]->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return r;
		}
	}
	return INDEX_NONE;
}

FReply UEcoShopMenuWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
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

FReply UEcoShopMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Close();
		return FReply::Handled();
	}
	const int32 Row = RowUnder(InMouseEvent.GetScreenSpacePosition());
	if (Row != INDEX_NONE)
	{
		Selected = Row;
		Buy();
	}
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}
