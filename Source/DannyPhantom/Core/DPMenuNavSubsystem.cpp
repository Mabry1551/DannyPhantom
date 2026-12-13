#include "Core/DPMenuNavSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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
		|| Name.Contains(TEXT("Saves")) || Name.StartsWith(TEXT("WB_UI"));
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

void UDPMenuNavSubsystem::GatherButtons(UUserWidget* Menu, TArray<UButton*>& Out)
{
	if (!Menu || !Menu->WidgetTree)
	{
		return;
	}
	Menu->WidgetTree->ForEachWidgetAndDescendants([&Out](UWidget* W)
	{
		UButton* B = Cast<UButton>(W);
		if (B && B->IsVisible() && B->GetIsEnabled() && B->GetCachedWidget().IsValid()) { Out.Add(B); }
	});
}

void UDPMenuNavSubsystem::Tick(float DeltaTime)
{
	Timer -= DeltaTime;
	if (Timer > 0.f)
	{
		return;
	}
	Timer = 0.15f;
	if (CVarDPMenuNav.GetValueOnGameThread() == 0)
	{
		Active = nullptr;
		return;
	}
	UUserWidget* Menu = FindMenu();
	Active = Menu;
	if (!Menu || !UDPInputDeviceSubsystem::IsUsingGamepad(this) || Menu->HasFocusedDescendants())
	{
		return;
	}
	// a controller is in use and nothing in the menu has the focus: give it to the top button
	TArray<UButton*> Buttons;
	GatherButtons(Menu, Buttons);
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
	if (Top)
	{
		Top->SetKeyboardFocus();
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
