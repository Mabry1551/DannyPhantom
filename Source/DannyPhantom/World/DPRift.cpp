#include "World/DPRift.h"

#include "Audio/SndGameSound.h"
#include "Combat/DPCombatSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Missions/DPInteractableComponent.h"
#include "Missions/DPMissionSubsystem.h"
#include "Missions/DPMissionTypes.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

ADPRift::ADPRift()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Tear = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tear"));
	Tear->SetupAttachment(Root);
	Tear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tear->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TearMesh(TEXT("/Game/FX/Rift/SM_RiftTear.SM_RiftTear"));
	if (TearMesh.Succeeded()) { Tear->SetStaticMesh(TearMesh.Object); }
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TearMat(TEXT("/Game/FX/Rift/M_Rift.M_Rift"));
	if (TearMat.Succeeded()) { Tear->SetMaterial(0, TearMat.Object); }
	Sparks = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(Root);
	Sparks->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> SparkFX(TEXT("/Game/FX/Rift/NS_Rift.NS_Rift"));
	if (SparkFX.Succeeded()) { Sparks->SetAsset(SparkFX.Object); }
	// a thin box the Ecto Beam's trace can hit (nothing walks into it)
	BeamCatcher = CreateDefaultSubobject<UBoxComponent>(TEXT("BeamCatcher"));
	BeamCatcher->SetupAttachment(Root);
	BeamCatcher->SetBoxExtent(FVector(25.f, 70.f, 160.f));
	BeamCatcher->SetRelativeLocation(FVector(0.f, 0.f, 160.f));
	BeamCatcher->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BeamCatcher->SetCollisionResponseToAllChannels(ECR_Ignore);
	BeamCatcher->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Interactable = CreateDefaultSubobject<UDPInteractableComponent>(TEXT("Interactable"));
	Interactable->InteractTag = ReachTag;
	Interactable->PromptText = NSLOCTEXT("DP", "RiftReach", "Reach into the rift");
	Interactable->bOnlyDuringObjective = true;
	Interactable->InteractRadius = 320.f;
}

void ADPRift::BeginPlay()
{
	Super::BeginPlay();
	TearScale = Tear->GetRelativeScale3D();
	Interactable->InteractTag = ReachTag;
	Interactable->OnInteracted.AddDynamic(this, &ADPRift::HandleReached);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.AddDynamic(this, &ADPRift::HandleObjectiveChanged);
		Missions->OnMissionStarted.AddDynamic(this, &ADPRift::HandleMissionEvent);
		Missions->OnMissionCompleted.AddDynamic(this, &ADPRift::HandleMissionEvent);
	}
	State = EState::Open;      // force SetState to apply
	SetState(EState::Hidden);
	UpdateState();
}

void ADPRift::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->OnObjectiveChanged.RemoveDynamic(this, &ADPRift::HandleObjectiveChanged);
		Missions->OnMissionStarted.RemoveDynamic(this, &ADPRift::HandleMissionEvent);
		Missions->OnMissionCompleted.RemoveDynamic(this, &ADPRift::HandleMissionEvent);
	}
	Super::EndPlay(EndPlayReason);
}

void ADPRift::HandleObjectiveChanged(int32) { UpdateState(); }
void ADPRift::HandleMissionEvent(UDPMissionData*) { UpdateState(); }

void ADPRift::UpdateState()
{
	if (State == EState::Closing)
	{
		return;
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UDPMissionData* Active = Missions ? Missions->GetActiveMission() : nullptr;
	if (!Active || Active->MissionId != MissionId)
	{
		SetState(EState::Hidden);
	}
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Interact, ReachTag))
	{
		SetState(EState::Open);
	}
	else if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, CloseTag))
	{
		SetState(EState::Charged);
	}
	else
	{
		SetState(EState::Hidden);
	}
}

void ADPRift::SetState(EState NewState)
{
	if (NewState == State)
	{
		return;
	}
	State = NewState;
	const bool bShown = State != EState::Hidden;
	SetActorHiddenInGame(!bShown);
	BeamCatcher->SetCollisionEnabled(State == EState::Charged ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	if (bShown) { Sparks->Activate(true); } else { Sparks->DeactivateImmediate(); }
	Tear->SetRelativeScale3D(TearScale);
	// only while it waits for the beam does it count as a target (the beam only fires its hit at things tagged Enemy)
	if (State == EState::Charged) { Tags.AddUnique(TEXT("Enemy")); } else { Tags.Remove(TEXT("Enemy")); }
	BeamTime = 0.f;
	UE_LOG(LogDannyPhantom, Log, TEXT("Rift: %s"), State == EState::Hidden ? TEXT("hidden") : State == EState::Open ? TEXT("open") : State == EState::Charged ? TEXT("waiting for the Ecto Beam") : TEXT("closing"));
}

void ADPRift::HandleReached(AActor* Interactor)
{
	if (State != EState::Open)
	{
		return;
	}
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		Progress->UnlockPower(EDPPower::EctoBeam);
		Progress->SetStoryFlag(TEXT("RiftTouched"));
	}
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this))
	{
		Combat->Flash(Interactor, FLinearColor(0.3f, 1.f, 0.4f), 0.6f);
		Combat->JoltCamera(0.6f);
	}
	if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Rift/NS_RiftClose.NS_RiftClose")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, Interactor ? Interactor->GetActorLocation() : GetActorLocation(), FRotator::ZeroRotator, FVector(0.5f));
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("RiftTouch"), GetActorLocation(), true);
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowTip(NSLOCTEXT("DP", "RiftPower", "The rift seems to have unlocked a hidden ability: the Ecto Beam. Go ghost, pick Ecto Beam on the attack wheel, then hold the attack button to fire it."), 14.f);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Rift: Danny reached in and got the Ecto Beam"));
}

bool ADPRift::TakePlayerHit(float Damage, FName Attack, AActor* Causer)
{
	if (State != EState::Charged)
	{
		return false;
	}
	if (Attack != TEXT("EctoBeam"))
	{
		if (!bToldBeamOnly)
		{
			bToldBeamOnly = true;
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				Missions->ShowTip(NSLOCTEXT("DP", "RiftBeamOnly", "That does nothing to it. Hold the Ecto Beam on the rift to close it."));
			}
		}
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastBeamAt < 0.4f)
	{
		BeamTime += Now - LastBeamAt;      // time under a steady beam
	}
	LastBeamAt = Now;
	if (BeamTime >= BeamSecondsToClose)
	{
		SetState(EState::Closing);
		ClosingTime = 0.f;
		UGameSoundLibrary::PlayGameSound(this, TEXT("RiftClose"), GetActorLocation(), true);
	}
	return true;
}

void ADPRift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float T = GetWorld()->GetTimeSeconds();
	if (State == EState::Charged)
	{
		// it fights the beam: it shudders and narrows as the beam works on it
		const float Under = GetWorld()->GetTimeSeconds() - LastBeamAt < 0.4f ? 1.f : 0.f;
		const float Left = 1.f - 0.6f * FMath::Clamp(BeamTime / BeamSecondsToClose, 0.f, 1.f);
		const float Shake = Under * 0.08f * FMath::Sin(T * 60.f);
		Tear->SetRelativeScale3D(FVector(TearScale.X, TearScale.Y * (Left + Shake), TearScale.Z * (1.f + 0.03f * FMath::Sin(T * 3.f))));
	}
	else if (State == EState::Open)
	{
		Tear->SetRelativeScale3D(FVector(TearScale.X, TearScale.Y * (1.f + 0.05f * FMath::Sin(T * 2.3f)), TearScale.Z * (1.f + 0.03f * FMath::Sin(T * 1.7f))));
	}
	else if (State == EState::Closing)
	{
		ClosingTime += DeltaSeconds;
		const float A = FMath::Clamp(ClosingTime / 0.6f, 0.f, 1.f);
		Tear->SetRelativeScale3D(FVector(TearScale.X, TearScale.Y * 0.4f * (1.f - A) + 0.01f, TearScale.Z * (1.f + 0.2f * A)));
		if (A >= 1.f)
		{
			if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Rift/NS_RiftClose.NS_RiftClose")))
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, GetActorLocation() + FVector(0.f, 0.f, 160.f));
			}
			if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->JoltCamera(0.5f); }
			UGameSoundLibrary::PlayGameSound(this, TEXT("RiftGone"), GetActorLocation(), true);
			State = EState::Charged;      // so SetState below applies
			SetState(EState::Hidden);
			if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
			{
				if (Missions->IsCurrentObjective(EDPObjectiveType::Custom, CloseTag))
				{
					Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, CloseTag, 1);
				}
			}
			UE_LOG(LogDannyPhantom, Log, TEXT("Rift: closed"));
		}
	}
}
