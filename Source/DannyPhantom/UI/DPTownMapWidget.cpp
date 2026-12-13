#include "UI/DPTownMapWidget.h"
#include "Audio/SndGameSound.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Missions/DPMissionSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "World/DPZoneSubsystem.h"
#include "Reputation/DPReputationGlue.h"
#include "Reputation/RepSubsystem.h"
#include "Components/BoxComponent.h"

TWeakObjectPtr<UDPTownMapWidget> UDPTownMapWidget::Current;

namespace
{
	bool ReadPoint(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.IsValid() || !Object->TryGetArrayField(Field, Values) || !Values || Values->Num() < 2)
		{
			return false;
		}
		Out = FVector((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), 0.0);
		return true;
	}
}

bool UDPTownMapWidget::IsOpen()
{
	return Current.IsValid() && Current->IsInViewport();
}

void UDPTownMapWidget::Toggle(APlayerController* Player)
{
	if (IsOpen())
	{
		UGameSoundLibrary::PlayGameSound(Player, TEXT("MenuBack"));
		Current->Restore();
		Current->RemoveFromParent();
		return;
	}
	if (!Player || UGameplayStatics::IsGamePaused(Player))
	{
		return;
	}
	if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(Player))
	{
		if (Missions->IsCutscenePlaying()) { return; }
	}
	UDPTownMapWidget* Map = CreateWidget<UDPTownMapWidget>(Player, UDPTownMapWidget::StaticClass());
	if (!Map)
	{
		return;
	}
	Map->SetIsFocusable(true);
	Map->OpenedAt = FPlatformTime::Seconds();
	Map->TakeWidget();
	Map->Populate(Player);
	Map->AddToViewport(55);
	UGameSoundLibrary::PlayGameSound(Player, TEXT("MenuOpen"));
	Current = Map;
	UGameplayStatics::SetGamePaused(Player, true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Map->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->SetInputMode(Mode);
	Player->bShowMouseCursor = true;
}

void UDPTownMapWidget::Restore()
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

void UDPTownMapWidget::NativeDestruct()
{
	Restore();      // however it went away, the game gets its controls and its clock back
	Super::NativeDestruct();
}

FReply UDPTownMapWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (FPlatformTime::Seconds() - OpenedAt > 0.25 && !InKeyEvent.IsRepeat()
		&& (Key == EKeys::Escape || Key == EKeys::M || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Left))
	{
		Restore();
		RemoveFromParent();
	}
	return FReply::Handled();
}

TSharedRef<SWidget> UDPTownMapWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UDPTownMapWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	UBorder* Dark = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dark"));
	Dark->SetBrushColor(FLinearColor(0.01f, 0.03f, 0.02f, 0.88f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dark))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	Title->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 30));
	Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.f, 0.45f)));
	Title->SetText(NSLOCTEXT("DPMap", "Title", "TOWN MAP"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Title))
	{
		S->SetAnchors(FAnchors(0.5f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(FVector2D(0.f, 28.f));
		S->SetAutoSize(true);
	}
	UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Hint"));
	Hint->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 15));
	Hint->SetText(NSLOCTEXT("DPMap", "Hint", "North is up.   Green: haunted   Amber: contested   Blue: freed   Yellow: shop   White: bus stop        B / Esc / M: close"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Hint))
	{
		S->SetAnchors(FAnchors(0.5f, 1.f));
		S->SetAlignment(FVector2D(0.5f, 1.f));
		S->SetPosition(FVector2D(0.f, -24.f));
		S->SetAutoSize(true);
	}
	MapCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MapCanvas"));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(MapCanvas))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetPosition(FVector2D(0.f, 6.f));
		S->SetSize(MapSize);
	}
}

FVector2D UDPTownMapWidget::ToMap(const FVector& World) const
{
	// north (+X) up, east (+Y) right
	return FVector2D(Pad.X + (World.Y - WorldMin.Y) * Scale, Pad.Y + (WorldMax.X - World.X) * Scale);
}

UBorder* UDPTownMapWidget::AddBox(const FString& Name, FVector2D Centre, FVector2D Size, FLinearColor Colour, int32 Z, float Angle)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_%d"), *Name, Made++));
	Box->SetBrushColor(Colour);
	if (UCanvasPanelSlot* S = MapCanvas->AddChildToCanvas(Box))
	{
		S->SetPosition(Centre - Size * 0.5);
		S->SetSize(Size);
		S->SetZOrder(Z);
	}
	if (!FMath::IsNearlyZero(Angle)) { Box->SetRenderTransformAngle(Angle); }
	return Box;
}

UTextBlock* UDPTownMapWidget::AddLabel(const FString& Name, const FText& Text, FVector2D At, int32 FontSize, FLinearColor Colour, int32 Z)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("%s_%d"), *Name, Made++));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FontSize));
	Label->SetColorAndOpacity(FSlateColor(Colour));
	Label->SetShadowOffset(FVector2D(1.f, 1.f));
	Label->SetJustification(ETextJustify::Center);
	Label->SetText(Text);
	if (UCanvasPanelSlot* S = MapCanvas->AddChildToCanvas(Label))
	{
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(At);
		S->SetAutoSize(true);
		S->SetZOrder(Z);
	}
	return Label;
}

void UDPTownMapWidget::Populate(APlayerController* Player)
{
	if (!MapCanvas || !Player)
	{
		return;
	}
	// the baked roads and places
	TSharedPtr<FJsonObject> Data;
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/TownMap.json"))))
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Data);
	}
	const TArray<TSharedPtr<FJsonValue>>* Bounds = nullptr;
	if (Data.IsValid() && Data->TryGetArrayField(TEXT("bounds"), Bounds) && Bounds && Bounds->Num() >= 4)
	{
		WorldMin = FVector2D((*Bounds)[0]->AsNumber(), (*Bounds)[1]->AsNumber());
		WorldMax = FVector2D((*Bounds)[2]->AsNumber(), (*Bounds)[3]->AsNumber());
	}
	const FVector2D Span(FMath::Max(WorldMax.Y - WorldMin.Y, 1.0), FMath::Max(WorldMax.X - WorldMin.X, 1.0));      // across, up
	Scale = FMath::Min(MapSize.X / Span.X, MapSize.Y / Span.Y);
	Pad = (MapSize - Span * Scale) * 0.5;
	AddBox(TEXT("Ground"), MapSize * 0.5, Span * Scale, FLinearColor(0.07f, 0.12f, 0.08f, 0.9f), 0);

	// zones, tinted by state
	UDPZoneSubsystem* Zones = UDPZoneSubsystem::Get(Player);
	if (Zones)
	{
		for (const TWeakObjectPtr<ADPZoneArea>& Weak : Zones->GetAreas())
		{
			const ADPZoneArea* A = Weak.Get();
			if (!A)
			{
				continue;
			}
			const EDPZoneLook Look = Zones->GetZoneLook(A->Zone);
			const FVector Extent = A->Area->GetScaledBoxExtent();
			FLinearColor Tint = UDPZoneSubsystem::LookColour(Look);
			Tint.A = Look == EDPZoneLook::Quiet ? 0.10f : 0.24f;
			const FVector2D Centre = ToMap(A->GetActorLocation());
			AddBox(TEXT("Zone"), Centre, FVector2D(Extent.Y * 2.0 * Scale - 3.0, Extent.X * 2.0 * Scale - 3.0), Tint, 1);
			AddLabel(TEXT("ZoneName"), FText::Format(NSLOCTEXT("DPMap", "ZoneLabel", "{0}\n{1}"), UDPZoneSubsystem::ZoneName(A->Zone), UDPZoneSubsystem::LookText(Look)),
				Centre - FVector2D(0.0, Extent.X * Scale - 6.0), 11, UDPZoneSubsystem::LookColour(Look), 5);
		}
	}
	// roads
	const TArray<TSharedPtr<FJsonValue>>* Segments = nullptr;
	if (Data.IsValid() && Data->TryGetArrayField(TEXT("segments"), Segments) && Segments)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Segments)
		{
			FVector A, B;
			const TSharedPtr<FJsonObject> Segment = Value->AsObject();
			if (ReadPoint(Segment, TEXT("a"), A) && ReadPoint(Segment, TEXT("b"), B))
			{
				const FVector2D PA = ToMap(A), PB = ToMap(B);
				const FVector2D D = PB - PA;
				AddBox(TEXT("Road"), (PA + PB) * 0.5, FVector2D(D.Size() + 6.0, 6.0), FLinearColor(0.75f, 0.75f, 0.72f, 0.95f), 2, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
			}
		}
	}
	// places
	const TArray<TSharedPtr<FJsonValue>>* Places = nullptr;
	if (Data.IsValid() && Data->TryGetArrayField(TEXT("pois"), Places) && Places)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Places)
		{
			const TSharedPtr<FJsonObject> Place = Value->AsObject();
			FVector At;
			if (!ReadPoint(Place, TEXT("at"), At))
			{
				continue;
			}
			const FString Kind = Place->GetStringField(TEXT("kind"));
			const FLinearColor Colour = Kind == TEXT("shop") ? FLinearColor(1.f, 0.85f, 0.2f) : Kind == TEXT("bus") ? FLinearColor(1.f, 1.f, 1.f)
				: Kind == TEXT("home") ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(0.8f, 0.7f, 1.f);
			const FVector2D P = ToMap(At);
			AddBox(TEXT("Place"), P, FVector2D(11.0, 11.0), Colour, 6);
			AddLabel(TEXT("PlaceName"), FText::FromString(Place->GetStringField(TEXT("name"))), P + FVector2D(0.0, 7.0), 10, Colour, 7);
		}
	}
	// the current objective
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(Player))
	{
		if (const AActor* Target = Missions->ResolveWaypointActor(Player->GetWorld()))
		{
			const FVector2D P = ToMap(Target->GetActorLocation());
			AddBox(TEXT("Objective"), P, FVector2D(16.0, 16.0), FLinearColor(0.35f, 1.f, 0.45f), 8, 45.f);
			AddLabel(TEXT("ObjectiveName"), NSLOCTEXT("DPMap", "Objective", "Objective"), P + FVector2D(0.0, 11.0), 11, FLinearColor(0.35f, 1.f, 0.45f), 9);
		}
	}
	// Danny, with a nose showing which way he faces
	if (const APawn* Pawn = Player->GetPawn())
	{
		const FVector2D P = ToMap(Pawn->GetActorLocation());
		const float Yaw = FMath::DegreesToRadians(Pawn->GetActorRotation().Yaw);
		AddBox(TEXT("You"), P, FVector2D(14.0, 14.0), FLinearColor(0.2f, 0.95f, 1.f), 10);
		AddBox(TEXT("YouNose"), P + FVector2D(FMath::Sin(Yaw), -FMath::Cos(Yaw)) * 12.0, FVector2D(7.0, 7.0), FLinearColor(1.f, 1.f, 1.f), 11);
		AddLabel(TEXT("YouName"), NSLOCTEXT("DPMap", "You", "You"), P + FVector2D(0.0, 9.0), 11, FLinearColor(0.2f, 0.95f, 1.f), 12);
	}
	// how the town feels about Phantom, along the bottom
	if (const URepSubsystem* Rep = URepSubsystem::Get(Player))
	{
		const ERepReaction Feeling = Rep->ReactionFor(Rep->GetTown());
		static const FLinearColor Colours[] = { FLinearColor(1.f, 0.35f, 0.3f), FLinearColor(1.f, 0.7f, 0.3f), FLinearColor(0.85f, 0.85f, 0.85f), FLinearColor(0.5f, 1.f, 0.6f), FLinearColor(0.4f, 0.9f, 1.f) };
		AddLabel(TEXT("TownFeeling"), FText::Format(NSLOCTEXT("DPMap", "TownFeeling", "How the town feels about Phantom: {0} ({1})"), UDPReputationGlue::FeelingWord(Feeling), FText::AsNumber(FMath::RoundToInt(Rep->GetTown()))),
			FVector2D(MapSize.X * 0.5, MapSize.Y - 26.0), 13, Colours[FMath::Clamp(static_cast<int32>(Feeling), 0, 4)], 13);
	}
}
