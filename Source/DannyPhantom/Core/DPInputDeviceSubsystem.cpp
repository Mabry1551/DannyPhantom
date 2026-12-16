#include "Core/DPInputDeviceSubsystem.h"

#include "Core/DPMenuNavSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "UI/DPMissionHudWidget.h"
#include "UI/DPTownMapWidget.h"
#include "Widgets/SViewport.h"
#include "InputCoreTypes.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Blueprint/UserWidget.h"
#include "Components/TextBlock.h"
#include "Misc/ConfigCacheIni.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

class FDPInputWatcher : public IInputProcessor
{
public:
	explicit FDPInputWatcher(UDPInputDeviceSubsystem* InOwner) : Owner(InOwner) {}
	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& App, const FKeyEvent& Event) override
	{
		Tell(Event.GetKey().IsGamepadKey());
		// The town map and the game tips pause the game and wait for a key. Their keys work here, before anything else,
		// so they still close if something took the focus away from them (that left the game stuck behind the map).
		if (GameHasKeys(App, Event.GetUserIndex()) && (UDPTownMapWidget::HandleKeyWhileOpen(Event) || UDPMissionHudWidget::HandleKeyWhileTipUp(Event)))
		{
			return true;
		}
		if (Event.GetKey() == EKeys::Gamepad_FaceButton_Right && !Event.IsRepeat() && UDPMenuNavSubsystem::TryBack())
		{
			return true;        // B pressed a menu's Back button
		}
		if (Event.GetKey() == EKeys::Gamepad_Special_Right && !Event.IsRepeat() && UDPMenuNavSubsystem::TryStart())
		{
			return true;        // Start on the pause menu: Resume
		}
		return false;
	}
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override
	{
		if (FMath::Abs(Event.GetAnalogValue()) > 0.35f) { Tell(true); }
		return false;
	}
	virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event) override
	{
		if (Event.GetCursorDelta().SizeSquared() > 9.f) { Tell(false); }
		return false;
	}
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override
	{
		Tell(false);
		return false;
	}
	virtual const TCHAR* GetDebugName() const override { return TEXT("DPInputWatcher"); }

private:
	/** The keys are going to the game's screen (or nowhere), not to another window such as the editor during Play in the editor. */
	bool GameHasKeys(FSlateApplication& App, uint32 UserIndex) const
	{
		const UDPInputDeviceSubsystem* O = Owner.Get();
		const UGameInstance* GI = O ? O->GetGameInstance() : nullptr;
		const UGameViewportClient* Client = GI ? GI->GetGameViewportClient() : nullptr;
		const TSharedPtr<SViewport> View = Client ? Client->GetGameViewportWidget() : nullptr;
		if (!View.IsValid())
		{
			return false;
		}
		for (TSharedPtr<SWidget> W = App.GetUserFocusedWidget(UserIndex); W.IsValid(); W = W->GetParentWidget())
		{
			if (W.Get() == View.Get())
			{
				return true;
			}
		}
		return !App.GetUserFocusedWidget(UserIndex).IsValid();
	}

	void Tell(bool bGamepad) const
	{
		if (UDPInputDeviceSubsystem* O = Owner.Get()) { O->Note(bGamepad); }
	}
	TWeakObjectPtr<UDPInputDeviceSubsystem> Owner;
};

void UDPInputDeviceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (FSlateApplication::IsInitialized())
	{
		Watcher = MakeShared<FDPInputWatcher>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(Watcher);
	}
	TArray<FString> Lines;
	GConfig->GetSection(TEXT("DannyPhantom.KeyHints"), Lines, GGameIni);
	for (const FString& Line : Lines)
	{
		FString Key, Value;
		if (Line.Split(TEXT("="), &Key, &Value))
		{
			Hints.Emplace(Key.TrimStartAndEnd(), Value.TrimStartAndEnd().TrimQuotes());
		}
	}
	if (Hints.Num() > 0)
	{
		GetGameInstance()->GetTimerManager().SetTimer(HintTimer, FTimerDelegate::CreateUObject(this, &UDPInputDeviceSubsystem::RefreshKeyHints), 0.3f, true);
	}
}

void UDPInputDeviceSubsystem::RefreshKeyHints()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		UUserWidget* Widget = *It;
		if (!IsValid(Widget) || Widget->GetWorld() != World || !Widget->IsInViewport())
		{
			continue;
		}
		FString ClassName = Widget->GetClass()->GetName();
		ClassName.RemoveFromEnd(TEXT("_C"));
		for (const TPair<FString, FString>& Hint : Hints)
		{
			FString WidgetName, BlockName;
			if (!Hint.Key.Split(TEXT("."), &WidgetName, &BlockName) || WidgetName != ClassName)
			{
				continue;
			}
			UTextBlock* Block = Cast<UTextBlock>(Widget->GetWidgetFromName(FName(*BlockName)));
			if (!Block)
			{
				continue;
			}
			// swap each {IA_Something} for the name of its key or button
			FString Out = Hint.Value;
			int32 Open = INDEX_NONE;
			while (Out.FindChar(TEXT('{'), Open))
			{
				const int32 Close = Out.Find(TEXT("}"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Open);
				if (Close == INDEX_NONE)
				{
					break;
				}
				const FString ActionName = Out.Mid(Open + 1, Close - Open - 1);
				UInputAction* Action = LoadObject<UInputAction>(nullptr, *FString::Printf(TEXT("/Game/ThirdPerson/Input/Actions/%s.%s"), *ActionName, *ActionName));
				if (!Action)
				{
					Action = LoadObject<UInputAction>(nullptr, *FString::Printf(TEXT("/Game/ThirdPerson/Input/%s.%s"), *ActionName, *ActionName));
				}
				const FString Label = GetKeyLabelForAction(World, Action).ToString();
				Out = Out.Left(Open) + (Label.IsEmpty() ? ActionName : Label) + Out.Mid(Close + 1);
			}
			const FText NewText = FText::FromString(Out);
			if (!Block->GetText().EqualTo(NewText))
			{
				Block->SetText(NewText);
			}
		}
	}
}

void UDPInputDeviceSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(HintTimer);
	}
	if (Watcher.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Watcher);
	}
	Watcher.Reset();
	Super::Deinitialize();
}

void UDPInputDeviceSubsystem::Note(bool bGamepad)
{
	if (bGamepad != bUsingGamepad)
	{
		bUsingGamepad = bGamepad;
		OnInputDeviceChanged.Broadcast(bUsingGamepad);
	}
}

static UDPInputDeviceSubsystem* DPInputFrom(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UDPInputDeviceSubsystem>() : nullptr;
}

bool UDPInputDeviceSubsystem::IsUsingGamepad(const UObject* WorldContextObject)
{
	const UDPInputDeviceSubsystem* S = DPInputFrom(WorldContextObject);
	return S && S->bUsingGamepad;
}

static FText DPGamepadLabel(const FKey& Key)
{
	static const TMap<FKey, FString> Names = {
		{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A") }, { EKeys::Gamepad_FaceButton_Right, TEXT("B") },
		{ EKeys::Gamepad_FaceButton_Left, TEXT("X") }, { EKeys::Gamepad_FaceButton_Top, TEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder, TEXT("LB") }, { EKeys::Gamepad_RightShoulder, TEXT("RB") },
		{ EKeys::Gamepad_LeftTrigger, TEXT("LT") }, { EKeys::Gamepad_RightTrigger, TEXT("RT") },
		{ EKeys::Gamepad_LeftTriggerAxis, TEXT("LT") }, { EKeys::Gamepad_RightTriggerAxis, TEXT("RT") },
		{ EKeys::Gamepad_LeftThumbstick, TEXT("L3") }, { EKeys::Gamepad_RightThumbstick, TEXT("R3") },
		{ EKeys::Gamepad_Special_Left, TEXT("View") }, { EKeys::Gamepad_Special_Right, TEXT("Menu") },
		{ EKeys::Gamepad_DPad_Up, TEXT("D-pad Up") }, { EKeys::Gamepad_DPad_Down, TEXT("D-pad Down") },
		{ EKeys::Gamepad_DPad_Left, TEXT("D-pad Left") }, { EKeys::Gamepad_DPad_Right, TEXT("D-pad Right") },
		{ EKeys::Gamepad_Left2D, TEXT("Left Stick") }, { EKeys::Gamepad_Right2D, TEXT("Right Stick") },
	};
	const FString* Found = Names.Find(Key);
	return Found ? FText::FromString(*Found) : Key.GetDisplayName(false);
}

FText UDPInputDeviceSubsystem::GetKeyLabelForAction(const UObject* WorldContextObject, const UInputAction* Action)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
	const UEnhancedInputLocalPlayerSubsystem* Input = LP ? LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Input || !Action)
	{
		return FText::GetEmpty();
	}
	const bool bPad = IsUsingGamepad(WorldContextObject);
	FKey Fallback;
	for (const FKey& Key : Input->QueryKeysMappedToAction(Action))
	{
		if (Key.IsTouch())
		{
			continue;
		}
		if (Key.IsGamepadKey() == bPad)
		{
			return bPad ? DPGamepadLabel(Key) : Key.GetDisplayName(false);
		}
		if (!Fallback.IsValid())
		{
			Fallback = Key;
		}
	}
	return Fallback.IsValid() ? (Fallback.IsGamepadKey() ? DPGamepadLabel(Fallback) : Fallback.GetDisplayName(false)) : FText::GetEmpty();
}

FText UDPInputDeviceSubsystem::GetInteractLabel(const UObject* WorldContextObject)
{
	static const TSoftObjectPtr<UInputAction> Interact(FSoftObjectPath(TEXT("/Game/ThirdPerson/Input/Actions/IA_Interact.IA_Interact")));
	const FText Label = GetKeyLabelForAction(WorldContextObject, Interact.LoadSynchronous());
	return Label.IsEmpty() ? NSLOCTEXT("DP", "InteractWord", "Interact") : Label;
}
