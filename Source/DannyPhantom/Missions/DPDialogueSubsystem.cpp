#include "Missions/DPDialogueSubsystem.h"

#include "DannyPhantom.h"
#include "Components/AudioComponent.h"
#include "Engine/DataTable.h"
#include "Sound/SoundBase.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UI/DPDialogueWidget.h"
#include "UObject/UnrealType.h"

namespace
{
	const TCHAR* DialogueTablePath = TEXT("/Game/DialogueSystem/DT_Dialogue.DT_Dialogue");

	/** User-defined struct fields are named like "Speaker_5_096D...", so match the start. */
	bool FieldIs(const FProperty* Prop, const TCHAR* Key)
	{
		const FString Name = Prop->GetName();
		return Name.Equals(Key) || Name.StartsWith(FString(Key) + TEXT("_"));
	}

	FText ReadText(const FProperty* Prop, const void* Ptr)
	{
		if (const FTextProperty* P = CastField<FTextProperty>(Prop)) { return P->GetPropertyValue(Ptr); }
		if (const FNameProperty* P = CastField<FNameProperty>(Prop)) { return FText::FromName(P->GetPropertyValue(Ptr)); }
		if (const FStrProperty* P = CastField<FStrProperty>(Prop)) { return FText::FromString(P->GetPropertyValue(Ptr)); }
		return FText::GetEmpty();
	}

	bool ReadRow(const UDataTable* Table, FName RowName, FDPDialogueLine& Out)
	{
		const uint8* Row = Table->FindRowUnchecked(RowName);
		if (!Row)
		{
			return false;
		}
		Out.RowName = RowName;
		for (TFieldIterator<FProperty> It(Table->GetRowStruct()); It; ++It)
		{
			const FProperty* Prop = *It;
			const void* Ptr = Prop->ContainerPtrToValuePtr<void>(Row);
			if (FieldIs(Prop, TEXT("Speaker")))
			{
				Out.Speaker = ReadText(Prop, Ptr);
			}
			else if (FieldIs(Prop, TEXT("Line")))
			{
				Out.Line = ReadText(Prop, Ptr);
			}
			else if (FieldIs(Prop, TEXT("Portrait")))
			{
				if (const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Prop))
				{
					Out.Portrait = Cast<UTexture2D>(P->GetObjectPropertyValue(Ptr));
				}
				else if (const FSoftObjectProperty* S = CastField<FSoftObjectProperty>(Prop))
				{
					Out.Portrait = Cast<UTexture2D>(S->GetPropertyValue(Ptr).LoadSynchronous());
				}
			}
			else if (FieldIs(Prop, TEXT("AutoDismissTime")))
			{
				if (const FDoubleProperty* D = CastField<FDoubleProperty>(Prop)) { Out.Duration = static_cast<float>(D->GetPropertyValue(Ptr)); }
				else if (const FFloatProperty* F = CastField<FFloatProperty>(Prop)) { Out.Duration = F->GetPropertyValue(Ptr); }
			}
			else if (FieldIs(Prop, TEXT("CameraTargetTag")))
			{
				if (const FNameProperty* N = CastField<FNameProperty>(Prop)) { Out.CameraTag = N->GetPropertyValue(Ptr); }
			}
		}
		return true;
	}
}

TArray<FDPDialogueLine> UDPDialogueSubsystem::LoadScene(FName Scene)
{
	TArray<FDPDialogueLine> Result;
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, DialogueTablePath);
	if (!Table || Scene.IsNone())
	{
		return Result;
	}
	for (int32 i = 1; i < 200; ++i)
	{
		FDPDialogueLine Line;
		const FString Base = Scene.ToString();
		if (ReadRow(Table, FName(*FString::Printf(TEXT("%s_%d"), *Base, i)), Line)
			|| ReadRow(Table, FName(*FString::Printf(TEXT("%s_%02d"), *Base, i)), Line))
		{
			Result.Add(Line);
		}
		else
		{
			break;
		}
	}
	if (Result.Num() == 0)
	{
		FDPDialogueLine Line;
		if (ReadRow(Table, Scene, Line))
		{
			Result.Add(Line);
		}
	}
	return Result;
}

APlayerController* UDPDialogueSubsystem::GetPlayer() const
{
	return GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
}

bool UDPDialogueSubsystem::PlayDialogue(FName Scene)
{
	TArray<FDPDialogueLine> NewLines = LoadScene(Scene);
	if (NewLines.Num() == 0)
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("Dialogue scene '%s' has no rows in DT_Dialogue"), *Scene.ToString());
		return false;
	}
	if (IsPlaying())
	{
		Finish();
	}
	APlayerController* PC = GetPlayer();
	if (!PC)
	{
		return false;
	}
	CurrentScene = Scene;
	Lines = MoveTemp(NewLines);
	OriginalViewTarget = PC->GetViewTarget();
	if (!Widget || Widget->GetOwningPlayer() != PC)
	{
		Widget = CreateWidget<UDPDialogueWidget>(PC, UDPDialogueWidget::StaticClass());
	}
	if (Widget && !Widget->IsInViewport())
	{
		Widget->AddToViewport(50);
	}
	ShowLine(0);
	return true;
}

void UDPDialogueSubsystem::ShowLine(int32 Index)
{
	if (!Lines.IsValidIndex(Index))
	{
		Finish();
		return;
	}
	LineIndex = Index;
	const FDPDialogueLine& Line = Lines[Index];
	if (Widget)
	{
		Widget->SetLine(Line.Speaker, Line.Line, Line.Portrait);
	}
	APlayerController* PC = GetPlayer();
	if (PC && !Line.CameraTag.IsNone())
	{
		TArray<AActor*> Targets;
		UGameplayStatics::GetAllActorsWithTag(PC, Line.CameraTag, Targets);
		if (Targets.Num() > 0)
		{
			PC->SetViewTargetWithBlend(Targets[0], 0.5f);
		}
	}
	float Seconds = Line.Duration > 0.f ? Line.Duration : FMath::Clamp(1.5f + Line.Line.ToString().Len() * 0.055f, 2.5f, 9.f);
	StopVoice();
	if (!Line.RowName.IsNone())
	{
		const FString Name = Line.RowName.ToString();
		const FString Path = FString::Printf(TEXT("/Game/Audio/Dialogue/Voice/%s.%s"), *Name, *Name);
		if (USoundBase* Clip = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			Voice = UGameplayStatics::SpawnSound2D(PC ? static_cast<UObject*>(PC) : GetGameInstance(), Clip);
			const float ClipSeconds = Clip->GetDuration();
			if (ClipSeconds > 0.f && ClipSeconds < 60.f)
			{
				Seconds = FMath::Max(Seconds, ClipSeconds + 0.4f);
			}
		}
	}
	GetGameInstance()->GetTimerManager().SetTimer(LineTimer, FTimerDelegate::CreateUObject(this, &UDPDialogueSubsystem::AdvanceLine), Seconds, false);
}

void UDPDialogueSubsystem::AdvanceLine()
{
	if (IsPlaying())
	{
		ShowLine(LineIndex + 1);
	}
}

void UDPDialogueSubsystem::StopDialogue()
{
	if (IsPlaying())
	{
		Finish();
	}
}

void UDPDialogueSubsystem::StopVoice()
{
	if (Voice)
	{
		Voice->Stop();
		Voice = nullptr;
	}
}

void UDPDialogueSubsystem::Finish()
{
	StopVoice();
	if (GetGameInstance())
	{
		GetGameInstance()->GetTimerManager().ClearTimer(LineTimer);
	}
	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	APlayerController* PC = GetPlayer();
	if (PC)
	{
		AActor* Back = PC->GetPawn() ? static_cast<AActor*>(PC->GetPawn()) : OriginalViewTarget.Get();
		if (Back && PC->GetViewTarget() != Back)
		{
			PC->SetViewTargetWithBlend(Back, 0.5f);
		}
	}
	const FName Scene = CurrentScene;
	Lines.Reset();
	CurrentScene = NAME_None;
	OnDialogueFinished.Broadcast(Scene);
	OnDialogueFinishedNative.Broadcast(Scene);
}
