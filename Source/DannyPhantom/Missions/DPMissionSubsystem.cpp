#include "Missions/DPMissionSubsystem.h"

#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionActors.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UI/DPMissionHudWidget.h"
#include "UObject/UObjectGlobals.h"
#include "LevelSequence.h"
#include "Misc/PackageName.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneSequencePlaybackSettings.h"

static TAutoConsoleVariable<int32> CVarDPAutoPlayOnStart(
	TEXT("DP.AutoPlayOnStart"), 0, TEXT("1 = every mission plays itself as soon as it starts (testing)."), ECVF_Default);

void UDPMissionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDPProgressSubsystem>();
	UDPDialogueSubsystem* Dialogue = Collection.InitializeDependency<UDPDialogueSubsystem>();
	if (Dialogue)
	{
		Dialogue->OnDialogueFinishedNative.AddUObject(this, &UDPMissionSubsystem::HandleDialogueFinished);
	}
	PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UDPMissionSubsystem::HandlePostLoadMap);
}

void UDPMissionSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
	Super::Deinitialize();
}

UDPMissionSubsystem* UDPMissionSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UDPMissionSubsystem>() : nullptr;
}

bool UDPMissionSubsystem::StartMission(UDPMissionData* Mission)
{
	if (!Mission)
	{
		return false;
	}
	if (ActiveMission)
	{
		AbandonMission();
	}
	ActiveMission = Mission;
	ObjectiveIndex = INDEX_NONE;
	ObjectiveProgress = 0;
	UE_LOG(LogDannyPhantom, Log, TEXT("Mission started: %s"), *Mission->MissionId.ToString());
	OnMissionStarted.Broadcast(Mission);
	RefreshHud();
	if (CVarDPAutoPlayOnStart.GetValueOnGameThread() != 0 && !bAutoPlay)
	{
		SetAutoPlay(true);
	}
	PlayThen(Mission->DialogueOnStart, [this]() { BeginObjective(0); });
	return true;
}

void UDPMissionSubsystem::AbandonMission()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(WaitTimer);
	}
	AfterDialogue = nullptr;
	ActiveMission = nullptr;
	ObjectiveIndex = INDEX_NONE;
	RefreshHud();
}

bool UDPMissionSubsystem::GetCurrentObjective(FDPObjective& OutObjective) const
{
	if (ActiveMission && ActiveMission->Objectives.IsValidIndex(ObjectiveIndex))
	{
		OutObjective = ActiveMission->Objectives[ObjectiveIndex];
		return true;
	}
	return false;
}

bool UDPMissionSubsystem::IsCurrentObjective(EDPObjectiveType Type, FName Tag) const
{
	FDPObjective Objective;
	return !bObjectiveDone && GetCurrentObjective(Objective) && Objective.Type == Type && (Objective.TargetTag.IsNone() || Objective.TargetTag == Tag);
}

void UDPMissionSubsystem::PlayThen(FName Scene, TFunction<void()> Then)
{
	UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
	if (!Scene.IsNone() && Dialogue && Dialogue->PlayDialogue(Scene))
	{
		AfterDialogue = MoveTemp(Then);
		AfterDialogueScene = Scene;
		return;
	}
	Then();
}

void UDPMissionSubsystem::HandleDialogueFinished(FName Scene)
{
	if (bCutsceneActive && !bCutsceneEnding && Scene == CutsceneDialogueScene)
	{
		bCutsceneDialogueDone = true;
		MaybeEndCutscene();
		return;
	}
	if (AfterDialogue && Scene == AfterDialogueScene)
	{
		TFunction<void()> Then = MoveTemp(AfterDialogue);
		AfterDialogue = nullptr;
		Then();
	}
}

void UDPMissionSubsystem::BeginObjective(int32 Index)
{
	if (!ActiveMission)
	{
		return;
	}
	if (!ActiveMission->Objectives.IsValidIndex(Index))
	{
		FinishMission();
		return;
	}
	ObjectiveIndex = Index;
	ObjectiveProgress = 0;
	bObjectiveDone = false;
	const FDPObjective& Objective = ActiveMission->Objectives[Index];
	UE_LOG(LogDannyPhantom, Log, TEXT("Objective %d: %s"), Index, *Objective.Text.ToString());
	if (Objective.StartFollowing.Num() > 0 || Objective.StopFollowing.Num() > 0)
	{
		for (EDPCompanion C : Objective.StopFollowing) { StoryFollowers.Remove(C); }
		for (EDPCompanion C : Objective.StartFollowing) { StoryFollowers.Add(C); }
		ApplyFollowers();
	}
	RefreshHud();
	OnObjectiveChanged.Broadcast(Index);

	switch (Objective.Type)
	{
	case EDPObjectiveType::Cutscene:
		StartCutscene(Objective);
		return;
	case EDPObjectiveType::ReachMap:
		if (IsInMap(Objective.TargetTag))
		{
			GetGameInstance()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::CompleteObjective));
		}
		break;
	case EDPObjectiveType::PlayDialogue:
		PlayThen(Objective.TargetTag, [this]() { CompleteObjective(); });
		return;
	case EDPObjectiveType::Wait:
		GetGameInstance()->GetTimerManager().SetTimer(WaitTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::CompleteObjective),
			FMath::Max(0.1f, Objective.WaitSeconds), false);
		break;
	default:
		break;
	}
	if (!Objective.DialogueOnStart.IsNone())
	{
		if (UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>())
		{
			Dialogue->PlayDialogue(Objective.DialogueOnStart);
		}
	}
}

void UDPMissionSubsystem::ReportObjectiveEvent(EDPObjectiveType Type, FName Tag, int32 Amount)
{
	if (!IsCurrentObjective(Type, Tag))
	{
		return;
	}
	const FDPObjective& Objective = ActiveMission->Objectives[ObjectiveIndex];
	ObjectiveProgress += FMath::Max(1, Amount);
	const bool bWholeWave = Type == EDPObjectiveType::DefeatGhosts && Objective.Count <= 0;
	if (!bWholeWave && ObjectiveProgress >= FMath::Max(1, Objective.Count))
	{
		CompleteObjective();
	}
	else
	{
		RefreshHud();
	}
}

void UDPMissionSubsystem::ReportWaveCleared(FName WaveTag)
{
	FDPObjective Objective;
	if (IsCurrentObjective(EDPObjectiveType::DefeatGhosts, WaveTag) && GetCurrentObjective(Objective) && Objective.Count <= 0)
	{
		CompleteObjective();
	}
}

void UDPMissionSubsystem::SkipObjective()
{
	if (TrySkipCutscene())
	{
		return;
	}
	if (ActiveMission && ActiveMission->Objectives.IsValidIndex(ObjectiveIndex) && !bObjectiveDone)
	{
		if (UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>())
		{
			AfterDialogue = nullptr;
			Dialogue->StopDialogue();
		}
		CompleteObjective();
	}
}

void UDPMissionSubsystem::CompleteObjective()
{
	if (!ActiveMission || !ActiveMission->Objectives.IsValidIndex(ObjectiveIndex) || bObjectiveDone)
	{
		return;
	}
	bObjectiveDone = true;
	GetGameInstance()->GetTimerManager().ClearTimer(WaitTimer);
	const FDPObjective Objective = ActiveMission->Objectives[ObjectiveIndex];
	if (Objective.Type != EDPObjectiveType::Cutscene)
	{
		TeleportPlayerToTag(Objective.TeleportPlayerTo);
	}
	if (UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>())
	{
		for (EDPPower Power : Objective.UnlockPowers) { Progress->UnlockPower(Power); }
		for (const FName& Flag : Objective.SetStoryFlags) { Progress->SetStoryFlag(Flag); }
	}
	const int32 Next = ObjectiveIndex + 1;
	PlayThen(Objective.DialogueOnComplete, [this, Next]() { BeginObjective(Next); });
}

void UDPMissionSubsystem::FinishMission()
{
	UDPMissionData* Mission = ActiveMission;
	if (!Mission)
	{
		return;
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Mission complete: %s"), *Mission->MissionId.ToString());
	auto Wrapup = [this, Mission]()
	{
		if (UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>())
		{
			for (EDPPower Power : Mission->RewardPowers) { Progress->UnlockPower(Power); }
			for (EDPCompanion Companion : Mission->RewardCompanions) { Progress->UnlockCompanion(Companion); }
			for (const TPair<EDPZone, EDPZoneState>& Change : Mission->ZoneChanges) { Progress->SetZoneState(Change.Key, Change.Value); }
			for (EDPZone Zone : Mission->LiberateZones) { Progress->LiberateZone(Zone); }
			for (const FName& Flag : Mission->RewardStoryFlags) { Progress->SetStoryFlag(Flag); }
			Progress->AddUpgradePoints(Mission->RewardUpgradePoints);
			Progress->CompleteMission(Mission->MissionId);
			Progress->SaveProgress();
		}
		ActiveMission = nullptr;
		ObjectiveIndex = INDEX_NONE;
		if (UDPMissionHudWidget* Widget = EnsureHud())
		{
			Widget->SetObjective(FText::Format(NSLOCTEXT("DP", "MissionComplete", "Mission complete: {0}"), Mission->Title), FText::GetEmpty());
			GetGameInstance()->GetTimerManager().SetTimer(HudClearTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::RefreshHud), 4.f, false);
		}
		OnMissionCompleted.Broadcast(Mission);

		UDPMissionData* NextMission = Mission->NextMission.LoadSynchronous();
		if (!Mission->TravelToMapOnComplete.IsNull())
		{
			if (NextMission)
			{
				ActiveMission = NextMission;   // started after the new map loads
				ObjectiveIndex = INDEX_NONE - 1;
			}
			UGameplayStatics::OpenLevelBySoftObjectPtr(GetGameInstance()->GetFirstLocalPlayerController(), Mission->TravelToMapOnComplete);
		}
		else if (NextMission)
		{
			StartMission(NextMission);
		}
	};
	PlayThen(Mission->DialogueOnComplete, Wrapup);
}

void UDPMissionSubsystem::HandlePostLoadMap(UWorld* World)
{
	Hud = nullptr;
	if (StoryFollowers.Num() > 0)
	{
		// after the teleporter has put the player in place
		GetGameInstance()->GetTimerManager().SetTimer(FollowerTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::ApplyFollowers), 1.0f, false);
	}
	if (bCutsceneActive)
	{
		GetGameInstance()->GetTimerManager().ClearTimer(CutsceneTimer);
		GetGameInstance()->GetTimerManager().ClearTimer(CutsceneDialogueTimer);
		bCutsceneActive = false;
		CutsceneActor = nullptr;
	}
	if (ActiveMission && ObjectiveIndex == INDEX_NONE - 1)
	{
		UDPMissionData* Pending = ActiveMission;
		ActiveMission = nullptr;
		GetGameInstance()->GetTimerManager().SetTimerForNextTick([this, Pending]() { StartMission(Pending); });
		return;
	}
	if (ActiveMission)
	{
		GetGameInstance()->GetTimerManager().SetTimerForNextTick([this]()
		{
			RefreshHud();
			OnObjectiveChanged.Broadcast(ObjectiveIndex);
			FDPObjective Objective;
			if (GetCurrentObjective(Objective) && Objective.Type == EDPObjectiveType::ReachMap && !bObjectiveDone && IsInMap(Objective.TargetTag))
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("Arrived in %s"), *Objective.TargetTag.ToString());
				CompleteObjective();
			}
		});
	}
}

void UDPMissionSubsystem::ApplyFollowers()
{
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		GetGameInstance()->GetTimerManager().SetTimer(FollowerTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::ApplyFollowers), 0.5f, false);
		return;
	}
	UWorld* World = Pawn->GetWorld();
	for (const EDPCompanion C : { EDPCompanion::Sam, EDPCompanion::Tucker, EDPCompanion::Jazz })
	{
		const float Side = C == EDPCompanion::Sam ? -70.f : C == EDPCompanion::Tucker ? 70.f : 0.f;   // behind Danny, Sam left, Tucker right
		ADPStoryNPC* Found = nullptr;
		for (TActorIterator<ADPStoryNPC> It(World); It; ++It)
		{
			if (It->Companion == C && !It->IsHidden())
			{
				Found = *It;
				break;
			}
		}
		if (StoryFollowers.Contains(C))
		{
			if (!Found && C != EDPCompanion::Jazz)
			{
				const FVector Loc = Pawn->GetActorLocation() - Pawn->GetActorForwardVector() * 250.f + Pawn->GetActorRightVector() * Side;
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				Found = World->SpawnActor<ADPStoryNPC>(ADPStoryNPC::StaticClass(), Loc, Pawn->GetActorRotation(), Params);
				if (Found)
				{
					Found->bSpawnedFollower = true;
					Found->ApplyCompanionDefaults(C);
				}
			}
			if (Found && !Found->IsFollowingPlayer())
			{
				Found->SetFollowPlayer(true, Side);
				UE_LOG(LogDannyPhantom, Log, TEXT("%s is following Danny"), *UEnum::GetValueAsString(C));
			}
		}
		else if (Found && Found->IsFollowingPlayer())
		{
			Found->SetFollowPlayer(false);
			if (Found->bSpawnedFollower)
			{
				Found->Destroy();
			}
		}
	}
}

bool UDPMissionSubsystem::IsInMap(FName MapName) const
{
	const APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World || MapName.IsNone())
	{
		return false;
	}
	const FString Short = UWorld::RemovePIEPrefix(FPackageName::GetShortName(World->GetOutermost()->GetName()));
	return Short.Equals(MapName.ToString(), ESearchCase::IgnoreCase);
}

UDPMissionHudWidget* UDPMissionSubsystem::EnsureHud()
{
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		return nullptr;
	}
	if (!Hud || Hud->GetOwningPlayer() != PC)
	{
		Hud = CreateWidget<UDPMissionHudWidget>(PC, UDPMissionHudWidget::StaticClass());
	}
	if (Hud && !Hud->IsInViewport())
	{
		Hud->AddToViewport(40);
	}
	return Hud;
}

void UDPMissionSubsystem::RefreshHud()
{
	UDPMissionHudWidget* Widget = EnsureHud();
	if (!Widget)
	{
		return;
	}
	FDPObjective Objective;
	if (ActiveMission && GetCurrentObjective(Objective))
	{
		FText Text = Objective.Text;
		if (Objective.Count > 1)
		{
			Text = FText::Format(NSLOCTEXT("DP", "ObjectiveCount", "{0} ({1}/{2})"), Objective.Text, FMath::Min(ObjectiveProgress, Objective.Count), Objective.Count);
		}
		Widget->SetObjective(ActiveMission->Title, Text);
	}
	else if (ActiveMission)
	{
		Widget->SetObjective(ActiveMission->Title, FText::GetEmpty());
	}
	else
	{
		Widget->SetObjective(FText::GetEmpty(), FText::GetEmpty());
	}
	Widget->SetPrompt(Prompt);
}

void UDPMissionSubsystem::SetInteractPrompt(const FText& NewPrompt)
{
	if (!NewPrompt.EqualTo(Prompt))
	{
		Prompt = NewPrompt;
		if (UDPMissionHudWidget* Widget = EnsureHud())
		{
			Widget->SetPrompt(Prompt);
		}
	}
}

// ---- Cutscenes ---------------------------------------------------------------------

void UDPMissionSubsystem::StartCutscene(const FDPObjective& Objective)
{
	bCutsceneActive = true;
	bCutsceneSeqDone = false;
	bCutsceneEnding = false;
	CutsceneDialogueScene = Objective.DialogueOnStart;
	bCutsceneDialogueDone = CutsceneDialogueScene.IsNone();
	CutsceneTeleportTag = Objective.TeleportPlayerTo;
	if (UDPMissionHudWidget* Widget = EnsureHud())
	{
		Widget->SetCutsceneMode(true);
	}

	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	UWorld* World = PC ? PC->GetWorld() : nullptr;
	ULevelSequence* Sequence = Objective.Cutscene.LoadSynchronous();
	float Seconds = 0.f;
	if (World && Sequence)
	{
		FMovieSceneSequencePlaybackSettings Settings;
		Settings.bDisableMovementInput = true;
		Settings.bDisableLookAtInput = true;
		Settings.bHidePlayer = true;
		Settings.bHideHud = true;
		Settings.bPauseAtEnd = true;
		Settings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
		ALevelSequenceActor* SequenceActor = nullptr;
		if (ULevelSequencePlayer* Player = ULevelSequencePlayer::CreateLevelSequencePlayer(World, Sequence, Settings, SequenceActor))
		{
			CutsceneActor = SequenceActor;
			Seconds = static_cast<float>(Player->GetDuration().AsSeconds());
			Player->Play();
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Cutscene: %s (%.1f s)"), Sequence ? *Sequence->GetName() : TEXT("none"), Seconds);

	FTimerManager& Timers = GetGameInstance()->GetTimerManager();
	if (Seconds > 0.f)
	{
		Timers.SetTimer(CutsceneTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::OnCutsceneSequenceDone), Seconds, false);
	}
	else
	{
		bCutsceneSeqDone = true;
	}
	if (!bCutsceneDialogueDone)
	{
		if (Objective.DialogueDelay > 0.f)
		{
			Timers.SetTimer(CutsceneDialogueTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::StartCutsceneDialogue), Objective.DialogueDelay, false);
		}
		else
		{
			StartCutsceneDialogue();
		}
	}
	MaybeEndCutscene();
}

void UDPMissionSubsystem::StartCutsceneDialogue()
{
	if (!bCutsceneActive || bCutsceneEnding)
	{
		return;
	}
	UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
	if (!Dialogue || !Dialogue->PlayDialogue(CutsceneDialogueScene))
	{
		bCutsceneDialogueDone = true;
		MaybeEndCutscene();
	}
}

void UDPMissionSubsystem::OnCutsceneSequenceDone()
{
	bCutsceneSeqDone = true;
	MaybeEndCutscene();
}

void UDPMissionSubsystem::MaybeEndCutscene()
{
	if (bCutsceneActive && !bCutsceneEnding && bCutsceneSeqDone && bCutsceneDialogueDone)
	{
		EndCutscene();
	}
}

bool UDPMissionSubsystem::TrySkipCutscene()
{
	if (!bCutsceneActive || bCutsceneEnding)
	{
		return false;
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Cutscene skipped"));
	EndCutscene();
	return true;
}

void UDPMissionSubsystem::EndCutscene()
{
	if (!bCutsceneActive || bCutsceneEnding)
	{
		return;
	}
	bCutsceneEnding = true;
	FTimerManager& Timers = GetGameInstance()->GetTimerManager();
	Timers.ClearTimer(CutsceneTimer);
	Timers.ClearTimer(CutsceneDialogueTimer);
	UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
	if (Dialogue && Dialogue->IsPlaying())
	{
		Dialogue->StopDialogue();
	}
	if (ALevelSequenceActor* SequenceActor = CutsceneActor.Get())
	{
		if (ULevelSequencePlayer* Player = SequenceActor->GetSequencePlayer())
		{
			Player->Stop();
		}
		SequenceActor->Destroy();
	}
	CutsceneActor = nullptr;
	TeleportPlayerToTag(CutsceneTeleportTag);
	bCutsceneActive = false;
	bCutsceneEnding = false;
	if (Hud)
	{
		Hud->SetCutsceneMode(false);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Cutscene finished"));
	CompleteObjective();
}

void UDPMissionSubsystem::TeleportPlayerToTag(FName Tag)
{
	if (Tag.IsNone())
	{
		return;
	}
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	for (TActorIterator<AActor> It(Pawn->GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(Tag))
		{
			Pawn->TeleportTo(It->GetActorLocation(), It->GetActorRotation());
			PC->SetControlRotation(It->GetActorRotation());
			UE_LOG(LogDannyPhantom, Log, TEXT("Player moved to %s"), *Tag.ToString());
			return;
		}
	}
	UE_LOG(LogDannyPhantom, Warning, TEXT("No actor tagged %s to move the player to"), *Tag.ToString());
}

AActor* UDPMissionSubsystem::ResolveWaypointActor(UWorld* World) const
{
	FDPObjective Objective;
	if (!World || bCutsceneActive || bObjectiveDone || !GetCurrentObjective(Objective))
	{
		return nullptr;
	}
	if (!Objective.WaypointTag.IsNone())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(Objective.WaypointTag))
			{
				return *It;
			}
		}
		// not in this map: fall back to the objective's own trigger or character
	}
	if (Objective.Type == EDPObjectiveType::ReachArea)
	{
		for (TActorIterator<ADPObjectiveTrigger> It(World); It; ++It)
		{
			if (It->ObjectiveTag == Objective.TargetTag)
			{
				return *It;
			}
		}
	}
	else if (Objective.Type == EDPObjectiveType::Interact)
	{
		for (const TWeakObjectPtr<UDPInteractableComponent>& Weak : UDPInteractableComponent::GetAll())
		{
			UDPInteractableComponent* C = Weak.Get();
			if (C && C->GetWorld() == World && C->InteractTag == Objective.TargetTag && C->GetOwner())
			{
				return C->GetOwner();
			}
		}
	}
	return nullptr;
}

// ---- Auto play (testing) ------------------------------------------------------------

void UDPMissionSubsystem::SetAutoPlay(bool bEnabled)
{
	bAutoPlay = bEnabled;
	AutoPlayStuckTicks = 0;
	AutoPlayLastObjective = INDEX_NONE;
	FTimerManager& Timers = GetGameInstance()->GetTimerManager();
	if (bEnabled)
	{
		Timers.SetTimer(AutoPlayTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::AutoPlayTick), 0.6f, true);
	}
	else
	{
		Timers.ClearTimer(AutoPlayTimer);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("AutoPlay %s"), bEnabled ? TEXT("on") : TEXT("off"));
}

void UDPMissionSubsystem::AutoPlayTick()
{
	if (bCutsceneActive)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("AutoPlay: skipping cutscene"));
		TrySkipCutscene();
		return;
	}
	UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
	if (Dialogue && Dialogue->IsPlaying())
	{
		Dialogue->AdvanceLine();
		return;
	}
	FDPObjective Objective;
	if (!ActiveMission || bObjectiveDone || !GetCurrentObjective(Objective))
	{
		return;
	}
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	AutoPlayStuckTicks = (AutoPlayLastObjective == ObjectiveIndex) ? AutoPlayStuckTicks + 1 : 0;
	AutoPlayLastObjective = ObjectiveIndex;
	if (AutoPlayStuckTicks > 8)
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("AutoPlay: objective %d stuck, skipping"), ObjectiveIndex);
		SkipObjective();
		return;
	}
	switch (Objective.Type)
	{
	case EDPObjectiveType::ReachArea:
		for (TActorIterator<ADPObjectiveTrigger> It(World); It; ++It)
		{
			if (It->ObjectiveTag == Objective.TargetTag)
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("AutoPlay: walking into %s"), *It->ObjectiveTag.ToString());
				Pawn->SetActorLocation(It->GetActorLocation() - FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
				return;
			}
		}
		break;
	case EDPObjectiveType::Interact:
		for (const TWeakObjectPtr<UDPInteractableComponent>& Weak : UDPInteractableComponent::GetAll())
		{
			UDPInteractableComponent* C = Weak.Get();
			if (C && C->GetWorld() == World && C->InteractTag == Objective.TargetTag && C->GetOwner())
			{
				const FVector Target = C->GetOwner()->GetActorLocation();
				Pawn->SetActorLocation(Target + C->GetOwner()->GetActorForwardVector() * 120.f, false, nullptr, ETeleportType::TeleportPhysics);
				UE_LOG(LogDannyPhantom, Log, TEXT("AutoPlay: talking to %s"), *C->GetOwner()->GetName());
				C->Interact(Pawn);
				return;
			}
		}
		break;
	case EDPObjectiveType::PlayDialogue:
	case EDPObjectiveType::Wait:
		return;
	case EDPObjectiveType::ReachMap:
		if (!IsInMap(Objective.TargetTag))
		{
			if (AActor* Exit = ResolveWaypointActor(World))
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("AutoPlay: walking to %s for %s"), *Exit->GetName(), *Objective.TargetTag.ToString());
				Pawn->SetActorLocation(Exit->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
				return;
			}
		}
		break;
	default:
		break;
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("AutoPlay: skipping objective %d (%s)"), ObjectiveIndex, *Objective.Text.ToString());
	SkipObjective();
}

// ---- Cheats ---------------------------------------------------------------------

namespace DPMissionCheats
{
	static UDPMissionSubsystem* FromWorld(UWorld* World)
	{
		return (World && World->GetGameInstance()) ? World->GetGameInstance()->GetSubsystem<UDPMissionSubsystem>() : nullptr;
	}

	static FAutoConsoleCommandWithWorldAndArgs Start(
		TEXT("DP.StartMission"), TEXT("DP.StartMission <asset path, e.g. /Game/Missions/DA_M1_ANormalDay>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDPMissionSubsystem* M = FromWorld(World);
			if (M && Args.Num() > 0)
			{
				M->StartMission(LoadObject<UDPMissionData>(nullptr, *Args[0]));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs Skip(
		TEXT("DP.SkipObjective"), TEXT("Complete the current mission objective."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UDPMissionSubsystem* M = FromWorld(World)) { M->SkipObjective(); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs Auto(
		TEXT("DP.AutoPlay"), TEXT("DP.AutoPlay 1/0: play the current mission by itself (testing)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UDPMissionSubsystem* M = FromWorld(World)) { M->SetAutoPlay(Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs Dialogue(
		TEXT("DP.PlayDialogue"), TEXT("DP.PlayDialogue <scene name>: play rows <scene>_1, <scene>_2 ... from DT_Dialogue."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (World && World->GetGameInstance() && Args.Num() > 0)
			{
				World->GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>()->PlayDialogue(FName(*Args[0]));
			}
		}));
}
