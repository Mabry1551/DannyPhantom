#include "Powers/DPOvershadowSubsystem.h"
#include "TimerManager.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"

#include "AIController.h"
#include "Animation/AnimationAsset.h"
#include "Audio/SndGameSound.h"
#include "BrainComponent.h"
#include "Combat/DPCombatSubsystem.h"
#include "Combat/DPSprintSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DPInputDeviceSubsystem.h"
#include "Core/DPPowerLibrary.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionActors.h"
#include "Missions/DPMissionSubsystem.h"
#include "UObject/UnrealType.h"
#include "World/DPCitizens.h"
#include "Reputation/DPReputationGlue.h"

static TAutoConsoleVariable<int32> CVarDPOvershadow(TEXT("DP.Overshadow"), 1, TEXT("1: Danny can overshadow people once the power is unlocked. 0: off."));
static FAutoConsoleCommandWithWorld CmdDPUnlockOvershadow(TEXT("DP.UnlockOvershadow"), TEXT("Unlocks the Overshadow power (for testing)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(World)) { Progress->UnlockPower(EDPPower::Overshadow); }
	}));

namespace
{
	const TCHAR* PowerStat = TEXT("NewEnumerator3");       // the power bar (the HUD shows this stat / 100)
	const TCHAR* HealthStat = TEXT("NewEnumerator0");
	const FName CanTag(TEXT("CanOvershadow"));
	const float EnterSeconds = 0.4f;
	const float WalkSpeed = 170.f;                          // a person's walk; sprint makes it their run

	bool ReadBool(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}

	void CallNoArgs(UObject* Object, const TCHAR* Name)
	{
		UFunction* Fn = Object ? Object->FindFunction(Name) : nullptr;
		if (Fn && Fn->NumParms == 0) { Object->ProcessEvent(Fn, nullptr); }
	}

	UInputAction* OvershadowAction()
	{
		return LoadObject<UInputAction>(nullptr, TEXT("/Game/ThirdPerson/Input/Actions/IA_Overshadow.IA_Overshadow"));
	}

	FName AllowedTagNow(const UObject* Context)
	{
		const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(Context);
		FDPObjective Objective;
		return (Missions && Missions->GetCurrentObjective(Objective)) ? Objective.AllowOvershadowTag : NAME_None;
	}
}

UDPOvershadowSubsystem* UDPOvershadowSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDPOvershadowSubsystem>() : nullptr;
}

bool UDPOvershadowSubsystem::IsOvershadowing(const UObject* WorldContextObject)
{
	const UDPOvershadowSubsystem* Self = Get(WorldContextObject);
	return Self && Self->State != EState::None;
}

namespace
{
	// a person carried through a door while Danny is inside them (kept across the map change)
	struct FCarriedHost
	{
		bool bPending = false;
		FName Owner;
		TSoftObjectPtr<USkeletalMesh> Mesh;
		TArray<TSoftObjectPtr<UMaterialInterface>> Materials;
		TSoftObjectPtr<UAnimationAsset> Idle;
		TSoftObjectPtr<UAnimationAsset> Walk;
		FTransform MeshRelative;
	};
	FCarriedHost GCarried;
}

AActor* UDPOvershadowSubsystem::GetHostActor(const UObject* WorldContextObject)
{
	const UDPOvershadowSubsystem* Self = Get(WorldContextObject);
	return (Self && Self->State != EState::None) ? Self->Host.Get() : nullptr;
}

FName UDPOvershadowSubsystem::GetHostOwner(const UObject* WorldContextObject)
{
	if (const AActor* H = GetHostActor(WorldContextObject))
	{
		for (const FName& Tag : H->Tags)
		{
			const FString T = Tag.ToString();
			if (T.StartsWith(TEXT("Owner:"))) { return FName(*T.Mid(6)); }
		}
	}
	return NAME_None;
}

void UDPOvershadowSubsystem::CarryHostThroughDoor()
{
	const FName Owner = GetHostOwner(this);
	const ACharacter* C = Cast<ACharacter>(Host.Get());
	if (State != EState::Inside || Owner.IsNone() || !C)
	{
		return;
	}
	GCarried = FCarriedHost();
	GCarried.bPending = true;
	GCarried.Owner = Owner;
	USkeletalMeshComponent* M = C->GetMesh();
	GCarried.Mesh = M->GetSkeletalMeshAsset();
	for (int32 i = 0; i < M->GetNumMaterials(); ++i) { GCarried.Materials.Add(M->GetMaterial(i)); }
	GCarried.MeshRelative = M->GetRelativeTransform();
	if (const ADPStoryNPC* Story = Cast<ADPStoryNPC>(C))
	{
		GCarried.Idle = Story->IdleAnimation.Get();
		GCarried.Walk = Story->WalkAnimation.Get();
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Overshadow: %s comes along through the door"), *Owner.ToString());
}

void UDPOvershadowSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (GCarried.bPending)
	{
		InWorld.GetTimerManager().SetTimer(CarryTimer, FTimerDelegate::CreateUObject(this, &UDPOvershadowSubsystem::ResumeCarry), 0.8f, false);
	}
}

void UDPOvershadowSubsystem::ResumeCarry()
{
	ACharacter* Player = GetDanny();
	if (!GCarried.bPending || !Player)
	{
		return;
	}
	GCarried.bPending = false;
	const FName OwnerTag(*(TEXT("Owner:") + GCarried.Owner.ToString()));
	AActor* Target = nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It && !Target; ++It)
	{
		if (It->ActorHasTag(OwnerTag)) { Target = *It; }       // they live in this map: it is them
	}
	const FVector At = Player->GetActorLocation() + Player->GetActorForwardVector() * 60.f;
	if (!Target)
	{
		// not placed here: the person Danny carried in walks in with him
		ADPStoryNPC* Copy = GetWorld()->SpawnActorDeferred<ADPStoryNPC>(ADPStoryNPC::StaticClass(), FTransform(Player->GetActorRotation(), At), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Copy)
		{
			return;
		}
		Copy->Tags.Add(OwnerTag);
		Copy->Tags.Add(TEXT("CanOvershadow"));
		Copy->IdleAnimation = GCarried.Idle.LoadSynchronous();
		Copy->WalkAnimation = GCarried.Walk.LoadSynchronous();
		USkeletalMeshComponent* M = Copy->GetMesh();
		M->SetSkeletalMeshAsset(GCarried.Mesh.LoadSynchronous());
		M->SetRelativeTransform(GCarried.MeshRelative);
		for (int32 i = 0; i < GCarried.Materials.Num(); ++i) { M->SetMaterial(i, GCarried.Materials[i].LoadSynchronous()); }
		Copy->FinishSpawning(FTransform(Player->GetActorRotation(), At));
		Target = Copy;
	}
	else
	{
		Target->SetActorLocationAndRotation(At, Player->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		if (ACharacter* C = Cast<ACharacter>(Target))
		{
			for (int32 i = 0; i < GCarried.Materials.Num(); ++i) { C->GetMesh()->SetMaterial(i, GCarried.Materials[i].LoadSynchronous()); }      // same clothes
		}
	}
	StartOn(Player, Target);
	StateTime = 100.f;       // straight in: he was already inside them
}

bool UDPOvershadowSubsystem::IsHost(const AActor* Actor)
{
	const UDPOvershadowSubsystem* Self = Actor ? Get(Actor) : nullptr;
	return Self && Self->State != EState::None && Self->Host.Get() == Actor;
}

void UDPOvershadowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("OvershadowSeconds"), Seconds, GGameIni);
	GConfig->GetFloat(TEXT("DannyPhantom.Balance"), TEXT("OvershadowRange"), Range, GGameIni);
	Seconds = FMath::Max(Seconds, 3.f);
}

void UDPOvershadowSubsystem::Deinitialize()
{
	RestoreGlobal();          // the level is closing with Danny inside someone: give the controls and powers back
	Super::Deinitialize();
}

ACharacter* UDPOvershadowSubsystem::GetDanny() const
{
	return Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

bool UDPOvershadowSubsystem::CanStart(const ACharacter* Player) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Player || CVarDPOvershadow.GetValueOnGameThread() == 0 || !Progress || !Progress->CanUsePower(EDPPower::Overshadow))
	{
		return false;
	}
	if (!ReadBool(Player, TEXT("GoneGhost?")) || ReadBool(Player, TEXT("isFightModeActive?")) || ReadBool(Player, TEXT("isLockedOn?")) || Player->IsHidden())
	{
		return false;
	}
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	const UGameInstance* GI = GetWorld()->GetGameInstance();
	if ((Missions && Missions->IsCutscenePlaying()) || (GI && GI->GetSubsystem<UDPDialogueSubsystem>()->IsPlaying()))
	{
		return false;
	}
	double Power = 0.0;
	return UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), PowerStat, 0.0, Power) && Power > 10.0;
}

AActor* UDPOvershadowSubsystem::FindTarget(const ACharacter* Player) const
{
	TArray<AActor*> Candidates;
	for (TActorIterator<ADPCitizen> It(GetWorld()); It; ++It) { Candidates.Add(*It); }
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(this, CanTag, Tagged);
	Candidates.Append(Tagged);
	const FName Allow = AllowedTagNow(this);
	if (!Allow.IsNone())
	{
		UGameplayStatics::GetAllActorsWithTag(this, Allow, Tagged);
		Candidates.Append(Tagged);
	}
	const APlayerController* PC = Cast<APlayerController>(Player->GetController());
	const FVector Facing = (PC ? PC->GetControlRotation() : Player->GetActorRotation()).Vector().GetSafeNormal2D();
	AActor* Best = nullptr;
	float BestDist = Range;
	for (AActor* A : Candidates)
	{
		if (!A || A == Player || A->IsHidden() || A->IsActorBeingDestroyed())
		{
			continue;
		}
		const FVector To = A->GetActorLocation() - Player->GetActorLocation();
		const float Dist = To.Size();
		if (Dist < BestDist && FVector::DotProduct(To.GetSafeNormal2D(), Facing) > 0.3f)
		{
			BestDist = Dist;
			Best = A;
		}
	}
	return Best;
}

FText UDPOvershadowSubsystem::GetPrompt() const
{
	const FText Key = UDPInputDeviceSubsystem::GetKeyLabelForAction(this, OvershadowAction());
	if (State == EState::Inside)
	{
		return FText::Format(NSLOCTEXT("DP", "OvershadowLeave", "{0}: Leave"), Key);
	}
	const ACharacter* Player = GetDanny();
	if (State == EState::None && CanStart(Player) && FindTarget(Player))
	{
		return FText::Format(NSLOCTEXT("DP", "OvershadowPrompt", "{0}: Overshadow"), Key);
	}
	return FText::GetEmpty();
}

void UDPOvershadowSubsystem::ButtonPressed()
{
	if (State == EState::Inside)
	{
		Release();
		return;
	}
	ACharacter* Player = GetDanny();
	AActor* Target = (State == EState::None && CanStart(Player)) ? FindTarget(Player) : nullptr;
	if (!Target)
	{
		return;
	}
	StartOn(Player, Target);
}

void UDPOvershadowSubsystem::StartOn(ACharacter* Player, AActor* Target)
{
	Danny = Player;
	Host = Target;
	HostHalf = Target->GetSimpleCollisionHalfHeight();
	const FName Allow = AllowedTagNow(this);
	ReportTag = (!Allow.IsNone() && Target->ActorHasTag(Allow)) ? Allow : NAME_None;
	EnterFrom = Player->GetActorLocation();
	MeshScale = Player->GetMesh()->GetRelativeScale3D();
	if (UDPSprintSubsystem* Sprint = GetWorld()->GetSubsystem<UDPSprintSubsystem>())
	{
		if (Sprint->IsSprinting()) { Sprint->Toggle(); }       // back to his own speeds before they are saved
	}
	UCharacterMovementComponent* Move = Player->GetCharacterMovement();
	SavedWalkSpeed = Move->MaxWalkSpeed;
	Move->StopMovementImmediately();
	Move->DisableMovement();
	if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this))
	{
		Combat->Flash(Player, FLinearColor(0.2f, 1.f, 0.3f), EnterSeconds + 0.1f);
	}
	UGameSoundLibrary::PlayGameSound(this, TEXT("OvershadowEnter"), Target->GetActorLocation(), true);
	UDPReputationGlue::Fire(this, TEXT("OvershadowWitnessed"), Target->GetActorLocation());      // anyone who sees him go into someone
	State = EState::Entering;
	StateTime = 0.f;
}

void UDPOvershadowSubsystem::FinishEntering()
{
	ACharacter* Player = Danny.Get();
	AActor* Target = Host.Get();
	if (!Player || !Target)
	{
		Release();
		return;
	}
	Target->SetActorEnableCollision(false);
	if (!Target->IsA<ADPCitizen>())
	{
		// a story character: stop their own walking and thinking while he is in them
		bHostTicked = Target->IsActorTickEnabled();
		Target->SetActorTickEnabled(false);
		if (ACharacter* C = Cast<ACharacter>(Target))
		{
			C->GetCharacterMovement()->DisableMovement();
			if (AAIController* AI = Cast<AAIController>(C->GetController()))
			{
				AI->StopMovement();
				if (UBrainComponent* Brain = AI->GetBrainComponent()) { Brain->PauseLogic(TEXT("Overshadow")); }
			}
		}
	}
	const float DannyHalf = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = Target->GetActorLocation() - FVector(0.f, 0.f, HostHalf);
	Player->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, DannyHalf + 2.f), FRotator(0.f, Target->GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Player->GetMesh()->SetRelativeScale3D(MeshScale);
	Player->SetActorHiddenInGame(true);
	CallNoArgs(Player, TEXT("WalkingControls"));          // the Blueprint's own on-foot set-up: no flying while in someone
	UCharacterMovementComponent* Move = Player->GetCharacterMovement();
	Move->SetMovementMode(MOVE_Walking);
	Move->MaxWalkSpeed = WalkSpeed;
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		bSavedSuppressed = Progress->ArePowersSuppressed();
		Progress->SetPowersSuppressed(true);
		bSuppressedByUs = true;
	}
	SwapInput(true);
	State = EState::Inside;
	GlowTimer = 0.f;
	HostLoop = nullptr;
	if (!ReportTag.IsNone())
	{
		if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this)) { Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, ReportTag, 1); }
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Overshadowing %s"), *Target->GetName());
}

void UDPOvershadowSubsystem::SetHostPose(bool bMoving)
{
	AActor* Target = Host.Get();
	if (ADPCitizen* Citizen = Cast<ADPCitizen>(Target))
	{
		Citizen->SetOvershadowPose(bMoving);
	}
	else if (ADPStoryNPC* Npc = Cast<ADPStoryNPC>(Target))
	{
		UAnimationAsset* Want = bMoving && Npc->WalkAnimation ? Npc->WalkAnimation.Get() : Npc->IdleAnimation.Get();
		if (Want && Want != HostLoop.Get() && !Npc->GetMesh()->GetAnimClass())
		{
			HostLoop = Want;
			Npc->GetMesh()->PlayAnimation(Want, true);
		}
	}
}

void UDPOvershadowSubsystem::HoldHost(float DeltaTime)
{
	ACharacter* Player = Danny.Get();
	AActor* Target = Host.Get();
	const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
	double Health = 1.0;
	UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), HealthStat, 0.0, Health);
	if (!Player || !Target || Target->IsActorBeingDestroyed() || !ReadBool(Player, TEXT("GoneGhost?")) || Health <= 0.0 || (Missions && Missions->IsCutscenePlaying()))
	{
		Release();
		return;
	}
	if (!Player->IsHidden()) { Player->SetActorHiddenInGame(true); }
	const float DannyHalf = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = Player->GetActorLocation() - FVector(0.f, 0.f, DannyHalf);
	Target->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, HostHalf), FRotator(0.f, Player->GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	SetHostPose(Player->GetVelocity().Size2D() > 20.f);
	GlowTimer -= DeltaTime;
	if (GlowTimer <= 0.f)
	{
		GlowTimer = 0.4f;
		if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(Target, FLinearColor(0.04f, 0.3f, 0.06f), 0.6f); }     // a faint green glow
	}
	double Power = 0.0;
	if (UDPPowerLibrary::CallStat(Player, TEXT("Stat Check"), PowerStat, 0.0, Power))
	{
		double Unused = 0.0;
		Power = FMath::Max(0.0, Power - 100.0 / Seconds * DeltaTime);
		UDPPowerLibrary::CallStat(Player, TEXT("Set Stat Value"), PowerStat, Power, Unused);
		if (Power <= 3.0)
		{
			// out of power: thrown out while still a ghost, before the Blueprint's own empty-power change-back can happen in front of people
			UE_LOG(LogDannyPhantom, Log, TEXT("Overshadow: out of power"));
			Release();
		}
	}
}

void UDPOvershadowSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (State == EState::Entering)
	{
		ACharacter* Player = Danny.Get();
		AActor* Target = Host.Get();
		if (!Player || !Target)
		{
			Release();
			return;
		}
		StateTime += DeltaTime;
		const float A = FMath::Clamp(StateTime / EnterSeconds, 0.f, 1.f);
		const FVector Chest = Target->GetActorLocation() + FVector(0.f, 0.f, HostHalf * 0.35f);
		Player->SetActorLocation(FMath::Lerp(EnterFrom, Chest, A * A), false, nullptr, ETeleportType::TeleportPhysics);
		Player->GetMesh()->SetRelativeScale3D(MeshScale * (1.f - 0.85f * A));
		if (A >= 1.f) { FinishEntering(); }
	}
	else if (State == EState::Inside)
	{
		HoldHost(DeltaTime);
	}
}

void UDPOvershadowSubsystem::SwapInput(bool bInside)
{
	ACharacter* Player = Danny.Get();
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Sub = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Sub || !bInside)
	{
		RestoreGlobal();
		return;
	}
	// only walking, looking, sprint, pause, map and the Overshadow button itself while in someone
	UInputMappingContext* Only = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/ThirdPerson/Input/IMC_Overshadow.IMC_Overshadow"));
	if (!Only)
	{
		return;
	}
	InputSub = Sub;
	RemovedContexts.Reset();
	for (const TCHAR* Path : { TEXT("/Game/ThirdPerson/Input/IMC_Default.IMC_Default"), TEXT("/Game/ThirdPerson/Input/IMC_lockedOn.IMC_lockedOn") })
	{
		UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, Path);
		if (Context && Sub->HasMappingContext(Context))
		{
			Sub->RemoveMappingContext(Context);
			RemovedContexts.Add(Context);
		}
	}
	Sub->AddMappingContext(Only, 0);
	AddedContext = Only;
}

void UDPOvershadowSubsystem::RestoreGlobal()
{
	if (UEnhancedInputLocalPlayerSubsystem* Sub = InputSub.Get())
	{
		if (UInputMappingContext* Only = AddedContext.Get()) { Sub->RemoveMappingContext(Only); }
		for (const TWeakObjectPtr<UInputMappingContext>& Context : RemovedContexts)
		{
			if (Context.IsValid()) { Sub->AddMappingContext(Context.Get(), 0); }
		}
	}
	InputSub = nullptr;
	AddedContext = nullptr;
	RemovedContexts.Reset();
	if (bSuppressedByUs)
	{
		bSuppressedByUs = false;
		if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this)) { Progress->SetPowersSuppressed(bSavedSuppressed); }
	}
}

void UDPOvershadowSubsystem::Release()
{
	if (State == EState::None)
	{
		return;
	}
	ACharacter* Player = Danny.Get();
	AActor* Target = Host.Get();
	State = EState::None;
	RestoreGlobal();
	if (Player)
	{
		// out behind them, on a spot where he fits
		FVector Spot = Player->GetActorLocation();
		if (Target)
		{
			const FVector Back = -Target->GetActorForwardVector().GetSafeNormal2D();
			const FVector Side(-Back.Y, Back.X, 0.f);
			for (const FVector Offset : { Back * 120.f, Side * 120.f, -Side * 120.f, -Back * 120.f })
			{
				FVector Try = Player->GetActorLocation() + Offset;
				if (GetWorld()->FindTeleportSpot(Player, Try, Player->GetActorRotation()))
				{
					Spot = Try;
					break;
				}
			}
		}
		Player->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
		Player->GetMesh()->SetRelativeScale3D(MeshScale);
		Player->SetActorHiddenInGame(false);
		UCharacterMovementComponent* Move = Player->GetCharacterMovement();
		Move->SetMovementMode(MOVE_Walking);
		Move->Velocity = FVector::ZeroVector;
		if (UDPSprintSubsystem* Sprint = GetWorld()->GetSubsystem<UDPSprintSubsystem>())
		{
			if (Sprint->IsSprinting()) { Sprint->Toggle(); }
		}
		if (SavedWalkSpeed > 0.f) { Move->MaxWalkSpeed = SavedWalkSpeed; }
		if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(this)) { Combat->Flash(Player, FLinearColor(0.2f, 1.f, 0.3f), 0.3f); }
		UGameSoundLibrary::PlayGameSound(this, TEXT("OvershadowExit"), Spot, true);
	}
	if (Target)
	{
		Target->SetActorEnableCollision(true);
		static const FText Dazed[] = {
			NSLOCTEXT("DP", "Dazed1", "Huh? How did I get over here?"), NSLOCTEXT("DP", "Dazed2", "Whoa... I just lost a whole minute."),
			NSLOCTEXT("DP", "Dazed3", "Why do I feel so cold all of a sudden?"), NSLOCTEXT("DP", "Dazed4", "Was I... walking? Weird."),
			NSLOCTEXT("DP", "Dazed5", "Ugh, my head's all fuzzy.") };
		if (ADPCitizen* Citizen = Cast<ADPCitizen>(Target))
		{
			Citizen->ReleaseFromOvershadow(Dazed[FMath::RandRange(0, UE_ARRAY_COUNT(Dazed) - 1)]);
		}
		else
		{
			Target->SetActorTickEnabled(bHostTicked);
			if (ACharacter* C = Cast<ACharacter>(Target))
			{
				C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
				if (AAIController* AI = Cast<AAIController>(C->GetController()))
				{
					if (UBrainComponent* Brain = AI->GetBrainComponent()) { Brain->ResumeLogic(TEXT("Overshadow")); }
				}
			}
		}
		UE_LOG(LogDannyPhantom, Log, TEXT("Left %s"), *Target->GetName());
	}
	Danny = nullptr;
	Host = nullptr;
}
