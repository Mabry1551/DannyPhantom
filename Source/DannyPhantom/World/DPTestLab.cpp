#include "World/DPTestLab.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

// ---- The fights ---------------------------------------------------------------------------------------------------

namespace
{
	struct FLabStep
	{
		EDPObjectiveType Type;
		const TCHAR* Tag;
		const TCHAR* Text;       // used only if the real mission has no step with this tag
		int32 Count;
	};

	struct FLabFight
	{
		const TCHAR* Name;
		const TCHAR* MissionId;  // the bosses only wake up inside their own mission
		const TCHAR* MissionPath;
		TArray<FLabStep> Steps;
	};

	const TArray<FLabFight>& Fights()
	{
		static const TArray<FLabFight> All = {
			{ TEXT("LunchLady"), TEXT("M9"), TEXT("/Game/Missions/Act1/DA_M9_LunchIsServed.DA_M9_LunchIsServed"), {
				{ EDPObjectiveType::Custom, TEXT("M9_LunchLady"), TEXT("Stop the Lunch Lady"), 1 },
				{ EDPObjectiveType::Interact, TEXT("M9_LunchLadyCapture"), TEXT("Capture the Lunch Lady with the thermos"), 1 } } },
			{ TEXT("Ember"), TEXT("M8"), TEXT("/Game/Missions/Act1/DA_M8_ConcertInThePark.DA_M8_ConcertInThePark"), {
				{ EDPObjectiveType::Custom, TEXT("M8_Speaker"), TEXT("Destroy the three loudspeakers"), 3 },
				{ EDPObjectiveType::Custom, TEXT("M8_EmberPhase1"), TEXT("Break Ember's shield"), 1 },
				{ EDPObjectiveType::Custom, TEXT("M8_EmberPhase3"), TEXT("Finish Ember"), 1 },
				{ EDPObjectiveType::Interact, TEXT("M8_EmberCapture"), TEXT("Capture Ember with the thermos"), 1 } } },
			{ TEXT("Skulker"), TEXT("M10"), TEXT("/Game/Missions/Act1/DA_M10_TheHunter.DA_M10_TheHunter"), {
				{ EDPObjectiveType::Custom, TEXT("M10_Skulker"), TEXT("Fight off Skulker"), 1 } } },
			{ TEXT("Technus"), TEXT("M11"), TEXT("/Game/Missions/Act1/DA_M11_GhostInTheMachine.DA_M11_GhostInTheMachine"), {
				{ EDPObjectiveType::Custom, TEXT("M11_Terminal"), TEXT("Smash the three haunted computers"), 3 },
				{ EDPObjectiveType::DefeatGhosts, TEXT("M11_Boss"), TEXT("Defeat Technus and catch him in the thermos"), 1 } } },
			{ TEXT("Plasmius"), TEXT("M12"), TEXT("/Game/Missions/Act1/DA_M12_TheReunion.DA_M12_TheReunion"), {
				{ EDPObjectiveType::Custom, TEXT("M12_VladLoss"), TEXT("Stand up to Vlad Plasmius"), 1 },
				{ EDPObjectiveType::Custom, TEXT("M12_ProtectJack"), TEXT("Protect Jack: get between him and Plasmius's shots"), 1 },
				{ EDPObjectiveType::Custom, TEXT("M12_CrackShield"), TEXT("Hit Plasmius with two Ecto-Balls"), 1 } } },
			{ TEXT("Ghosts"), TEXT("TestLab"), TEXT(""), {
				{ EDPObjectiveType::DefeatGhosts, TEXT("TestLab_Ghosts"), TEXT("Defeat the ghosts"), 0 } } },
		};
		return All;
	}

	void PutPlayerAt(UWorld* World, FName Tag)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsWithTag(World, Tag, Found);
		if (Pawn && Found.Num() > 0)
		{
			Pawn->TeleportTo(Found[0]->GetActorLocation(), Found[0]->GetActorRotation(), false, true);
			PC->SetControlRotation(Found[0]->GetActorRotation());
		}
	}

	bool InLab(UWorld* World)
	{
		return World && TActorIterator<ADPTestLab>(World);
	}

	FAutoConsoleCommandWithWorldAndArgs GDPTestFight(TEXT("DP.TestFight"),
		TEXT("Test map only. DP.TestFight <LunchLady|Ember|Skulker|Technus|Plasmius|Ghosts> [step]: start that boss fight (at a later part with step 1, 2 ...). DP.TestFight Stop: end it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() > 0)
			{
				ADPTestLab::RunFight(World, Args[0], Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0);
			}
		}));
}

FString ADPTestLab::PendingFight;
int32 ADPTestLab::PendingStep = 0;
bool ADPTestLab::bFightRun = false;

ADPTestLab::ADPTestLab()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADPTestLab::BeginPlay()
{
	Super::BeginPlay();
	bFightRun = false;
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->StopSavingForThisRun();
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->AbandonMission();
	}
	GetWorldTimerManager().SetTimer(ArriveTimer, this, &ADPTestLab::Arrive, 0.6f, false);      // (once the player is in the map)
}

void ADPTestLab::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason != EEndPlayReason::LevelTransition)
	{
		PendingFight.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ADPTestLab::Arrive()
{
	GEngine->Exec(GetWorld(), TEXT("DP.GodMode"));
	if (bArrived)
	{
		return;        // the second run only puts the player's own flags back, in case his Blueprint read them from a save after the first
	}
	bArrived = true;
	GetWorldTimerManager().SetTimer(ArriveTimer, this, &ADPTestLab::Arrive, 2.f, false);
	UE_LOG(LogDannyPhantom, Log, TEXT("Test map: every power unlocked; nothing is saved for the rest of this run"));
	if (!PendingFight.IsEmpty())
	{
		const FString Name = PendingFight;
		PendingFight.Reset();
		StartNow(GetWorld(), Name, PendingStep);
	}
}

void ADPTestLab::RunFight(UWorld* World, const FString& Name, int32 Step)
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(World);
	if (!Missions || !InLab(World))
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("DP.TestFight only works in the test map"));
		return;
	}
	const bool bStop = Name.Equals(TEXT("Stop"), ESearchCase::IgnoreCase);
	if (bStop || bFightRun)
	{
		Missions->AbandonMission();
		Missions->OnObjectiveChanged.Broadcast(INDEX_NONE);       // the bosses put themselves away
	}
	if (bStop)
	{
		Missions->SetBossBar(FText::GetEmpty(), 0.f);
		PutPlayerAt(World, TEXT("TestLab_Hub"));
		UE_LOG(LogDannyPhantom, Log, TEXT("Test fight stopped"));
		return;
	}
	if (bFightRun)
	{
		// a boss that was caught or beaten is gone: open the map again so the next fight starts fresh
		PendingFight = Name;
		PendingStep = Step;
		UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, true)));
		return;
	}
	StartNow(World, Name, Step);
}

void ADPTestLab::StartNow(UWorld* World, const FString& Name, int32 Step)
{
	UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(World);
	const FLabFight* Fight = Fights().FindByPredicate([&Name](const FLabFight& F) { return Name.Equals(F.Name, ESearchCase::IgnoreCase); });
	if (!Missions || !Fight)
	{
		UE_LOG(LogDannyPhantom, Warning, TEXT("DP.TestFight: no fight called '%s' (LunchLady, Ember, Skulker, Technus, Plasmius, Ghosts, Stop)"), *Name);
		return;
	}
	const UDPMissionData* Real = FCString::Strlen(Fight->MissionPath) > 0 ? LoadObject<UDPMissionData>(nullptr, Fight->MissionPath) : nullptr;
	UDPMissionData* Test = NewObject<UDPMissionData>(World->GetGameInstance());
	Test->MissionId = Fight->MissionId;
	Test->Title = FText::FromString(FString::Printf(TEXT("Test: %s"), Fight->Name));
	for (int32 i = FMath::Clamp(Step, 0, Fight->Steps.Num() - 1); i < Fight->Steps.Num(); ++i)
	{
		const FLabStep& S = Fight->Steps[i];
		FDPObjective O;
		const FDPObjective* Same = Real ? Real->Objectives.FindByPredicate([&S](const FDPObjective& R) { return R.Type == S.Type && R.TargetTag == FName(S.Tag); }) : nullptr;
		if (Same)
		{
			O = *Same;                    // the real step: its text, lines, tips and counts
			O.OpenMapOnComplete = NAME_None;
			O.OpenMapArrivalTag = NAME_None;
			O.TeleportPlayerTo = NAME_None;
			O.TimeCard = FText::GetEmpty();
			O.StartFollowing.Reset();
			O.StopFollowing.Reset();
		}
		else
		{
			O.Text = FText::FromString(S.Text);
			O.Type = S.Type;
			O.TargetTag = S.Tag;
			O.Count = S.Count;
			O.bSecretRuleOff = true;
		}
		Test->Objectives.Add(O);
	}
	FDPObjective Over;                    // a last step that never ends, so the test never counts as the real mission finished
	Over.Text = NSLOCTEXT("DP", "TestFightOver", "Fight over. Use a button to run another");
	Over.Type = EDPObjectiveType::Custom;
	Over.TargetTag = TEXT("TestLab_Over");
	Over.bSecretRuleOff = true;
	Test->Objectives.Add(Over);

	bFightRun = true;
	PutPlayerAt(World, FName(*FString::Printf(TEXT("TestLab_%s"), Fight->Name)));
	UE_LOG(LogDannyPhantom, Log, TEXT("Test fight: %s from part %d (%d steps%s)"), Fight->Name, Step, Test->Objectives.Num() - 1, Real ? TEXT("") : TEXT(", plain steps: the real mission was not found"));
	Missions->StartMission(Test);
}

// ---- Button -------------------------------------------------------------------------------------------------------

ADPTestButton::ADPTestButton()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Body->SetStaticMesh(Cylinder.Object);
	}
	Body->SetRelativeScale3D(FVector(0.8f, 0.8f, 0.9f));

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Body);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 135.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(34.f);
	Label->SetAbsolute(false, false, true);          // (the body's squash does not stretch the words)

	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = TEXT("TestButton");
	Interactable->InteractRadius = 190.f;
}

void ADPTestButton::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Label->SetText(ButtonName);
	Interactable->PromptText = ButtonName;
}

void ADPTestButton::BeginPlay()
{
	Super::BeginPlay();
	Label->SetText(ButtonName);
	Interactable->PromptText = ButtonName;
	Interactable->OnInteracted.AddDynamic(this, &ADPTestButton::HandleUsed);
}

void ADPTestButton::HandleUsed(AActor*)
{
	UWorld* World = GetWorld();
	const TArray<FString> Run = Commands;        // (a command may reload the map, and this button with it)
	for (const FString& Command : Run)
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Test button '%s': %s"), *ButtonName.ToString(), *Command);
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (PC) { PC->ConsoleCommand(Command, true); }        // the same road a typed console command takes
		else { GEngine->Exec(World, *Command); }
	}
}

// ---- Character on show --------------------------------------------------------------------------------------------

ADPAnimShowcase::ADPAnimShowcase()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 235.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(26.f);
}

void ADPAnimShowcase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Label->SetText(CharacterName);
}

void ADPAnimShowcase::BeginPlay()
{
	Super::BeginPlay();
	Animations.RemoveAll([](const TObjectPtr<UAnimSequenceBase>& A) { return A == nullptr; });
	PlayNext();
}

void ADPAnimShowcase::PlayNext()
{
	if (Animations.Num() == 0)
	{
		Label->SetText(FText::FromString(CharacterName.ToString() + TEXT("\n(no animations)")));
		return;
	}
	UAnimSequenceBase* Anim = Animations[Index % Animations.Num()];
	Mesh->PlayAnimation(Anim, true);
	Label->SetText(FText::FromString(FString::Printf(TEXT("%s\n%s (%d of %d)"), *CharacterName.ToString(), *Anim->GetName(), Index % Animations.Num() + 1, Animations.Num())));
	++Index;
	if (Animations.Num() > 1)
	{
		GetWorldTimerManager().SetTimer(NextTimer, this, &ADPAnimShowcase::PlayNext, FMath::Max(MinSeconds, Anim->GetPlayLength()), false);
	}
}
