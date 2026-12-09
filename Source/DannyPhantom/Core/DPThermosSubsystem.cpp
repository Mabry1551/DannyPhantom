#include "Core/DPThermosSubsystem.h"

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
#include "GameFramework/PlayerController.h"
#include "Missions/DPDialogueSubsystem.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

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
	Held.Add(Ghost->GetClass());
	UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: caught %s (%d of %d)"), *Ghost->GetClass()->GetName(), Held.Num(), Capacity);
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
			if (Ember->TryThermosCapture(const_cast<APawn*>(Pawn)))
			{
				UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: Ember captured"));
				return true;
			}
			break;          // she is not ready; the thermos does nothing to her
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
			Held.Add(Ghost->GetClass());
			LastUse = -100.0;          // already counted; the destroy below must not count it twice
			UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: caught %s in one hit (%d of %d)"), *Ghost->GetClass()->GetName(), Held.Num(), Capacity);
			Ghost->Destroy();
			return true;
		}
		if (Hit.bBlockingHit)
		{
			break;          // a wall is in the way
		}
	}
	return false;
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
	LastUse = -100.0;
	if (IsAtPortal(Pawn))
	{
		UE_LOG(LogDannyPhantom, Log, TEXT("Thermos: %d ghosts sent back through the portal"), Held.Num());
		Held.Reset();
		if (Dialogue && !Dialogue->IsPlaying())
		{
			Dialogue->PlayDialogue(TEXT("Thermos_Emptied"));
		}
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
	Held.Reset();
	if (Dialogue && !Dialogue->IsPlaying())
	{
		Dialogue->PlayDialogue(TEXT("Thermos_Spill"));
	}
}
