#include "Core/DPMenuNavSubsystem.h"

#include "Audio/SndGameSound.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/Overlay.h"
#include "Framework/Application/SlateApplication.h"
#include "Components/TextBlock.h"
#include "Core/DPGameFlowLibrary.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "Economy/EcoShopMenuWidget.h"
#include "Outfits/FitWardrobeMenuWidget.h"
#include "UI/DPMissionHudWidget.h"
#include "UI/DPTownMapWidget.h"
#include "DannyPhantom.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

static TAutoConsoleVariable<int32> CVarDPMenuNav(TEXT("DP.MenuNav"), 1, TEXT("1: controller focus and B-to-go-back in the game's menus. 0: off."));

TWeakObjectPtr<UDPMenuNavSubsystem> UDPMenuNavSubsystem::Instance;

void UDPMenuNavSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Instance = this;
}

void UDPMenuNavSubsystem::Deinitialize()
{
	if (UButton* Old = Lit.Get()) { SetFocusLook(Old, false); }
	if (Instance.Get() == this) { Instance = nullptr; }
	Super::Deinitialize();
}

UWorld* UDPMenuNavSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

bool UDPMenuNavSubsystem::IsMenuClass(const FString& Name)
{
	if (!Name.StartsWith(TEXT("WB_")) || Name.Contains(TEXT("Wheel")) || Name.Contains(TEXT("HUD")) || Name.Contains(TEXT("AttackMode")))
	{
		return false;
	}
	return Name.Contains(TEXT("Menu")) || Name.Contains(TEXT("GameOver")) || Name.Contains(TEXT("Setting")) || Name.Contains(TEXT("Option"))
		|| Name.Contains(TEXT("Saves")) || Name.StartsWith(TEXT("WB_UI")) || Name.Contains(TEXT("PopUp")) || Name.Contains(TEXT("LoadIntoLevel"));
}

UUserWidget* UDPMenuNavSubsystem::FindMenu() const
{
	// the newest of the game's menus that is on screen (a settings page opened from the pause menu wins over the pause menu)
	UUserWidget* Best = nullptr;
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		UUserWidget* W = *It;
		if (!W || W->IsTemplate() || W->GetGameInstance() != GetGameInstance() || !W->IsInViewport() || !W->IsVisible() || !IsMenuClass(W->GetClass()->GetName()))
		{
			continue;
		}
		if (!Best || W->GetUniqueID() > Best->GetUniqueID()) { Best = W; }
	}
	return Best;
}

// On screen for real: the button and every box it sits in are showing (a settings page that is hidden keeps its buttons "visible").
static bool IsShown(const UWidget* W)
{
	for (; W; W = W->GetParent())
	{
		if (!W->IsVisible())
		{
			return false;
		}
	}
	return true;
}

void UDPMenuNavSubsystem::GatherButtons(UUserWidget* Menu, TArray<UButton*>& Out)
{
	if (!Menu || !Menu->WidgetTree)
	{
		return;
	}
	Menu->WidgetTree->ForEachWidgetAndDescendants([&Out](UWidget* W)
	{
		UButton* B = Cast<UButton>(W);
		if (B && B->GetIsEnabled() && B->GetCachedWidget().IsValid() && IsShown(B)) { Out.Add(B); }
	});
}

// Where the controller starts in a menu: the first button of its main list (the box holding the most buttons, e.g. Play
// in the main menu's list rather than the credits button in the corner); with no list, the top button.
UButton* UDPMenuNavSubsystem::FirstButton(const TArray<UButton*>& Buttons)
{
	TMap<const UPanelWidget*, int32> Count;
	for (UButton* B : Buttons)
	{
		const UPanelWidget* P = B->GetParent();
		if (P && !P->IsA<UCanvasPanel>() && !P->IsA<UOverlay>()) { Count.FindOrAdd(P)++; }
	}
	const UPanelWidget* List = nullptr;
	int32 Most = 0;
	for (UButton* B : Buttons)        // in the menu's own order, so a tie goes to the list that comes first
	{
		const int32* N = Count.Find(B->GetParent());
		if (N && *N > Most) { Most = *N; List = B->GetParent(); }
	}
	for (UButton* B : Buttons)
	{
		if (List && B->GetParent() == List) { return B; }
	}
	return TopButton(Buttons);
}

UButton* UDPMenuNavSubsystem::TopButton(const TArray<UButton*>& Buttons)
{
	UButton* Top = nullptr;
	FVector2D TopAt(TNumericLimits<float>::Max(), TNumericLimits<float>::Max());
	for (UButton* B : Buttons)
	{
		const FVector2D At = FVector2D(B->GetCachedGeometry().GetAbsolutePosition());
		if (At.Y < TopAt.Y - 2.f || (FMath::Abs(At.Y - TopAt.Y) <= 2.f && At.X < TopAt.X))
		{
			TopAt = At;
			Top = B;
		}
	}
	return Top;
}

void UDPMenuNavSubsystem::Tick(float DeltaTime)
{
	if (CVarDPMenuNav.GetValueOnGameThread() == 0)
	{
		if (UButton* Old = Lit.Get()) { SetFocusLook(Old, false); }
		Lit = nullptr;
		Active = nullptr;
		ActiveButtons.Reset();
		return;
	}
	if (UDPTownMapWidget::IsOpen() || UEcoShopMenuWidget::IsAnyOpen() || UFitWardrobeMenuWidget::IsAnyOpen() || UDPMissionHudWidget::IsTipUp())
	{
		// the map, a shop, the wardrobe or a game tip has the keys: never pull the focus away from it
		if (UButton* Old = Lit.Get()) { SetFocusLook(Old, false); }
		Lit = nullptr;
		Active = nullptr;
		ActiveButtons.Reset();
		return;
	}
	const bool bPad = UDPInputDeviceSubsystem::IsUsingGamepad(this);
	Timer -= DeltaTime;
	if (Timer <= 0.f)
	{
		Timer = 0.15f;
		HideGameHudOnMainMenu();
		UUserWidget* Menu = FindMenu();
		Active = Menu;
		ActiveButtons.Reset();
		if (Menu)
		{
			TArray<UButton*> Buttons;
			GatherButtons(Menu, Buttons);
			for (UButton* B : Buttons) { ActiveButtons.Add(B); }
			if (bPad && !Menu->HasFocusedDescendants())
			{
				// a controller is in use and nothing in the menu has the focus: give it to the button used last here, else the top one
				UButton* Pick = LastFocus.FindRef(Menu).Get();
				if (!Pick || !Buttons.Contains(Pick)) { Pick = FirstButton(Buttons); }
				if (Pick) { Pick->SetKeyboardFocus(); }
			}
		}
		if (LastFocus.Num() > 24)
		{
			for (auto It = LastFocus.CreateIterator(); It; ++It) { if (!It.Key().IsValid() || !It.Value().IsValid()) { It.RemoveCurrent(); } }
		}
	}
	UpdateFocusLook(bPad);
}

// The button with the controller's focus looks hovered, so it is clear which one A will press.
void UDPMenuNavSubsystem::UpdateFocusLook(bool bGamepad)
{
	UButton* Focused = nullptr;
	if (bGamepad && Active.IsValid())
	{
		for (const TWeakObjectPtr<UButton>& Weak : ActiveButtons)
		{
			UButton* B = Weak.Get();
			if (B && B->HasKeyboardFocus()) { Focused = B; break; }
		}
	}
	UButton* Old = Lit.Get();
	if (Focused == Old)
	{
		return;
	}
	if (Old) { SetFocusLook(Old, false); }
	Lit = Focused;
	if (Focused)
	{
		SetFocusLook(Focused, true);
		LastFocus.Add(Active, Focused);
		if (Old)
		{
			// the button's own hover sound if it has one (as when the mouse goes over it), else the game's menu sound
			const FSlateSound& Hover = LitStyle.HoveredSlateSound;
			if (Hover.GetResourceObject() && FSlateApplication::IsInitialized()) { FSlateApplication::Get().PlaySound(Hover); }
			else if (!Focused->OnHovered.IsBound()) { UGameSoundLibrary::PlayGameSound(this, TEXT("MenuMove")); }
		}
	}
}

void UDPMenuNavSubsystem::SetFocusLook(UButton* Button, bool bOn)
{
	if (bOn)
	{
		LitStyle = Button->GetStyle();
		LitTransform = Button->GetRenderTransform();
		FButtonStyle Look = LitStyle;
		Look.Normal = LitStyle.Hovered;
		Button->SetStyle(Look);
		Button->SetRenderScale(LitTransform.Scale * 1.06f);
		Button->OnHovered.Broadcast();      // whatever the menu does when the mouse goes over it (sounds, highlights, descriptions)
	}
	else
	{
		Button->SetStyle(LitStyle);
		Button->SetRenderTransform(LitTransform);
		Button->OnUnhovered.Broadcast();
	}
}

// The main menu is not a place for health and power bars (the player Blueprint's HUD, or anything else called WB_HUD...).
void UDPMenuNavSubsystem::HideGameHudOnMainMenu()
{
	if (!UDPGameFlowLibrary::IsMainMenuMap(GetGameInstance()))
	{
		return;
	}
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		UUserWidget* W = *It;
		if (W && !W->IsTemplate() && W->GetGameInstance() == GetGameInstance() && W->IsInViewport() && W->GetVisibility() != ESlateVisibility::Collapsed
			&& W->GetClass()->GetName().StartsWith(TEXT("WB_HUD")))
		{
			W->SetVisibility(ESlateVisibility::Collapsed);
			UE_LOG(LogDannyPhantom, Log, TEXT("Main menu: %s hidden"), *W->GetClass()->GetName());
		}
	}
}

bool UDPMenuNavSubsystem::TryBack()
{
	UDPMenuNavSubsystem* Self = Instance.Get();
	UUserWidget* Menu = (Self && CVarDPMenuNav.GetValueOnGameThread() != 0) ? Self->Active.Get() : nullptr;
	if (!Menu || !Menu->IsInViewport())
	{
		return false;
	}
	TArray<UButton*> Buttons;
	GatherButtons(Menu, Buttons);
	static const TCHAR* Words[] = { TEXT("back"), TEXT("return"), TEXT("resume"), TEXT("close"), TEXT("cancel") };
	if (Buttons.Num() == 1 && Menu->GetClass()->GetName().Contains(TEXT("PopUp")))
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Menu: B pressed %s"), *Buttons[0]->GetName());
		Buttons[0]->OnClicked.Broadcast();         // a pop-up with just Continue: B closes it too
		return true;
	}
	for (UButton* B : Buttons)
	{
		FString Label = B->GetName();
		if (const UTextBlock* Text = Cast<UTextBlock>(B->GetChildAt(0))) { Label += TEXT(" ") + Text->GetText().ToString(); }
		Label = Label.ToLower();
		for (const TCHAR* Word : Words)
		{
			if (Label.Contains(Word))
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("Menu: B pressed %s"), *B->GetName());
				B->OnClicked.Broadcast();
				return true;
			}
		}
	}
	return false;
}

bool UDPMenuNavSubsystem::TryStart()
{
	UDPMenuNavSubsystem* Self = Instance.Get();
	const UUserWidget* Menu = Self ? Self->Active.Get() : nullptr;
	if (!Menu || !Menu->IsInViewport() || !Menu->GetClass()->GetName().Contains(TEXT("Pause")))
	{
		return false;
	}
	return TryBack();
}
