#include "Combat/DPPowerWheel.h"
#include "Audio/SndGameSound.h"

#include "Blueprint/WidgetTree.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Core/DPPowerLibrary.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPMissionSubsystem.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarDPTriggerWheels(TEXT("DP.TriggerWheels"), 1, TEXT("1: hold a trigger to open its power wheel, tap to use. 0: triggers act at once and no wheels open."));
static TAutoConsoleVariable<int32> CVarDPWheelLatch(TEXT("DP.WheelTapLatch"), 1, TEXT("1: the shield and the beams switch on with a tap and off with the next tap, so holding a trigger always opens its wheel. 0: they act while held, and the wheel needs a pull-then-flick."));
static TAutoConsoleVariable<float> CVarDPWheelHold(TEXT("DP.WheelHoldSeconds"), 1.25f, TEXT("How long a trigger must be held before its wheel opens. A shorter press counts as a tap."));
static TAutoConsoleVariable<float> CVarDPWheelSlow(TEXT("DP.WheelTimeScale"), 0.25f, TEXT("How fast time runs while a wheel is open (1 = normal)."));

namespace
{
	const float StickDeadZone = 0.5f;       // below this the stick is "let go": the last pick stays
	const float FlickPush = 0.8f;
	const double FlickWindow = 0.45;        // seconds after the pull in which a flick opens the wheel for a hold power

	bool ReadFlag(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}

	FText LabelFor(int32 Number)
	{
		switch (Number)
		{
		case 0: return NSLOCTEXT("DPWheel", "Orb", "Ecto Orb");
		case 1: return NSLOCTEXT("DPWheel", "Beam", "Ecto Beam");
		case 2: return NSLOCTEXT("DPWheel", "IceBeam", "Ice Beam");
		case 3: return NSLOCTEXT("DPWheel", "Spikes", "Ice Spikes");
		case 4: return NSLOCTEXT("DPWheel", "Wail", "Ghostly Wail");
		case 5: return NSLOCTEXT("DPWheel", "Finger", "Finger Blast");
		case 6: return NSLOCTEXT("DPWheel", "Thermos", "Fenton Thermos");
		case 8: return NSLOCTEXT("DPWheel", "Invis", "Invisibility");
		case 9: return NSLOCTEXT("DPWheel", "Intang", "Intangibility");
		case 10: return NSLOCTEXT("DPWheel", "Shield", "Ghost Shield");
		default: return FText::GetEmpty();
		}
	}

	const TCHAR* PowerNameFor(int32 Number)
	{
		switch (Number)
		{
		case 0: return TEXT("EctoBall");
		case 1: return TEXT("EctoBeam");
		case 2: return TEXT("IceBeam");
		case 3: return TEXT("IceSpikes");
		case 4: return TEXT("GhostlyWhale");
		case 5: return TEXT("FingerGun");
		case 6: return TEXT("Thermos");
		case 8: return TEXT("Invis");
		case 9: return TEXT("Intangibility");
		case 10: return TEXT("Shield");
		default: return TEXT("");
		}
	}

	// the same pictures the old wheel and the two HUD icons use; powers without one show their name
	const TCHAR* PicturePathFor(int32 Number)
	{
		switch (Number)
		{
		case 0: return TEXT("/Game/Artwork/GlowingGreenOrb.GlowingGreenOrb");
		case 1: return TEXT("/Game/Artwork/Beam.Beam");
		case 2: return TEXT("/Game/Artwork/IceBeam.IceBeam");
		case 3: return TEXT("/Game/Artwork/IceSpikes.IceSpikes");
		case 8: return TEXT("/Game/Artwork/danny/InvisibleSprite.InvisibleSprite");
		case 9: return TEXT("/Game/Artwork/danny/IntagibleSprite.IntagibleSprite");
		case 10: return TEXT("/Game/Artwork/ShieldSprite.ShieldSprite");
		default: return nullptr;
		}
	}
}

// ---- the picture ---------------------------------------------------------------------------------------------

TSharedRef<SWidget> UDPPowerWheelWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UDPPowerWheelWidget::BuildTree()
{
	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WheelRoot"));
	WidgetTree->RootWidget = Root;

	UImage* Dim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("WheelDim"));
	Dim->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.4f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dim))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}
	auto MakeText = [this](const TCHAR* Name, int32 Size, FVector2D At) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Size));
		T->SetShadowOffset(FVector2D(2.f, 2.f));
		T->SetJustification(ETextJustify::Center);
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(T))
		{
			S->SetAnchors(FAnchors(0.5f, 0.5f));
			S->SetAlignment(FVector2D(0.5f, 0.5f));
			S->SetPosition(At);
			S->SetAutoSize(true);
		}
		return T;
	};
	TitleText = MakeText(TEXT("WheelTitle"), 30, FVector2D(0.f, -320.f));
	NameText = MakeText(TEXT("WheelName"), 24, FVector2D(0.f, 0.f));
	UTextBlock* Hint = MakeText(TEXT("WheelHint"), 15, FVector2D(0.f, 330.f));
	Hint->SetText(NSLOCTEXT("DPWheel", "Hint", "Point at a power, then let go to equip it"));
	Hint->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.8f)));

	for (int32 i = 0; i < MaxSlots; ++i)
	{
		UImage* Frame = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("WheelFrame%d"), i));
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("WheelIcon%d"), i));
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("WheelLabel%d"), i));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 13));
		Label->SetJustification(ETextJustify::Center);
		Label->SetAutoWrapText(true);
		Label->SetWrapTextAt(100.f);
		for (UWidget* W : TArray<UWidget*>{ Frame, Icon, Label })
		{
			if (UCanvasPanelSlot* S = Root->AddChildToCanvas(W))
			{
				S->SetAnchors(FAnchors(0.5f, 0.5f));
				S->SetAlignment(FVector2D(0.5f, 0.5f));
				if (W == Frame) { S->SetSize(FVector2D(116.f, 116.f)); }
				else if (W == Icon) { S->SetSize(FVector2D(96.f, 96.f)); }
				else { S->SetAutoSize(true); }
			}
		}
		Frames.Add(Frame);
		Icons.Add(Icon);
		Labels.Add(Label);
	}
	Root->SetVisibility(ESlateVisibility::Collapsed);
}

void UDPPowerWheelWidget::ShowWheel(const FText& Title, FLinearColor Colour, const TArray<FDPWheelEntry>& InEntries, int32 InSelected)
{
	TakeWidget();
	if (!Root)
	{
		return;
	}
	Shown = InEntries;
	Accent = Colour;
	TitleText->SetText(Title);
	TitleText->SetColorAndOpacity(FSlateColor(Colour));
	const int32 Count = FMath::Min(Shown.Num(), MaxSlots);
	const float Radius = 210.f;
	for (int32 i = 0; i < MaxSlots; ++i)
	{
		const bool bUsed = i < Count;
		Frames[i]->SetVisibility(bUsed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Icons[i]->SetVisibility(ESlateVisibility::Collapsed);
		Labels[i]->SetVisibility(ESlateVisibility::Collapsed);
		if (!bUsed)
		{
			continue;
		}
		const float Angle = i * (2.f * PI / Count);                     // first one at the top, then clockwise
		const FVector2D At(FMath::Sin(Angle) * Radius, -FMath::Cos(Angle) * Radius);
		for (UWidget* W : TArray<UWidget*>{ Frames[i], Icons[i], Labels[i] })
		{
			if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(W->Slot)) { S->SetPosition(At); }
		}
		const TCHAR* Path = PicturePathFor(Shown[i].Number);
		UTexture2D* Picture = Path ? LoadObject<UTexture2D>(nullptr, Path) : nullptr;
		if (Picture)
		{
			Icons[i]->SetBrushFromTexture(Picture, false);
			Icons[i]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Labels[i]->SetText(Shown[i].Label);
			Labels[i]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	Selected = -2;
	SetSelected(InSelected);
}

void UDPPowerWheelWidget::SetSelected(int32 Index)
{
	if (!Root || Index == Selected)
	{
		return;
	}
	Selected = Index;
	if (Root->GetVisibility() != ESlateVisibility::Collapsed) { UGameSoundLibrary::PlayGameSound(this, TEXT("WheelSelect")); }
	for (int32 i = 0; i < FMath::Min(Shown.Num(), MaxSlots); ++i)
	{
		const bool bOn = i == Selected;
		const bool bLocked = Shown[i].bLocked;
		Frames[i]->SetColorAndOpacity(bOn ? Accent : (bLocked ? FLinearColor(0.02f, 0.02f, 0.02f, 0.55f) : FLinearColor(0.04f, 0.06f, 0.05f, 0.85f)));
		Frames[i]->SetRenderScale(bOn ? FVector2D(1.22f, 1.22f) : FVector2D(1.f, 1.f));
		Icons[i]->SetRenderScale(bOn ? FVector2D(1.22f, 1.22f) : FVector2D(1.f, 1.f));
		Icons[i]->SetColorAndOpacity(bLocked ? FLinearColor(0.2f, 0.2f, 0.2f, 0.6f) : FLinearColor::White);
		Labels[i]->SetColorAndOpacity(FSlateColor(bLocked ? FLinearColor(0.4f, 0.4f, 0.4f) : (bOn ? FLinearColor::Black : FLinearColor::White)));
	}
	NameText->SetText(Shown.IsValidIndex(Selected) ? Shown[Selected].Label : FText::GetEmpty());
}

void UDPPowerWheelWidget::HideWheel()
{
	if (Root)
	{
		Root->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---- the triggers and the wheels -----------------------------------------------------------------------------

UDPPowerWheelSubsystem* UDPPowerWheelSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDPPowerWheelSubsystem>() : nullptr;
}

bool UDPPowerWheelSubsystem::IsBusy(const UObject* WorldContextObject)
{
	const UDPPowerWheelSubsystem* Wheels = Get(WorldContextObject);
	return Wheels && (Wheels->OpenSide >= 0 || Wheels->Sides[0].State == EState::Deciding || Wheels->Sides[1].State == EState::Deciding
		|| Wheels->Sides[0].bFlickOpens || Wheels->Sides[1].bFlickOpens);
}

void UDPPowerWheelSubsystem::Deinitialize()
{
	if (OpenSide >= 0)
	{
		CloseWheel(false);       // the level is going away with a wheel open: time and the camera go back to normal
	}
	Super::Deinitialize();
}

bool UDPPowerWheelSubsystem::WheelsAllowed() const
{
	if (CVarDPTriggerWheels.GetValueOnGameThread() == 0)
	{
		return false;
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	return !(Missions && Missions->IsCutscenePlaying());
}

void UDPPowerWheelSubsystem::BuildEntries(int32 Side, APawn* Player, TArray<FDPWheelEntry>& Out, int32& Current) const
{
	Out.Reset();
	Current = -1;
	if (!Player)
	{
		return;
	}
	const bool bGhost = ReadFlag(Player, TEXT("GoneGhost?"));
	TArray<int32> Numbers;
	if (Side == 0) { Numbers = bGhost ? TArray<int32>{ 0, 1, 2, 3, 4 } : TArray<int32>{ 5, 6 }; }      // as the two old wheels had them
	else if (bGhost) { Numbers = { 10, 8, 9 }; }
	const int32 Equipped = Side == 0 ? UDPCombatSubsystem::GetOffensiveNumber(Player) : UDPCombatSubsystem::GetDefensiveNumber();
	for (int32 N : Numbers)
	{
		FDPWheelEntry& E = Out.AddDefaulted_GetRef();
		E.Number = N;
		E.PowerName = PowerNameFor(N);
		E.Label = LabelFor(N);
		E.bLocked = !UDPPowerLibrary::CanUseDPPower(Player, UDPPowerLibrary::PowerFromPowerListName(E.PowerName)) || (N == 6 && !ReadFlag(Player, TEXT("HasThermos")));
		if (N == Equipped) { Current = Out.Num() - 1; }
	}
}

bool UDPPowerWheelSubsystem::IsHoldPower(int32 Side, const APawn* Player) const
{
	if (!Player || !ReadFlag(Player, TEXT("GoneGhost?")))
	{
		return false;
	}
	if (Side == 0)
	{
		const int32 N = UDPCombatSubsystem::GetOffensiveNumber(Player);
		return N == 1 || N == 2;           // the two beams are held
	}
	return UDPCombatSubsystem::GetDefensiveNumber() == 10;      // so is the shield
}

FVector2D UDPPowerWheelSubsystem::ReadStick(APlayerController* PC)
{
	if (!PC)
	{
		return FVector2D::ZeroVector;
	}
	const FVector2D Pad(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX), -PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY));      // up on the stick = top slot
	if (Pad.Size() > 0.2f)
	{
		MouseStick = FVector2D::ZeroVector;
		return Pad;
	}
	float DX = 0.f, DY = 0.f;
	PC->GetInputMouseDelta(DX, DY);
	MouseStick = (MouseStick + FVector2D(DX, DY) * 0.03f).GetClampedToMaxSize(1.f);      // the mouse pushes a pretend stick
	return MouseStick;
}

void UDPPowerWheelSubsystem::Feed(int32 Side)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Input = LP ? LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!FeedAction[Side])
	{
		FeedAction[Side] = LoadObject<UInputAction>(nullptr, Side == 0 ? TEXT("/Game/ThirdPerson/Input/Actions/IA_Attack.IA_Attack") : TEXT("/Game/ThirdPerson/Input/Actions/IA_Shield.IA_Shield"));
	}
	if (Input && FeedAction[Side])
	{
		// the Blueprint's own attack / shield input, pressed for this frame
		Input->InjectInputForAction(FeedAction[Side], FInputActionValue(true), TArray<UInputModifier*>(), TArray<UInputTrigger*>());
	}
}

void UDPPowerWheelSubsystem::TriggerPressed(bool bAttack)
{
	const int32 Side = bAttack ? 0 : 1;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Player || OpenSide >= 0)
	{
		return;
	}
	FSide& S = Sides[Side];
	S.PressTime = GetWorld()->GetRealTimeSeconds();
	S.bFlickOpens = false;
	TArray<FDPWheelEntry> Options;
	int32 Current = -1;
	BuildEntries(Side, Player, Options, Current);
	int32 Free = 0;
	for (const FDPWheelEntry& E : Options) { Free += E.bLocked ? 0 : 1; }
	if (!WheelsAllowed() || Options.Num() < 2)
	{
		S.State = EState::Using;          // no wheel for this form: the trigger simply acts at once
		return;
	}
	// (a wheel with only one power unlocked still opens: the locked ones show greyed, so the player sees what is coming)
	if (IsHoldPower(Side, Player) && CVarDPWheelLatch.GetValueOnGameThread() == 0)
	{
		S.State = EState::Using;          // shield and beams start the instant the trigger is pulled
		S.bFlickOpens = ReadStick(PC).Size() < 0.25f;
		return;
	}
	S.State = EState::Deciding;           // a quick pull will use the power on release; a held one opens the wheel
}

void UDPPowerWheelSubsystem::TriggerReleased(bool bAttack)
{
	const int32 Side = bAttack ? 0 : 1;
	FSide& S = Sides[Side];
	if (OpenSide == Side && !bOpenedByKey)
	{
		CloseWheel(true);
		S.State = EState::Idle;
	}
	else if (S.State == EState::Deciding)
	{
		const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		if (IsHoldPower(Side, Player))
		{
			// a tap on a power that has to stay on (shield, beam): switch it on, or off if it was on
			S.bLatched = !S.bLatched;
			S.LatchTime = GetWorld()->GetRealTimeSeconds();
			S.bSawActive = false;
			S.State = EState::Idle;
		}
		else
		{
			S.State = EState::Pulse;          // it was a tap: press the Blueprint's input for a moment
			S.PulseFrames = 2;
		}
	}
	else if (S.State == EState::Using)
	{
		S.State = EState::Idle;
	}
	S.bFlickOpens = false;
}

void UDPPowerWheelSubsystem::WheelKeyPressed(bool bAttack)
{
	if (OpenSide < 0 && WheelsAllowed())
	{
		OpenWheel(bAttack ? 0 : 1, true);
	}
}

void UDPPowerWheelSubsystem::WheelKeyReleased(bool bAttack)
{
	if (OpenSide == (bAttack ? 0 : 1) && bOpenedByKey)
	{
		CloseWheel(true);
	}
}

bool UDPPowerWheelSubsystem::OpenWheel(int32 Side, bool bByKey)
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	int32 Current = -1;
	BuildEntries(Side, Player, Entries, Current);
	if (!PC || Entries.Num() == 0)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Power wheel: the %s wheel has nothing in it in this form (ghost: %d), so it stays shut"), Side == 0 ? TEXT("attack") : TEXT("defence"), Player && ReadFlag(Player, TEXT("GoneGhost?")) ? 1 : 0);
		return false;
	}
	if (!Widget)
	{
		Widget = CreateWidget<UDPPowerWheelWidget>(PC, UDPPowerWheelWidget::StaticClass());
		if (Widget) { Widget->AddToViewport(60); }
	}
	if (!Widget)
	{
		return false;
	}
	OpenSide = Side;
	bOpenedByKey = bByKey;
	Selected = Side == 0 ? -1 : Current;       // the attack wheel opens with nothing picked: closing it like that puts every attack power away
	MouseStick = FVector2D::ZeroVector;
	Sides[Side].State = EState::Idle;          // a held power that was running stops while the wheel is up
	Sides[Side].bFlickOpens = false;
	Sides[Side].bLatched = false;
	Widget->ShowWheel(Side == 0 ? NSLOCTEXT("DPWheel", "Attack", "ATTACK") : NSLOCTEXT("DPWheel", "Defence", "DEFENCE"),
		Side == 0 ? FLinearColor(0.35f, 1.f, 0.4f) : FLinearColor(0.35f, 0.7f, 1.f), Entries, Selected);
	SavedDilation = UGameplayStatics::GetGlobalTimeDilation(this);
	UGameplayStatics::SetGlobalTimeDilation(this, FMath::Clamp(CVarDPWheelSlow.GetValueOnGameThread(), 0.05f, 1.f));
	PC->SetIgnoreLookInput(true);              // the stick points at powers now, not the camera
	bLookIgnored = true;
	UGameSoundLibrary::PlayGameSound(this, TEXT("WheelOpen"));
	UE_LOG(LogDannyPhantom, Log, TEXT("Power wheel: %s wheel opened with %d powers"), Side == 0 ? TEXT("attack") : TEXT("defence"), Entries.Num());
	return true;
}

void UDPPowerWheelSubsystem::CloseWheel(bool bEquip)
{
	const int32 Side = OpenSide;
	OpenSide = -1;
	if (Side < 0)
	{
		return;
	}
	UGameplayStatics::SetGlobalTimeDilation(this, SavedDilation > 0.f ? SavedDilation : 1.f);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (bLookIgnored) { PC->SetIgnoreLookInput(false); }
	}
	bLookIgnored = false;
	if (Widget)
	{
		Widget->HideWheel();
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("WheelClose"));
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (bEquip && Player && Side == 0 && Selected < 0)
	{
		UDPCombatSubsystem::ClearOffensive();
	}
	if (bEquip && Player && Entries.IsValidIndex(Selected) && !Entries[Selected].bLocked)
	{
		if (Side == 0) { UDPCombatSubsystem::EquipOffensive(Player, Entries[Selected].Number); }
		else { UDPCombatSubsystem::EquipDefensive(this, Entries[Selected].Number); }
	}
}

void UDPPowerWheelSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const double Now = GetWorld()->GetRealTimeSeconds();

	if (OpenSide >= 0)
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		if (!IsValid(Player) || !PC || (Missions && Missions->IsCutscenePlaying()))
		{
			CloseWheel(false);      // he died, or a cutscene began: put time back and pick nothing
		}
		else
		{
			const FVector2D Stick = ReadStick(PC);
			if (Stick.Size() >= StickDeadZone && Entries.Num() > 0)
			{
				float Angle = FMath::Atan2(Stick.X, Stick.Y);           // 0 = up, growing clockwise, like the picture
				if (Angle < 0.f) { Angle += 2.f * PI; }
				const int32 Index = FMath::RoundToInt(Angle / (2.f * PI / Entries.Num())) % Entries.Num();
				if (!Entries[Index].bLocked && Index != Selected)
				{
					Selected = Index;
					Widget->SetSelected(Selected);
				}
			}
			// below the dead zone nothing changes: the last pick stays lit
		}
	}

	for (int32 Side = 0; Side < 2; ++Side)
	{
		FSide& S = Sides[Side];
		if (S.bLatched)
		{
			// a tapped-on shield or beam: keep its button "held" until the next tap, or until it ends by itself
			const TCHAR* Flag = Side == 1 ? TEXT("isBlocking?") : (UDPCombatSubsystem::GetOffensiveNumber(Player) == 2 ? TEXT("IceBeamActive") : TEXT("BeamActive"));
			const bool bActive = IsValid(Player) && ReadFlag(Player, Flag);
			S.bSawActive |= bActive;
			const double On = Now - S.LatchTime;
			if (!IsValid(Player) || !IsHoldPower(Side, Player) || (S.bSawActive && !bActive) || (!S.bSawActive && On > 1.0) || (Side == 0 && On > 8.0))
			{
				S.bLatched = false;       // it broke, ran out, never started, or the power was changed
			}
			else
			{
				Feed(Side);
			}
		}
		switch (S.State)
		{
		case EState::Deciding:
			if (!IsValid(Player)) { S.State = EState::Idle; }
			else if (Now - S.PressTime >= CVarDPWheelHold.GetValueOnGameThread() && OpenSide < 0)
			{
				if (!OpenWheel(Side, false)) { S.State = EState::Idle; }
			}
			break;
		case EState::Using:
			Feed(Side);
			if (S.bFlickOpens)
			{
				if (Now - S.PressTime > FlickWindow) { S.bFlickOpens = false; }
				else if (Now - S.PressTime > 0.05 && OpenSide < 0 && ReadStick(PC).Size() > FlickPush && WheelsAllowed())
				{
					OpenWheel(Side, false);       // pull then flick: the wheel, even with a held power equipped
				}
			}
			break;
		case EState::Pulse:
			Feed(Side);
			if (--S.PulseFrames <= 0) { S.State = EState::Idle; }
			break;
		default:
			break;
		}
	}
}
