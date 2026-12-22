#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DPTownMapWidget.generated.h"

class UCanvasPanel;
class APlayerController;

/**
 * A simple full-screen town map, built in code: the roads (from Content/Data/TownMap.json, written by the map bake
 * script), the zones tinted by their state, shops, bus stops and landmarks, the current objective and where Danny is.
 * North (the world's +X) is up. Opens with the map button; pauses the game while it is up.
 */
UCLASS()
class DANNYPHANTOM_API UDPTownMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Opens the map, or closes it if it is open. */
	static void Toggle(APlayerController* Player);
	static bool IsOpen();

	/** Opens the map with one place marked "Go here" (a pulsing ring), e.g. where a mission step sends Danny next. */
	static void OpenWithTarget(APlayerController* Player, const FVector& Where);

	/**
	 * Called for every key before anything else sees it (see DPInputDeviceSubsystem). While the map is up, its close
	 * keys (B, Start, View, Esc, M, Backspace) close it whatever has the keyboard focus; true if the key was the map's.
	 */
	static bool HandleKeyWhileOpen(const FKeyEvent& Event);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:
	static bool IsCloseKey(const FKey& Key);
	void CloseNow(const TCHAR* Why);

	UFUNCTION()
	void HandleCloseClicked();

	void BuildTree();
	void Populate(APlayerController* Player);
	void Restore();
	FVector2D ToMap(const FVector& World) const;
	class UBorder* AddBox(const FString& Name, FVector2D Centre, FVector2D Size, FLinearColor Colour, int32 Z, float Angle = 0.f);
	class UTextBlock* AddLabel(const FString& Name, const FText& Text, FVector2D At, int32 FontSize, FLinearColor Colour, int32 Z);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> MapCanvas;

	FVector2D WorldMin = FVector2D(-78000.0, -66000.0);
	FVector2D WorldMax = FVector2D(-7000.0, 4000.0);
	FVector2D MapSize = FVector2D(1180.0, 760.0);
	double Scale = 0.01;
	FVector2D Pad = FVector2D::ZeroVector;
	int32 Made = 0;
	double OpenedAt = 0.0;
	bool bRestored = false;
	static TWeakObjectPtr<UDPTownMapWidget> Current;
	static TOptional<FVector> Highlight;
	UPROPERTY(Transient)
	TObjectPtr<class UBorder> HighlightRing;
	static double ClosedAt;
};
