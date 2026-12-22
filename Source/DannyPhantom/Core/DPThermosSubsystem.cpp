#include "Core/DPThermosSubsystem.h"
#include "Audio/SndGameSound.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/SkeletalMeshActor.h"

#include "Combat/DPCombatSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

#include "Economy/EcoWalletSubsystem.h"

#include "AIController.h"
#include "Components/SceneComponent.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DPPowerLibrary.h"
#include "Bosses/DPEmberBoss.h"
#include "Bosses/DPSkulkerBoss.h"
#include "GameFramework/PlayerController.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"
#include "Bosses/DPLunchLadyBoss.h"
#include "Bosses/DPTechnusBoss.h"
#include "Reputation/DPReputationGlue.h"
#include "Core/DPProgressSubsystem.h"
#include "Missions/DPMissionSubsystem.h"

const FName UDPThermosSubsystem::TechnusInComputerFlag(TEXT("TechnusInComputer"));
const FName UDPThermosSubsystem::TechnusSentBackFlag(TEXT("TechnusSentBack"));

namespace
{
	const FName ComputerTag(TEXT("TechnusComputer"));

	bool IsTechnus(const TSubclassOf<APawn>& Kind)
	{
		return Kind && Kind->GetName().Contains(TEXT("Technus"));
	}
}

void UDPThermosSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GetGameInstance()->GetTimerManager().SetTimer(ScanTimer, FTimerDelegate::CreateUObject(this, &UDPThermosSubsystem::Scan), 0.5f, true);
}

void UDPThermosSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(ScanTimer);
	}
	Super::Deinitialize();
}

UDPThermosSubsystem* UDPThermosSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UDPThermosSubsystem>() : nullptr;
}

void UDPThermosSubsystem::Scan()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (auto It = Watched.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
	static const FName EnemyTag(TEXT("Enemy"));
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		static const FName BossTagScan(TEXT("Boss"));
		if (Pawn && Pawn->ActorHasTag(BossTagScan) && !BossFullHealth.Contains(Pawn))
		{
			double Health = 0.0;
			if (UDPPowerLibrary::CallStat(Pawn, TEXT("Stat Check"), TEXT("NewEnumerator0"), 0.0, Health) && Health > 0.0)
			{
				BossFullHealth.Add(Pawn, Health);          // remembered the first time we see it
			}
		}
		if (Pawn && Pawn->ActorHasTag(EnemyTag) && !Watched.Contains(Pawn))
		{
			Watched.Add(Pawn);
			Pawn->OnDestroyed.AddUniqueDynamic(this, &UDPThermosSubsystem::HandleEnemyDestroyed);
		}
	}
}

void UDPThermosSubsystem::HandleEnemyDestroyed(AActor* DestroyedActor)
{
	APawn* Ghost = Cast<APawn>(DestroyedActor);
	UWorld* World = Ghost ? Ghost->GetWorld() : nullptr;
	if (!World || World->bIsTearingDown || FPlatformTime::Seconds() - LastUse > 2.0)
	{
		return;
	}
	const APlayerController* PC = World->GetFirstPlayerController();
	const APawn* Player = PC ? PC->GetPawn() : nullptr;
	if (!Player || FVector::Dist(Player->GetActorLocation(), Ghost->GetActorLocation()) > 3500.f || Held.Num() >= Capacity)
	{
		return;
	}
	if (Ghost->ActorHasTag(TEXT("Boss")) || Ghost->GetClass()->GetName().Contains(TEXT("Boss"))) { ++HeldBosses; }
	Held.Add(Ghost->GetClass());
	UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: caught %s (%d of %d)"), *Ghost->GetClass()->GetName(), Held.Num(), Capacity);
	UDPReputationGlue::Fire(Ghost, TEXT("GhostCaptured"), Ghost->GetActorLocation());
}

bool UDPThermosSubsystem::IsThermosOut(const APawn* Pawn)
{
	if (!Pawn)
	{
		return false;
	}
	const FObjectProperty* Prop = FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("Thermos"));
	const USceneComponent* Comp = Prop ? Cast<USceneComponent>(Prop->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	return Comp && Comp->IsVisible();
}

bool UDPThermosSubsystem::AllowUse(const UObject* WorldContextObject)
{
	const APawn* Pawn = Cast<APawn>(WorldContextObject);
	if (!Pawn || !IsThermosOut(Pawn))
	{
		return true;          // taking it out is always fine
	}
	const double Now = FPlatformTime::Seconds();
	if (IsFull())
	{
		if (Now - LastFullLine > 6.0)
		{
			LastFullLine = Now;
			UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
			if (Dialogue && !Dialogue->IsPlaying())
			{
				Dialogue->PlayDialogue(TEXT("Thermos_Full"));
			}
		}
		return false;
	}
	LastUse = Now;
	TryCapture(Pawn);
	return true;
}

// One hit is enough: whatever ghost the thermos is pointed at goes straight in.
// ---- the pull-in: the ghost shrinks and streaks into the thermos with a spiral of small lights, then Done runs ----
namespace
{
	TSet<TWeakObjectPtr<AActor>> PullingNow;

	FVector ThermosMouth(const APawn* Catcher)
	{
		if (!Catcher)
		{
			return FVector::ZeroVector;
		}
		if (const FObjectProperty* P = FindFProperty<FObjectProperty>(Catcher->GetClass(), TEXT("Thermos")))
		{
			if (const USceneComponent* C = Cast<USceneComponent>(P->GetObjectPropertyValue_InContainer(Catcher)))
			{
				return C->GetComponentLocation();
			}
		}
		return Catcher->GetActorLocation() + Catcher->GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 40.f);
	}

	struct FPullState
	{
		TWeakObjectPtr<AActor> Ghost;
		TWeakObjectPtr<const APawn> Catcher;
		FVector Start = FVector::ZeroVector;
		FVector Scale = FVector::OneVector;
		float T = 0.f;
		bool bPutBack = false;
		TArray<TWeakObjectPtr<AStaticMeshActor>> Bits;
		FTimerHandle Handle;
		TFunction<void()> Done;
	};

	void PlayPullIn(AActor* Ghost, const APawn* Catcher, bool bPutBackAfter, TFunction<void()> Done)
	{
		UWorld* World = Ghost ? Ghost->GetWorld() : nullptr;
		if (!World)
		{
			if (Done) { Done(); }
			return;
		}
		PullingNow.Add(Ghost);
		TSharedRef<FPullState> S = MakeShared<FPullState>();
		S->Ghost = Ghost;
		S->Catcher = Catcher;
		S->Start = Ghost->GetActorLocation();
		S->Scale = Ghost->GetActorScale3D();
		S->bPutBack = bPutBackAfter;
		S->Done = MoveTemp(Done);
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash"));
		for (int32 i = 0; i < 8 && Ball; ++i)
		{
			AStaticMeshActor* Bit = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), S->Start, FRotator::ZeroRotator);
			if (!Bit)
			{
				continue;
			}
			UStaticMeshComponent* C = Bit->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Ball);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			if (Glow)
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, Bit);
				D->SetVectorParameterValue(TEXT("Colour"), i % 2 ? FLinearColor(0.55f, 0.85f, 1.f) : FLinearColor(0.85f, 1.f, 1.f));
				C->SetMaterial(0, D);
			}
			Bit->SetActorScale3D(FVector(0.13f));
			S->Bits.Add(Bit);
		}
		if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(Ghost))
		{
			Combat->Flash(Ghost, FLinearColor(0.55f, 0.85f, 1.f), 0.6f);
		}
		World->GetTimerManager().SetTimer(S->Handle, FTimerDelegate::CreateLambda([S, World]()
		{
			TSharedRef<FPullState> Keep = S;
			Keep->T += 0.016f / 0.5f;
			const float T = FMath::Clamp(Keep->T, 0.f, 1.f);
			AActor* G = Keep->Ghost.Get();
			const FVector Mouth = Keep->Catcher.IsValid() ? ThermosMouth(Keep->Catcher.Get()) : Keep->Start;
			const FVector Along = FMath::Lerp(Keep->Start, Mouth, T * T);
			if (G)
			{
				G->SetActorLocation(Along, false, nullptr, ETeleportType::TeleportPhysics);
				G->SetActorScale3D(Keep->Scale * (1.f - 0.92f * T));
			}
			const FVector Axis = (Mouth - Keep->Start).GetSafeNormal();
			FVector Side, Up;
			Axis.FindBestAxisVectors(Side, Up);
			for (int32 i = 0; i < Keep->Bits.Num(); ++i)
			{
				if (AStaticMeshActor* Bit = Keep->Bits[i].Get())
				{
					const float Angle = T * 11.f + i * (2.f * PI / 8.f);
					const float Radius = 95.f * (1.f - T);
					Bit->SetActorLocation(Along + (Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * Radius);
				}
			}
			if (Keep->T >= 1.f)
			{
				World->GetTimerManager().ClearTimer(Keep->Handle);
				for (const TWeakObjectPtr<AStaticMeshActor>& Bit : Keep->Bits) { if (Bit.IsValid()) { Bit->Destroy(); } }
				PullingNow.Remove(Keep->Ghost);
				if (Keep->Done) { Keep->Done(); }
				if (Keep->bPutBack && Keep->Ghost.IsValid())
				{
					Keep->Ghost->SetActorLocation(Keep->Start, false, nullptr, ETeleportType::TeleportPhysics);
					Keep->Ghost->SetActorScale3D(Keep->Scale);
				}
			}
		}), 0.016f, true);
	}
}

namespace
{
	// ---- the send-back: each ghost pops out of the thermos as a green glow and spirals into the portal ----
	struct FSendState
	{
		TArray<TWeakObjectPtr<AActor>> Figures;
		TArray<FVector> Scales;
		TArray<TWeakObjectPtr<AStaticMeshActor>> Bits;
		TWeakObjectPtr<AActor> Portal;
		FVector Start = FVector::ZeroVector;
		FVector Mouth = FVector::ZeroVector;
		float T = 0.f;
		FTimerHandle Handle;
		TFunction<void()> Done;
	};

	void PlaySendBack(UWorld* World, const APawn* Pawn, const TArray<TSubclassOf<APawn>>& Kinds, AActor* Portal, TFunction<void()> Done)
	{
		if (!World || !Pawn || !Portal)
		{
			if (Done) { Done(); }
			return;
		}
		TSharedRef<FSendState> S = MakeShared<FSendState>();
		S->Portal = Portal;
		S->Start = ThermosMouth(Pawn);
		FVector Extent;
		Portal->GetActorBounds(true, S->Mouth, Extent);
		S->Done = MoveTemp(Done);
		UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Combat/M_HitFlash.M_HitFlash"));
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		const FLinearColor Green(0.3f, 1.f, 0.35f);
		for (int32 k = 0; k < FMath::Min(Kinds.Num(), 3); ++k)
		{
			// the ghost's own body, taken from its class, glowing green
			const ACharacter* Proto = Kinds[k] ? Cast<ACharacter>(Kinds[k]->GetDefaultObject()) : nullptr;
			USkeletalMesh* Body = Proto && Proto->GetMesh() ? Proto->GetMesh()->GetSkeletalMeshAsset() : nullptr;
			AActor* Figure = nullptr;
			FVector Scale(1.f);
			if (Body)
			{
				ASkeletalMeshActor* A = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), S->Start, Pawn->GetActorRotation());
				if (A)
				{
					USkeletalMeshComponent* C = A->GetSkeletalMeshComponent();
					C->SetSkeletalMeshAsset(Body);
					C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					C->SetCastShadow(false);
					C->SetRelativeLocation(Proto->GetMesh()->GetRelativeLocation());
					Scale = Proto->GetMesh()->GetRelativeScale3D() * Proto->GetActorScale3D();
					C->SetRelativeScale3D(Scale);
					if (Glow)
					{
						UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, A);
						D->SetVectorParameterValue(TEXT("Colour"), Green);
						C->SetOverlayMaterial(D);
					}
					Figure = A;
				}
			}
			else if (Ball)
			{
				AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), S->Start, FRotator::ZeroRotator);
				if (A)
				{
					UStaticMeshComponent* C = A->GetStaticMeshComponent();
					C->SetMobility(EComponentMobility::Movable);
					C->SetStaticMesh(Ball);
					C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					if (Glow) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, A); D->SetVectorParameterValue(TEXT("Colour"), Green); C->SetMaterial(0, D); }
					Scale = FVector(0.6f);
					Figure = A;
				}
			}
			if (Figure)
			{
				Figure->SetActorScale3D(FVector(0.05f));
				S->Figures.Add(Figure);
				S->Scales.Add(FVector(1.f));
			}
		}
		for (int32 i = 0; i < 10 && Ball; ++i)
		{
			AStaticMeshActor* Bit = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), S->Start, FRotator::ZeroRotator);
			if (!Bit)
			{
				continue;
			}
			UStaticMeshComponent* C = Bit->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Ball);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			if (Glow) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glow, Bit); D->SetVectorParameterValue(TEXT("Colour"), i % 2 ? Green : FLinearColor(0.75f, 1.f, 0.6f)); C->SetMaterial(0, D); }
			Bit->SetActorScale3D(FVector(0.12f));
			S->Bits.Add(Bit);
		}
		World->GetTimerManager().SetTimer(S->Handle, FTimerDelegate::CreateLambda([S, World]()
		{
			TSharedRef<FSendState> Keep = S;
			Keep->T += 0.016f / 1.f;                      // about one second in all
			const float T = FMath::Clamp(Keep->T, 0.f, 1.f);
			const float Pop = FMath::Clamp(T / 0.25f, 0.f, 1.f);           // out of the thermos and up to size
			const float Fly = FMath::Clamp((T - 0.25f) / 0.75f, 0.f, 1.f);  // then drawn into the portal, shrinking
			const FVector Axis = (Keep->Mouth - Keep->Start).GetSafeNormal();
			FVector Side, Up;
			Axis.FindBestAxisVectors(Side, Up);
			const FVector Lifted = Keep->Start + FVector(0.f, 0.f, 60.f * Pop);
			const FVector Along = FMath::Lerp(Lifted, Keep->Mouth, Fly * Fly);
			for (int32 k = 0; k < Keep->Figures.Num(); ++k)
			{
				if (AActor* F = Keep->Figures[k].Get())
				{
					const float Angle = Fly * 9.f + k * 2.1f;
					const float Radius = 70.f * Fly * (1.f - Fly) * 4.f;
					F->SetActorLocation(Along + (Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * Radius);
					F->SetActorRotation(FRotator(0.f, F->GetActorRotation().Yaw + 900.f * 0.016f * Fly, 0.f));
					F->SetActorScale3D(FVector(FMath::Lerp(0.05f, 0.65f, Pop) * (1.f - 0.95f * Fly)));
				}
			}
			for (int32 i = 0; i < Keep->Bits.Num(); ++i)
			{
				if (AStaticMeshActor* Bit = Keep->Bits[i].Get())
				{
					const float Angle = T * 12.f + i * (2.f * PI / 10.f);
					Bit->SetActorLocation(Along + (Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * 110.f * (1.f - Fly));
				}
			}
			if (Keep->T >= 1.f)
			{
				World->GetTimerManager().ClearTimer(Keep->Handle);
				for (const TWeakObjectPtr<AActor>& F : Keep->Figures) { if (F.IsValid()) { F->Destroy(); } }
				for (const TWeakObjectPtr<AStaticMeshActor>& Bit : Keep->Bits) { if (Bit.IsValid()) { Bit->Destroy(); } }
				if (AActor* P = Keep->Portal.Get())
				{
					if (UDPCombatSubsystem* Combat = UDPCombatSubsystem::Get(P)) { Combat->Flash(P, FLinearColor(0.3f, 1.f, 0.35f), 0.5f); }
					UGameSoundLibrary::PlayGameSound(P, TEXT("PortalSendBack"), Keep->Mouth, true);
				}
				if (Keep->Done) { Keep->Done(); }
			}
		}), 0.016f, true);
	}
}

bool UDPThermosSubsystem::TryCapture(const APawn* Pawn)
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World || IsFull())
	{
		return false;
	}
	FVector Hand = Pawn->GetActorLocation();
	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		static const FName HandSocket(TEXT("NS_Attack_right"));
		if (Character->GetMesh() && Character->GetMesh()->DoesSocketExist(HandSocket))
		{
			Hand = Character->GetMesh()->GetSocketLocation(HandSocket);
		}
	}
	const FVector End = Hand + UDPPowerLibrary::GetAimDirection(Pawn) * Reach;
	TArray<FHitResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DPThermos), false, Pawn);
	World->SweepMultiByChannel(Hits, Hand, End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(60.f), Query);
	static const FName EnemyTag(TEXT("Enemy"));
	for (const FHitResult& Hit : Hits)
	{
		APawn* Ghost = Cast<APawn>(Hit.GetActor());
		// bosses: not until they are worn down
		if (ADPEmberBoss* Ember = Cast<ADPEmberBoss>(Ghost))
		{
			if (PullingNow.Contains(Ember))
			{
				return true;        // already on her way in
			}
			if (Ember->CanThermosCapture(Pawn))
			{
				Ember->NotifyCaptureStarted();
				TWeakObjectPtr<ADPEmberBoss> WeakBoss = Ember;
				TWeakObjectPtr<const APawn> WeakPawn = Pawn;
				PlayPullIn(Ember, Pawn, true, [WeakBoss, WeakPawn]()
				{
					if (WeakBoss.IsValid() && WeakPawn.IsValid() && WeakBoss->TryThermosCapture(const_cast<APawn*>(WeakPawn.Get())))
					{
						UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: Ember captured"));
						UDPReputationGlue::Fire(WeakPawn.Get(), TEXT("BossBeaten"), WeakPawn->GetActorLocation(), nullptr, TEXT("Boss:Ember"));
						UGameSoundLibrary::PlayGameSound(WeakPawn.Get(), TEXT("ThermosCapture"));
					}
				});
				return true;
			}
			break;          // she is not ready; the thermos does nothing to her
		}
		if (ADPSkulkerBoss* Skulker = Cast<ADPSkulkerBoss>(Ghost))
		{
			if (PullingNow.Contains(Skulker))
			{
				return true;
			}
			if (Skulker->CanThermosCapture(Pawn))
			{
				TWeakObjectPtr<ADPSkulkerBoss> WeakBoss = Skulker;
				TWeakObjectPtr<const APawn> WeakPawn = Pawn;
				PlayPullIn(Skulker, Pawn, true, [WeakBoss, WeakPawn]()
				{
					if (WeakBoss.IsValid() && WeakPawn.IsValid() && WeakBoss->TryThermosCapture(const_cast<APawn*>(WeakPawn.Get())))
					{
						UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: Skulker captured"));
						UDPReputationGlue::Fire(WeakPawn.Get(), TEXT("BossBeaten"), WeakPawn->GetActorLocation(), nullptr, TEXT("Boss:Skulker"));
					}
				});
				return true;
			}
			break;          // his suit is still running; the thermos does nothing to him
		}
		if (ADPTechnusBoss* Technus = Cast<ADPTechnusBoss>(Ghost))
		{
			if (PullingNow.Contains(Technus))
			{
				return true;
			}
			if (Technus->CanThermosCapture(Pawn))
			{
				Technus->NotifyCaptureStarted();
				TWeakObjectPtr<ADPTechnusBoss> WeakBoss = Technus;
				TWeakObjectPtr<const APawn> WeakPawn = Pawn;
				PlayPullIn(Technus, Pawn, true, [WeakBoss, WeakPawn]()
				{
					if (WeakBoss.IsValid() && WeakPawn.IsValid() && WeakBoss->TryThermosCapture(const_cast<APawn*>(WeakPawn.Get())))
					{
						UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: Technus captured"));
						UDPReputationGlue::Fire(WeakPawn.Get(), TEXT("BossBeaten"), WeakPawn->GetActorLocation(), nullptr, TEXT("Boss:Technus"));
						UGameSoundLibrary::PlayGameSound(WeakPawn.Get(), TEXT("ThermosCapture"));
					}
				});
				return true;
			}
			break;          // not worn down yet; the thermos does nothing to him
		}
		if (ADPLunchLadyBoss* Lady = Cast<ADPLunchLadyBoss>(Ghost))
		{
			if (PullingNow.Contains(Lady))
			{
				return true;
			}
			if (Lady->CanThermosCapture(Pawn))
			{
				Lady->NotifyCaptureStarted();
				TWeakObjectPtr<ADPLunchLadyBoss> WeakBoss = Lady;
				TWeakObjectPtr<const APawn> WeakPawn = Pawn;
				PlayPullIn(Lady, Pawn, true, [WeakBoss, WeakPawn]()
				{
					if (WeakBoss.IsValid() && WeakPawn.IsValid() && WeakBoss->TryThermosCapture(const_cast<APawn*>(WeakPawn.Get())))
					{
						UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: the Lunch Lady captured"));
						UDPReputationGlue::Fire(WeakPawn.Get(), TEXT("BossBeaten"), WeakPawn->GetActorLocation(), nullptr, TEXT("Boss:LunchLady"));
						UGameSoundLibrary::PlayGameSound(WeakPawn.Get(), TEXT("ThermosCapture"));
					}
				});
				return true;
			}
			break;          // not worn down yet; the thermos does nothing to her
		}
		static const FName BossTag(TEXT("Boss"));
		if (Ghost && Ghost->ActorHasTag(BossTag))
		{
			double Health = 0.0;
			const double* Full = BossFullHealth.Find(Ghost);
			if (!UDPPowerLibrary::CallStat(Ghost, TEXT("Stat Check"), TEXT("NewEnumerator0"), 0.0, Health) || !Full || Health > *Full * BossCaptureHealth)
			{
				break;          // still too strong
			}
		}
		if (Ghost && Ghost->ActorHasTag(EnemyTag))
		{
			if (Ghost->ActorHasTag(TEXT("Boss")) || Ghost->GetClass()->GetName().Contains(TEXT("Boss"))) { ++HeldBosses; }
			Held.Add(Ghost->GetClass());
			LastUse = -100.0;          // already counted; the destroy below must not count it twice
			UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: caught %s in one hit (%d of %d)"), *Ghost->GetClass()->GetName(), Held.Num(), Capacity);
			UDPReputationGlue::Fire(Pawn, TEXT("GhostCaptured"), Ghost->GetActorLocation());
			UGameSoundLibrary::PlayGameSound(Pawn, TEXT("ThermosCapture"), Pawn->GetActorLocation(), true);
			// it is caught and counted; it just takes half a second to get into the thermos
			Ghost->Tags.Remove(EnemyTag);
			Ghost->SetActorEnableCollision(false);
			Ghost->CustomTimeDilation = 0.02f;
			TWeakObjectPtr<APawn> WeakGhost = Ghost;
			PlayPullIn(Ghost, Pawn, false, [WeakGhost]() { if (WeakGhost.IsValid()) { WeakGhost->Destroy(); } });
			return true;
		}
		if (Hit.bBlockingHit)
		{
			break;          // a wall is in the way
		}
	}
	return false;
}

void UDPThermosSubsystem::EnsureHolding()
{
	if (Held.Num() == 0)
	{
		Held.Add(nullptr);
		HeldBosses = 1;
	}
}

bool UDPThermosSubsystem::CanEmpty(const APawn* Pawn) const
{
	return Held.Num() > 0 && IsThermosOut(Pawn);
}

bool UDPThermosSubsystem::IsAtPortal(const APawn* Pawn) const
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetClass()->GetName().Contains(TEXT("BP_Portal")) && FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation()) < PortalDistance)
		{
			return true;
		}
	}
	return false;
}

void UDPThermosSubsystem::Empty(APawn* Pawn)
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World || Held.Num() == 0)
	{
		return;
	}
	UDPDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
	if (HoldsTechnus())
	{
		// next to a computer, Technus goes into it (that is what unlocks it). Any other ghost stays in the thermos.
		if (AActor* Computer = FindComputer(Pawn))
		{
			ReleaseTechnusInto(Pawn, Computer);
			return;
		}
	}
	LastUse = -100.0;
	if (IsAtPortal(Pawn))
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: %d ghosts sent back through the portal"), Held.Num());
		const int32 Bosses = FMath::Min(HeldBosses, Held.Num());
		const int32 Pay = (Held.Num() - Bosses) * PortalPayPerGhost + Bosses * PortalPayPerBoss;
		const TArray<TSubclassOf<APawn>> Kinds = Held;
		const bool bTechnusGone = HoldsTechnus();
		if (bTechnusGone)
		{
			// into the portal, not into the computer: nothing unlocks
			if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Pawn)) { Progress->SetStoryFlag(TechnusSentBackFlag); }
			UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: Technus went back through the portal, so the computer stays locked"));
		}
		HeldBosses = 0;
		Held.Reset();          // emptied at once: the effect below cannot be used twice
		AActor* Portal = nullptr;
		for (TActorIterator<AActor> It(World); It && !Portal; ++It)
		{
			if (It->GetClass()->GetName().Contains(TEXT("BP_Portal")) && FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation()) < PortalDistance) { Portal = *It; }
		}
		UGameSoundLibrary::PlayGameSound(Pawn, TEXT("ThermosEmpty"), Pawn->GetActorLocation(), true);
		TWeakObjectPtr<UDPThermosSubsystem> WeakThis = this;
		PlaySendBack(World, Pawn, Kinds, Portal, [WeakThis, Pay, bTechnusGone]()
		{
			UDPThermosSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			const UDPProgressSubsystem* Progress = Self->GetGameInstance()->GetSubsystem<UDPProgressSubsystem>();
			if (bTechnusGone && Progress && !Progress->HasStoryFlag(TechnusInComputerFlag))
			{
				if (UDPMissionSubsystem* Missions = Self->GetGameInstance()->GetSubsystem<UDPMissionSubsystem>())
				{
					Missions->ShowTip(NSLOCTEXT("DP", "TechnusPortal", "Technus is back in the Ghost Zone. The computer he could have opened stays locked."), 8.f);
				}
			}
			if (UEcoWalletSubsystem* Wallet = Self->GetGameInstance()->GetSubsystem<UEcoWalletSubsystem>())
			{
				Wallet->AddMoney(Pay, NSLOCTEXT("DP", "MoneyPortal", "Ghost sent back"));
			}
			UDPDialogueSubsystem* Talk = Self->GetGameInstance()->GetSubsystem<UDPDialogueSubsystem>();
			if (Talk && !Talk->IsPlaying())
			{
				Talk->PlayDialogue(TEXT("Thermos_Emptied"));
			}
			if (UDPMissionSubsystem* Missions = Self->GetGameInstance()->GetSubsystem<UDPMissionSubsystem>())
			{
				Missions->ReportObjectiveEvent(EDPObjectiveType::Custom, TEXT("PortalReturn"), 1);      // the "return the ghost" step
			}
		});
		return;
	}
	const FVector Forward = Pawn->GetActorForwardVector();
	const int32 Count = Held.Num();
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = (static_cast<float>(i) - (Count - 1) * 0.5f) * 45.f;
		const FVector Where = Pawn->GetActorLocation() + Forward.RotateAngleAxis(Angle, FVector::UpVector) * 380.f + FVector(0.f, 0.f, 60.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (APawn* Ghost = Held[i] ? World->SpawnActor<APawn>(Held[i], Where, (-Forward).Rotation(), Params) : nullptr)
		{
			if (!Ghost->GetController())
			{
				Ghost->SpawnDefaultController();
			}
		}
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: emptied away from the portal, %d ghosts are loose again"), Count);
	UGameSoundLibrary::PlayGameSound(Pawn, TEXT("ThermosEmpty"), Pawn->GetActorLocation(), true);
	Held.Reset();
	HeldBosses = 0;
	if (Dialogue && !Dialogue->IsPlaying())
	{
		Dialogue->PlayDialogue(TEXT("Thermos_Spill"));
	}
}

bool UDPThermosSubsystem::HoldsTechnus() const
{
	return Held.ContainsByPredicate([](const TSubclassOf<APawn>& Kind) { return IsTechnus(Kind); });
}

AActor* UDPThermosSubsystem::FindComputer(const APawn* Pawn) const
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	AActor* Best = nullptr;
	float BestDist = ComputerDistance;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const float Dist = FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation());
		if (Dist < BestDist && It->ActorHasTag(ComputerTag))
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	return Best;
}

bool UDPThermosSubsystem::IsAtComputer(const APawn* Pawn) const
{
	return HoldsTechnus() && FindComputer(Pawn) != nullptr;
}

bool UDPThermosSubsystem::ReleaseTechnusInto(APawn* Pawn, AActor* Computer)
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	const int32 Index = Held.IndexOfByPredicate([](const TSubclassOf<APawn>& Kind) { return IsTechnus(Kind); });
	if (!World || !Computer || Index == INDEX_NONE)
	{
		return false;
	}
	const TArray<TSubclassOf<APawn>> Kinds = { Held[Index] };
	const AActor* Proto = Cast<AActor>(Held[Index]->GetDefaultObject());
	const bool bCountedAsBoss = (Proto && Proto->ActorHasTag(TEXT("Boss"))) || Held[Index]->GetName().Contains(TEXT("Boss"));
	Held.RemoveAt(Index);
	HeldBosses = FMath::Clamp(HeldBosses - (bCountedAsBoss ? 1 : 0), 0, Held.Num());
	LastUse = -100.0;
	if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(Pawn))
	{
		Progress->SetStoryFlag(TechnusInComputerFlag);            // set at once: the effect below is only for show
		Progress->SetStoryFlag(TechnusSentBackFlag, false);
	}
	UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: Technus let out into %s, the computer is unlocked"), *Computer->GetName());
	UGameSoundLibrary::PlayGameSound(Pawn, TEXT("ThermosEmpty"), Pawn->GetActorLocation(), true);
	TWeakObjectPtr<const APawn> WeakPawn = Pawn;
	PlaySendBack(World, Pawn, Kinds, Computer, [WeakPawn]()
	{
		if (UDPMissionSubsystem* Missions = WeakPawn.IsValid() ? UDPMissionSubsystem::Get(WeakPawn.Get()) : nullptr)
		{
			Missions->ShowTip(NSLOCTEXT("DP", "TechnusComputer", "Technus is inside the computer now. It is unlocked."), 8.f);
		}
	});
	return true;
}
