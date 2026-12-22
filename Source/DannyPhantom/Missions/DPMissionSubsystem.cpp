#include "Missions/DPMissionSubsystem.h"
#include "Core/DPGameFlowLibrary.h"
#include "Core/DPThermosSubsystem.h"
#include "Missions/DPPhoneRing.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"

#include "MovieScene.h"
#include "Audio/SndGameSound.h"

#include "Economy/EcoWalletSubsystem.h"
#include "Core/DPPowerLibrary.h"
#include "Blueprint/UserWidget.h"

#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/DPSecretSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Combat/DPCombatSubsystem.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionActors.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UI/DPMissionHudWidget.h"
#include "UI/DPTownMapWidget.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/OutputDeviceNull.h"
#include "UObject/UnrealType.h"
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
	GetGameInstance()->GetTimerManager().SetTimer(FentonPowerTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::KeepFentonPower), 0.1f, true);
}

// As Danny Fenton the power bar never goes down (it can still fill up). As Phantom it works as normal.
void UDPMissionSubsystem::KeepFentonPower()
{
	if (UDPGameFlowLibrary::IsMainMenuMap(GetGameInstance()))
	{
		return;
	}
	const APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FBoolProperty* Ghost = Pawn ? FindFProperty<FBoolProperty>(Pawn->GetClass(), TEXT("GoneGhost?")) : nullptr;
	if (!Ghost || Ghost->GetPropertyValue_InContainer(Pawn))
	{
		FentonPowerFloor = -1.0;
		bFentonControlsDone = false;
		return;
	}
	if (!bFentonControlsDone)
	{
		bFentonControlsDone = true;
		// He has just become Danny Fenton (or the map just loaded). Flying leaves the "turn with the camera" controls on
		// and the change back does not always undo them, so put the walking controls back, unless he is aiming.
		const FBoolProperty* Fight = FindFProperty<FBoolProperty>(Pawn->GetClass(), TEXT("isFightModeActive?"));
		UFunction* Walk = const_cast<APawn*>(Pawn)->FindFunction(TEXT("WalkingControls"));
		if (Walk && Walk->NumParms == 0 && !(Fight && Fight->GetPropertyValue_InContainer(Pawn)))
		{
			const_cast<APawn*>(Pawn)->ProcessEvent(Walk, nullptr);
			UE_LOG(LogDannyPhantom, Log, TEXT("Danny is Fenton: walking controls put back"));
		}
	}
	double Power = 0.0;
	if (!UDPPowerLibrary::CallStat(Pawn, TEXT("Stat Check"), TEXT("NewEnumerator3"), 0.0, Power))
	{
		return;
	}
	if (FentonPowerFloor < 0.0 || Power > FentonPowerFloor)
	{
		FentonPowerFloor = Power;
	}
	else if (Power < FentonPowerFloor - 0.01)
	{
		double Unused = 0.0;
		UDPPowerLibrary::CallStat(Pawn, TEXT("Set Stat Value"), TEXT("NewEnumerator3"), FentonPowerFloor, Unused);
	}
}

void UDPMissionSubsystem::GiveGameInput()
{
	if (UDPGameFlowLibrary::IsMainMenuMap(GetGameInstance()))
	{
		GetGameInstance()->GetTimerManager().ClearTimer(GameInputTimer);       // the main menu keeps its mouse pointer
		return;
	}
	if (++GameInputRuns >= 4)
	{
		GetGameInstance()->GetTimerManager().ClearTimer(GameInputTimer);
	}
	if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->EnableInput(PC);
		}
	}
}

void UDPMissionSubsystem::QuickSave()
{
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UFunction* Fn = Pawn ? Pawn->FindFunction(TEXT("AutoSave")) : nullptr;
	const UDPProgressSubsystem* SaveRules = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
	if (!Fn || Fn->NumParms != 0 || bCutsceneActive || (SaveRules && SaveRules->IsSavingOff()))
	{
		return;
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("Checkpoint"));
	if (UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>())
	{
		Progress->SetCheckpoint(ActiveMission ? FSoftObjectPath(ActiveMission) : FSoftObjectPath(), ActiveMission ? ObjectiveIndex : -1);
		Pawn->ProcessEvent(Fn, nullptr);
		Progress->SaveProgress(UDPProgressSubsystem::StorySlotFor(TEXT("AutoSave")));
		UE_LOG(LogDannyPhantom, Log, TEXT("Quicksave (%s, step %d)"), ActiveMission ? *ActiveMission->MissionId.ToString() : TEXT("no mission"), ObjectiveIndex);
	}
}

void UDPMissionSubsystem::ResumePending()
{
	if (ActiveMission && ResumeIndex >= 0)
	{
		const int32 Index = ResumeIndex;
		ResumeIndex = -1;
		bResuming = true;
		UE_LOG(LogDannyPhantom, Log, TEXT("Resuming %s at step %d"), *ActiveMission->MissionId.ToString(), Index);
		BeginObjective(Index);
		bResuming = false;
	}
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

void UDPMissionSubsystem::DedupePeople()
{
	// two of the same person standing about (e.g. a placed Tucker and a second copy): keep the one this mission placed
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !ActiveMission)
	{
		return;
	}
	TArray<ADPStoryNPC*> Shown;
	for (TActorIterator<ADPStoryNPC> It(World); It; ++It)
	{
		if (!It->IsHidden() && It->GetMesh()->GetSkeletalMeshAsset()) { Shown.Add(*It); }
	}
	for (ADPStoryNPC* A : Shown)
	{
		for (ADPStoryNPC* B : Shown)
		{
			if (A == B || A->IsHidden() || B->IsHidden() || A->GetMesh()->GetSkeletalMeshAsset() != B->GetMesh()->GetSkeletalMeshAsset()
				|| FVector::Dist(A->GetActorLocation(), B->GetActorLocation()) > 3000.f)
			{
				continue;
			}
			const bool bAMine = A->OnlyDuringMissions.Contains(ActiveMission->MissionId) && !A->bSpawnedFollower;
			const bool bBMine = B->OnlyDuringMissions.Contains(ActiveMission->MissionId) && !B->bSpawnedFollower;
			if (bAMine == bBMine || A->IsFollowingPlayer() || B->IsFollowingPlayer())
			{
				continue;
			}
			ADPStoryNPC* Extra = bAMine ? B : A;
			UE_LOG(LogDannyPhantom, Warning, TEXT("Two of %s near each other: hiding the extra one (%s)"), *Extra->GetMesh()->GetSkeletalMeshAsset()->GetName(), *Extra->GetName());
			Extra->SetActorHiddenInGame(true);
			Extra->SetActorEnableCollision(false);
		}
	}
}

void UDPMissionSubsystem::StartPhoneRing(FName Scene)
{
	PhoneScene = Scene;
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		PlayThen(Scene, [this]() { CompleteObjective(); });
		return;
	}
	if (AActor* Old = PhoneRing.Get()) { Old->Destroy(); }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADPPhoneRing* Ring = Pawn->GetWorld()->SpawnActor<ADPPhoneRing>(ADPPhoneRing::StaticClass(), Pawn->GetActorLocation(), FRotator::ZeroRotator, Params))
	{
		Ring->AttachToActor(Pawn, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		PhoneRing = Ring;
	}
	ShowCallout(NSLOCTEXT("DP", "RingRing", "RING RING"), NSLOCTEXT("DP", "RingHow", "Press Interact to answer your phone"), FLinearColor(0.4f, 0.9f, 1.f));
}

void UDPMissionSubsystem::AnswerPhone()
{
	if (AActor* Ring = PhoneRing.Get()) { Ring->Destroy(); }
	PhoneRing = nullptr;
	ShowCallout(FText::GetEmpty(), FText::GetEmpty());
	FDPObjective Objective;
	if (!PhoneScene.IsNone() && GetCurrentObjective(Objective) && Objective.TargetTag == PhoneScene)
	{
		PlayThen(PhoneScene, [this]() { CompleteObjective(); });
	}
	PhoneScene = NAME_None;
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
	{
		const FDPObjective& Maybe = ActiveMission->Objectives[Index];
		const UDPProgressSubsystem* Flags = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
		if (!Maybe.SkipIfStoryFlag.IsNone() && Flags && Flags->HasStoryFlag(Maybe.SkipIfStoryFlag))
		{
			UE_LOG(LogDannyPhantom, Log, TEXT("Objective %d passed over (%s is set)"), Index, *Maybe.SkipIfStoryFlag.ToString());
			BeginObjective(Index + 1);
			return;
		}
	}
	ObjectiveIndex = Index;
	ObjectiveProgress = 0;
	bObjectiveDone = false;
	const FDPObjective& Objective = ActiveMission->Objectives[Index];
	UE_LOG(LogDannyPhantom, Log, TEXT("Objective %d: %s"), Index, *Objective.Text.ToString());
	if (!Objective.TimeCard.IsEmpty() && !bResuming)
	{
		ShowTimeCard(Objective.TimeCard);
	}
	CallOnPlayer(Objective.CallOnPlayerOnStart);
	if (Objective.StartFollowing.Num() > 0 || Objective.StopFollowing.Num() > 0)
	{
		for (EDPCompanion C : Objective.StopFollowing) { StoryFollowers.Remove(C); }
		for (EDPCompanion C : Objective.StartFollowing) { StoryFollowers.Add(C); }
		if (bResuming && Objective.StopFollowing.Num() > 0)
		{
			FriendsLeftAt = FPlatformTime::Seconds();      // after a reload they set off again, so their walk can still be seen
		}
		ApplyFollowers();
	}
	RefreshHud();
	OnObjectiveChanged.Broadcast(Index);
	GetGameInstance()->GetTimerManager().SetTimer(DedupeTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::DedupePeople), 1.5f, false);
	// a quicksave at the start of every step the player plays (not in the middle of scenes)
	if (!bResuming && (Objective.Type == EDPObjectiveType::ReachArea || Objective.Type == EDPObjectiveType::Interact || Objective.Type == EDPObjectiveType::DefeatGhosts
		|| Objective.Type == EDPObjectiveType::Custom || Objective.Type == EDPObjectiveType::ReachMap))
	{
		GetGameInstance()->GetTimerManager().SetTimer(QuickSaveTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::QuickSave), 1.5f, false);
	}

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
		if (Objective.TargetTag.ToString().Contains(TEXT("Phone")))
		{
			StartPhoneRing(Objective.TargetTag);       // a phone call: it rings first, and the player picks up
			return;
		}
		PlayThen(Objective.TargetTag, [this]() { CompleteObjective(); });
		return;
	case EDPObjectiveType::Wait:
		GetGameInstance()->GetTimerManager().SetTimer(WaitTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::CompleteObjective),
			FMath::Max(0.1f, Objective.WaitSeconds), false);
		break;
	default:
		break;
	}
	if (!Objective.OpenTownMapAtTag.IsNone() && !bResuming)
	{
		TownMapTries = 0;      // opens once the step's lines are over (see TryOpenTownMap)
		GetGameInstance()->GetTimerManager().SetTimer(TownMapTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::TryOpenTownMap), 0.5f, true, 1.0f);
	}
	if (!Objective.CompleteWhenPlayerIs.IsNone())
	{
		GetGameInstance()->GetTimerManager().SetTimer(PlayerVariableTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::CheckPlayerVariable), 0.2f, true, 1.0f);
	}
	if (Objective.Type == EDPObjectiveType::Custom && Objective.TargetTag == TEXT("PortalReturn"))
	{
		// the ghost caught in this mission rides home in the thermos (also after a reload, or if it was beaten instead of caught)
		if (UDPThermosSubsystem* Thermos = GetGameInstance()->GetSubsystem<UDPThermosSubsystem>())
		{
			Thermos->EnsureHolding();
		}
	}
	if (!Objective.TipOnStart.IsEmpty())
	{
		const FText Tip = Objective.TipOnStart;
		if (!Objective.DialogueOnStart.IsNone())
		{
			PlayThen(Objective.DialogueOnStart, [this, Index, Tip]() { if (ObjectiveIndex == Index) { ShowTip(Tip); } });
		}
		else
		{
			ShowTip(Tip);
		}
		return;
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

bool UDPMissionSubsystem::RewindToObjective(EDPObjectiveType Type, FName Tag)
{
	if (!ActiveMission)
	{
		return false;
	}
	for (int32 i = FMath::Min(ObjectiveIndex, ActiveMission->Objectives.Num()) - 1; i >= 0; --i)
	{
		const FDPObjective& O = ActiveMission->Objectives[i];
		if (O.Type == Type && O.TargetTag == Tag)
		{
			if (UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>())
			{
				AfterDialogue = nullptr;
				Dialogue->StopDialogue();
			}
			UE_LOG(LogDannyPhantom, Log, TEXT("Rewinding %s to step %d"), *ActiveMission->MissionId.ToString(), i);
			BeginObjective(i);
			return true;
		}
	}
	return false;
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
	if (!ActiveMission->Objectives[ObjectiveIndex].Text.IsEmpty()) { UGameSoundLibrary::PlayGameSound(this, TEXT("ObjectiveComplete")); }
	const FDPObjective Objective = ActiveMission->Objectives[ObjectiveIndex];
	if (Objective.Type != EDPObjectiveType::Cutscene)
	{
		TeleportPlayerToTag(Objective.TeleportPlayerTo);
	}
	if (UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>())
	{
		for (EDPPower Power : Objective.UnlockPowers) { Progress->UnlockPower(Power); }
		for (const FName& Flag : Objective.SetStoryFlags)
		{
			Progress->SetStoryFlag(Flag);
			const FString Name = Flag.ToString();
			if (Name.StartsWith(TEXT("Flash_")))
			{
				// a little stage effect: Danny glows this colour for a moment
				const FLinearColor Colour = Name.EndsWith(TEXT("Orange")) ? FLinearColor(1.f, 0.4f, 0.05f) : Name.EndsWith(TEXT("Pink")) ? FLinearColor(1.f, 0.2f, 0.75f) : Name.EndsWith(TEXT("Blue")) ? FLinearColor(0.2f, 0.5f, 1.f) : FLinearColor(1.f, 1.f, 1.f);
				APlayerController* FlashPC = GetGameInstance()->GetFirstLocalPlayerController();
				UDPCombatSubsystem* Combat = FlashPC ? UDPCombatSubsystem::Get(FlashPC) : nullptr;
				if (Combat && FlashPC->GetPawn()) { Combat->Flash(FlashPC->GetPawn(), Colour, 1.4f); }
			}
		}
	}
	CallOnPlayer(Objective.CallOnPlayerOnComplete);
	if (!Objective.TipOnComplete.IsEmpty() && !bResuming)
	{
		ShowTip(Objective.TipOnComplete);
	}
	PlayerSyncRuns = 3;
	SyncPlayerWithProgress();
	const int32 Next = ObjectiveIndex + 1;
	const FName OpenMap = Objective.OpenMapOnComplete;
	const FName Arrive = Objective.OpenMapArrivalTag;
	PlayThen(Objective.DialogueOnComplete, [this, Next, OpenMap, Arrive]()
	{
		if (!OpenMap.IsNone() && !IsInMap(OpenMap) && ActiveMission && ActiveMission->Objectives.IsValidIndex(Next))
		{
			// the story moves to another place: open it, then begin the next step there
			TravelNextIndex = Next;
			TravelArrivalTag = Arrive;
			RequestGameInputAfterLoad();
			UE_LOG(LogDannyPhantom, Log, TEXT("Mission step travels to %s"), *OpenMap.ToString());
			UGameplayStatics::OpenLevel(GetGameInstance()->GetFirstLocalPlayerController(), OpenMap);
			return;
		}
		if (!OpenMap.IsNone() && !Arrive.IsNone())
		{
			TeleportPlayerToTag(Arrive);      // already in that map (e.g. home after the portal): still start the next step at its spot (his room)
		}
		BeginObjective(Next);
	});
}

void UDPMissionSubsystem::FinishMission()
{
	UDPMissionData* Mission = ActiveMission;
	if (!Mission)
	{
		return;
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Mission complete: %s"), *Mission->MissionId.ToString());
	UGameSoundLibrary::PlayGameSound(this, TEXT("MissionComplete"));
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
			if (UEcoWalletSubsystem* Wallet = GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>())
			{
				Wallet->AddMoney(Mission->RewardMoney, NSLOCTEXT("DP", "MoneyMission", "Mission complete"));
			}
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

void UDPMissionSubsystem::SyncPlayerWithProgress()
{
	if (++PlayerSyncRuns >= 4)
	{
		GetGameInstance()->GetTimerManager().ClearTimer(PlayerSyncTimer);
	}
	const UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Progress || !Pawn)
	{
		return;
	}
	auto SetTrue = [Pawn](const TCHAR* Name)
	{
		const FBoolProperty* Prop = FindFProperty<FBoolProperty>(Pawn->GetClass(), Name);
		if (Prop && !Prop->GetPropertyValue_InContainer(Pawn))
		{
			Prop->SetPropertyValue_InContainer(Pawn, true);
			UE_LOG(LogDannyPhantom, Log, TEXT("Player %s restored from story progress"), Name);
		}
	};
	if (Progress->IsPowerUnlocked(EDPPower::Thermos))
	{
		SetTrue(TEXT("HasThermos"));
	}
	// his health and power bars: his Blueprint skips making them on some map loads (never on the main menu)
	if (!bCutsceneActive && !UDPGameFlowLibrary::IsMainMenuMap(GetGameInstance()))
	{
		if (const FObjectProperty* HudProp = FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("WB_HUD_REF")))
		{
			UUserWidget* HudWidget = Cast<UUserWidget>(HudProp->GetObjectPropertyValue_InContainer(Pawn));
			if (!HudWidget)
			{
				if (UFunction* Init = Pawn->FindFunction(TEXT("InitializeHUD")))
				{
					if (Init->NumParms == 0)
					{
						Pawn->ProcessEvent(Init, nullptr);
						UE_LOG(LogDannyPhantom, Log, TEXT("Player HUD was missing after the map load; made it again"));
					}
				}
			}
			else if (!HudWidget->IsInViewport())
			{
				HudWidget->AddToViewport();
				UE_LOG(LogDannyPhantom, Log, TEXT("Player HUD was off screen after the map load; put it back"));
			}
			// the HUD only shows things: let mouse clicks pass through it to any menu underneath
			HudWidget = Cast<UUserWidget>(HudProp->GetObjectPropertyValue_InContainer(Pawn));
			if (HudWidget && (HudWidget->GetVisibility() == ESlateVisibility::Visible || HudWidget->GetVisibility() == ESlateVisibility::SelfHitTestInvisible))
			{
				HudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}
	}
	for (EDPPower P : { EDPPower::GoingGhost, EDPPower::Intangibility, EDPPower::Invisibility, EDPPower::EctoShield, EDPPower::FingerZap })
	{
		if (Progress->IsPowerUnlocked(P))
		{
			SetTrue(TEXT("GhostPowersEngaged"));
			break;
		}
	}
}

void UDPMissionSubsystem::ArriveAndContinue()
{
	const int32 Index = TravelNextIndex;
	TravelNextIndex = -1;
	if (Index >= 0 && ActiveMission)
	{
		TeleportPlayerToTag(TravelArrivalTag);
		const FName Spot = TravelArrivalTag;
		if (!Spot.IsNone())
		{
			for (const float Later : { 0.8f, 2.0f })
			{
				FTimerHandle Again;
				GetGameInstance()->GetTimerManager().SetTimer(Again, FTimerDelegate::CreateWeakLambda(this, [this, Spot]()
				{
					const APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
					const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
					if (!Pawn || !Pawn->GetWorld())
					{
						return;
					}
					for (TActorIterator<AActor> It(Pawn->GetWorld()); It; ++It)
					{
						if (It->ActorHasTag(Spot))
						{
							if (FVector::Dist(Pawn->GetActorLocation(), It->GetActorLocation()) > 300.f && !bCutsceneActive) { TeleportPlayerToTag(Spot); }
							break;
						}
					}
				}), Later, false);
			}
		}
		BeginObjective(Index);
	}
}

void UDPMissionSubsystem::SetBossBar(const FText& Name, float Fraction, int32 PipsLit, int32 PipsTotal)
{
	bBossBarShown = !Name.IsEmpty();
	if (UDPMissionHudWidget* Widget = EnsureHud()) { Widget->SetBossBar(Name, Fraction, PipsLit, PipsTotal); }
}

void UDPMissionSubsystem::SetGhostSense(float AngleDegrees, float Strength)
{
	if (UDPMissionHudWidget* Widget = EnsureHud()) { Widget->SetGhostSense(AngleDegrees, Strength); }
}

void UDPMissionSubsystem::SetTracked(float Fraction)
{
	if (UDPMissionHudWidget* Widget = EnsureHud()) { Widget->SetTracked(Fraction); }
}

void UDPMissionSubsystem::HandlePostLoadMap(UWorld* World)
{
	// the new level's actors may already have made the HUD while beginning play: keep that one, or its text stays on screen twice
	if (Hud && Hud->GetWorld() != World)
	{
		Hud = nullptr;
	}
	if (TravelNextIndex >= 0 && ActiveMission)
	{
		GetGameInstance()->GetTimerManager().SetTimer(TravelTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::ArriveAndContinue), 1.2f, false);
	}
	if (bGameInputAfterLoad)
	{
		bGameInputAfterLoad = false;
		GameInputRuns = 0;
		GetGameInstance()->GetTimerManager().SetTimer(GameInputTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::GiveGameInput), 0.4f, true, 0.1f);
	}
	if (PendingResumeObjective >= 0)
	{
		// a save was loaded: carry on the mission it was in, from the step it was on
		UDPMissionData* Mission = Cast<UDPMissionData>(PendingResumeMission.TryLoad());
		const int32 Index = PendingResumeObjective;
		PendingResumeObjective = -1;
		PendingResumeMission.Reset();
		if (Mission && Mission->Objectives.IsValidIndex(Index))
		{
			ActiveMission = Mission;
			ObjectiveIndex = INDEX_NONE;
			StoryFollowers.Reset();
			for (int32 i = 0; i < Index; ++i)
			{
				for (EDPCompanion C : Mission->Objectives[i].StopFollowing) { StoryFollowers.Remove(C); }
				for (EDPCompanion C : Mission->Objectives[i].StartFollowing) { StoryFollowers.Add(C); }
			}
			ResumeIndex = Index;
			// the level's actors began play while no mission was active: tell them, or the mission-only ones stay hidden
			OnMissionStarted.Broadcast(Mission);
			GetGameInstance()->GetTimerManager().SetTimer(ResumeTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::ResumePending), 1.2f, false);
		}
	}
	PlayerSyncRuns = 0;
	GetGameInstance()->GetTimerManager().SetTimer(PlayerSyncTimer, FTimerDelegate::CreateUObject(this, &UDPMissionSubsystem::SyncPlayerWithProgress), 0.75f, true, 0.4f);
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
				// say goodbye by walking out of the door, when this level has one marked; otherwise just go
				if (!bResuming) { FriendsLeftAt = FPlatformTime::Seconds(); }
				bool bDoor = false;
				for (TActorIterator<AActor> It(World); It && !bDoor; ++It) { bDoor = It->ActorHasTag(TEXT("DP_WayOut")); }
				if (bDoor && !bResuming)
				{
					const FVector P = Pawn->GetActorLocation();
					const FVector F = Found->GetActorLocation();
					if (FVector::Dist2D(P, F) > 700.f || FMath::Abs(P.Z - F.Z) > 150.f || Found->IsHidden())
					{
						const FVector Beside = P - Pawn->GetActorForwardVector() * 150.f + Pawn->GetActorRightVector() * (C == EDPCompanion::Sam ? -110.f : 110.f);
						Found->SetActorHiddenInGame(false);
						Found->TeleportTo(Beside, Pawn->GetActorRotation(), false, true);
						UE_LOG(LogDannyPhantom, Log, TEXT("%s was out of sight: brought beside Danny to say goodbye"), *UEnum::GetValueAsString(C));
					}
					Found->LeaveToTag = TEXT("DP_WayOut");
					Found->Leave();
					Found->GetCharacterMovement()->MaxWalkSpeed = 260.f;
				}
				else
				{
					Found->Destroy();
				}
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
	if (UDPGameFlowLibrary::IsMainMenuMap(GetGameInstance()))
	{
		if (Hud && Hud->IsInViewport()) { Hud->RemoveFromParent(); }
		return nullptr;                     // no mission text or callouts over the main menu
	}
	if (!Hud || Hud->GetOwningPlayer() != PC || Hud->GetWorld() != PC->GetWorld())
	{
		if (Hud && Hud->IsInViewport() && Hud->GetWorld() == PC->GetWorld()) { Hud->RemoveFromParent(); }      // never two on screen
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

void UDPMissionSubsystem::SetSkipKeyLabel(const FText& Label)
{
	if (!Label.EqualTo(SkipKeyLabel))
	{
		SkipKeyLabel = Label;
		if (UDPMissionHudWidget* Widget = EnsureHud())
		{
			Widget->SetSkipKey(SkipKeyLabel);
		}
	}
}

void UDPMissionSubsystem::ShowZoneBanner(const FText& Name, const FText& State, FLinearColor Colour)
{
	if (UDPMissionHudWidget* Widget = EnsureHud()) { Widget->ShowZoneBanner(Name, State, Colour); }
}

void UDPMissionSubsystem::ShowTimeCard(const FText& Line, float Seconds)
{
	if (UDPMissionHudWidget* Widget = EnsureHud()) { Widget->ShowTimeCard(Line, Seconds); }
}

void UDPMissionSubsystem::ShowCallout(const FText& Big, const FText& Small, FLinearColor Colour)
{
	if (UDPMissionHudWidget* Widget = EnsureHud())
	{
		Widget->SetCallout(Big, Small, Colour);
	}
}

void UDPMissionSubsystem::ShowReputationNote(const FText& Line, bool bUp)
{
	if (UDPMissionHudWidget* Widget = EnsureHud())
	{
		Widget->SetReputationNote(Line, bUp);
	}
}

void UDPMissionSubsystem::ShowCaught(const FText& Title, const FText& Line)
{
	if (UDPMissionHudWidget* Widget = EnsureHud())
	{
		Widget->SetCaught(Title, Line);
	}
}

void UDPMissionSubsystem::SetHudMoney(int32 Amount, int32 Change, const FText& Reason)
{
	if (Hud && Hud->IsInViewport())
	{
		Hud->SetMoney(Amount, Change, Reason);
	}
}

void UDPMissionSubsystem::ShowTip(const FText& Tip, float Seconds)
{
	if (UDPMissionHudWidget* Widget = EnsureHud())
	{
		Widget->ShowTip(Tip, Seconds);
	}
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
	CutsceneHidden.Reset();
	if (World)
	{
		for (TActorIterator<ADPStoryNPC> It(World); It; ++It)
		{
			if (It->IsFollowingPlayer() && !It->IsHidden())
			{
				It->SetActorHiddenInGame(true);
				CutsceneHidden.Add(*It);
			}
		}
	}
	ULevelSequence* Sequence = Objective.Cutscene.LoadSynchronous();
	// a scene that brings its own copy of a character (a spawnable named e.g. "Jack") hides the placed one tagged DP_Jack
	if (World && Sequence && Sequence->GetMovieScene())
	{
		UMovieScene* Scene = Sequence->GetMovieScene();
		for (int32 i = 0; i < Scene->GetSpawnableCount(); ++i)
		{
			const FName Tag(*(TEXT("DP_") + Scene->GetSpawnable(i).GetName()));
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (!It->IsHidden() && It->ActorHasTag(Tag))
				{
					It->SetActorHiddenInGame(true);
					CutsceneHidden.Add(*It);
				}
			}
		}
	}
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
	for (const TWeakObjectPtr<AActor>& Hidden : CutsceneHidden)
	{
		if (AActor* Actor = Hidden.Get())
		{
			Actor->SetActorHiddenInGame(false);
		}
	}
	CutsceneHidden.Reset();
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

void UDPMissionSubsystem::CheckPlayerVariable()
{
	FDPObjective Objective;
	if (!ActiveMission || bObjectiveDone || !GetCurrentObjective(Objective) || Objective.CompleteWhenPlayerIs.IsNone())
	{
		GetGameInstance()->GetTimerManager().ClearTimer(PlayerVariableTimer);
		return;
	}
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FBoolProperty* Prop = Pawn ? FindFProperty<FBoolProperty>(Pawn->GetClass(), Objective.CompleteWhenPlayerIs) : nullptr;
	if (Prop && Prop->GetPropertyValue_InContainer(Pawn))
	{
		GetGameInstance()->GetTimerManager().ClearTimer(PlayerVariableTimer);
		UE_LOG(LogDannyPhantom, Log, TEXT("Player variable %s is true"), *Objective.CompleteWhenPlayerIs.ToString());
		CompleteObjective();
	}
}

void UDPMissionSubsystem::CallOnPlayer(FName FunctionName)
{
	if (FunctionName.IsNone())
	{
		return;
	}
	UDPSecretSubsystem::AllowChange(GetGameInstance()->GetFirstLocalPlayerController(), 3.f);      // the story may be changing his form: nobody is caught for it
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	TArray<FString> Names;
	FunctionName.ToString().ParseIntoArray(Names, TEXT(","), true);
	UDPProgressSubsystem* Progress = GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
	if (Progress)
	{
		Progress->SetScriptedOverride(true);   // the story is doing this, so power locks do not apply
	}
	for (FString& Name : Names)
	{
		Name.TrimStartAndEndInline();
		// "GoGhost@GoneGhost?" = only when the player's GoneGhost? is true; "GoGhost@!GoneGhost?" = only when it is false
		FString Condition;
		if (Name.Split(TEXT("@"), &Name, &Condition))
		{
			Name.TrimStartAndEndInline();
			Condition.TrimStartAndEndInline();
			const bool bWantTrue = !Condition.RemoveFromStart(TEXT("!"));
			const FBoolProperty* Prop = FindFProperty<FBoolProperty>(Pawn->GetClass(), FName(*Condition));
			if (Prop && Prop->GetPropertyValue_InContainer(Pawn) != bWantTrue)
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("Skipped %s on the player (%s is %s)"), *Name, *Condition, bWantTrue ? TEXT("false") : TEXT("true"));
				continue;
			}
		}
		if (!Pawn->FindFunction(FName(*Name)))
		{
			UE_LOG(LogDannyPhantom, Warning, TEXT("Player has no function or event named %s"), *Name);
			continue;
		}
		FOutputDeviceNull Ar;
		Pawn->CallFunctionByNameWithArguments(*Name, Ar, nullptr, true);
		UE_LOG(LogDannyPhantom, Log, TEXT("Called %s on the player"), *Name);
	}
	if (Progress)
	{
		Progress->SetScriptedOverride(false);
	}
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
	if (!World || bCutsceneActive || bObjectiveDone || !GetCurrentObjective(Objective) || Objective.bHideMarker)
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

void UDPMissionSubsystem::TryOpenTownMap()
{
	FDPObjective Objective;
	APlayerController* PC = GetWorld() ? UGameplayStatics::GetPlayerController(GetWorld(), 0) : nullptr;
	UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
	if (!GetCurrentObjective(Objective) || Objective.OpenTownMapAtTag.IsNone() || ++TownMapTries > 60 || !PC)
	{
		GetGameInstance()->GetTimerManager().ClearTimer(TownMapTimer);
		return;
	}
	if (IsCutscenePlaying() || (Dialogue && Dialogue->IsPlaying()) || UGameplayStatics::IsGamePaused(PC))
	{
		return;      // wait for the lines to finish
	}
	GetGameInstance()->GetTimerManager().ClearTimer(TownMapTimer);
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), Objective.OpenTownMapAtTag, Found);
	if (Found.Num() > 0)
	{
		UDPTownMapWidget::OpenWithTarget(PC, Found[0]->GetActorLocation());
	}
	else
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Town map pop-up: nothing tagged %s in this map"), *Objective.OpenTownMapAtTag.ToString());
	}
}
