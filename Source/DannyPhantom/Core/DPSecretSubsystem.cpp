#include "Core/DPSecretSubsystem.h"
#include "Audio/SndGameSound.h"

#include "Components/SkeletalMeshComponent.h"
#include "Core/DPGameFlowLibrary.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Missions/DPDialogueSubsystem.h"
#include "Missions/DPMissionActors.h"
#include "Missions/DPMissionSubsystem.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"
#include "World/DPCitizens.h"
#include "World/DPTraffic.h"
#include "Reputation/DPReputationGlue.h"

static TAutoConsoleVariable<int32> CVarDPSecretRule(TEXT("DP.SecretRule"), 1, TEXT("1: being seen changing form by someone who does not know the secret sends the player back to the last checkpoint. 0: off."));

namespace
{
	const float SeeOutdoors = 1800.f;
	const float SeeIndoors = 1200.f;
	const float WatchSeconds = 1.0f;       // how long the change is visible for
	const float QuietAfterLoad = 5.f;      // the save puts him in the right form after a load: that is not a change anyone sees

	bool ReadBool(const UObject* Object, const TCHAR* Name)
	{
		const FBoolProperty* P = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		return P && P->GetPropertyValue_InContainer(Object);
	}

	bool NameHas(const FString& Name, std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* W : Words) { if (Name.Contains(W)) { return true; } }
		return false;
	}

	FText WhoText(const AActor* Who)
	{
		const FString Name = Who ? Who->GetClass()->GetName() + TEXT(" ") + Who->GetName() : FString();
		if (NameHas(Name, { TEXT("Maddie"), TEXT("Mom") })) { return NSLOCTEXT("DP", "SawMom", "Mom saw you change"); }
		if (NameHas(Name, { TEXT("Jack"), TEXT("Dad") })) { return NSLOCTEXT("DP", "SawDad", "Dad saw you change"); }
		if (Name.Contains(TEXT("Jazz"))) { return NSLOCTEXT("DP", "SawJazz", "Jazz saw you change"); }
		if (Name.Contains(TEXT("Dash"))) { return NSLOCTEXT("DP", "SawDash", "Dash saw you change"); }
		if (Name.Contains(TEXT("Paulina"))) { return NSLOCTEXT("DP", "SawPaulina", "Paulina saw you change"); }
		if (Name.Contains(TEXT("Lancer"))) { return NSLOCTEXT("DP", "SawLancer", "Mr. Lancer saw you change"); }
		if (Name.Contains(TEXT("Student"))) { return NSLOCTEXT("DP", "SawStudent", "A student saw you change"); }
		if (Name.Contains(TEXT("TrafficCar"))) { return NSLOCTEXT("DP", "SawDriver", "A driver saw you change"); }
		return NSLOCTEXT("DP", "SawSomeone", "Someone saw you change");
	}
}

void UDPSecretSubsystem::AllowChange(const UObject* WorldContextObject, float Seconds)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (UDPSecretSubsystem* Secret = World ? World->GetSubsystem<UDPSecretSubsystem>() : nullptr)
	{
		Secret->Allowed = FMath::Max(Secret->Allowed, Seconds);
	}
}

bool UDPSecretSubsystem::IsWitness(const AActor* Actor, const APawn* Player)
{
	static const FName Knows(TEXT("KnowsSecret"));
	static const FName Enemy(TEXT("Enemy"));
	if (!Actor || Actor == Player || Actor->IsHidden() || Actor->ActorHasTag(Knows) || Actor->ActorHasTag(Enemy))
	{
		return false;
	}
	if (Actor->IsA<ADPCitizen>())
	{
		return true;
	}
	if (const ADPTrafficCar* Car = Cast<ADPTrafficCar>(Actor))
	{
		return !Car->bParked && !Car->IsWrecked();      // a driver behind the wheel (parked cars are empty)
	}
	const ACharacter* Character = Cast<ACharacter>(Actor);
	if (!Character)
	{
		return false;
	}
	// friends who are in on it, and things that are not people
	FString Name = Actor->GetClass()->GetName() + TEXT(" ") + Actor->GetName();
	if (const USkeletalMeshComponent* Mesh = Character->GetMesh())
	{
		if (Mesh->GetSkeletalMeshAsset()) { Name += TEXT(" ") + Mesh->GetSkeletalMeshAsset()->GetName(); }
	}
	if (NameHas(Name, { TEXT("Sam"), TEXT("Tucker"), TEXT("Ghost"), TEXT("Ember"), TEXT("Plasmius"), TEXT("Boss"), TEXT("Skulker"), TEXT("Technus") }))
	{
		return false;
	}
	if (const ADPStoryNPC* Story = Cast<ADPStoryNPC>(Actor))
	{
		if (Story->Companion == EDPCompanion::Sam || Story->Companion == EDPCompanion::Tucker) { return false; }
	}
	return true;
}

bool UDPSecretSubsystem::RuleIsOff(const APawn* Player) const
{
	if (CVarDPSecretRule.GetValueOnGameThread() == 0 || bCaught || WorldAge < QuietAfterLoad || Allowed > 0.f)
	{
		return true;
	}
	const UGameInstance* GI = GetWorld()->GetGameInstance();
	if (const UDPDialogueSubsystem* Dialogue = GI ? GI->GetSubsystem<UDPDialogueSubsystem>() : nullptr)
	{
		if (Dialogue->IsPlaying()) { return true; }
	}
	if (const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
	{
		if (Progress->HasStoryFlag(TEXT("TownTrustsPhantom"))) { return true; }
	}
	if (const UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		FDPObjective Objective;
		if (Missions->IsCutscenePlaying() || (Missions->GetCurrentObjective(Objective) && Objective.bSecretRuleOff)) { return true; }
	}
	return false;
}

int32 UDPSecretSubsystem::GetWatchState(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UDPSecretSubsystem* Secret = World ? World->GetSubsystem<UDPSecretSubsystem>() : nullptr;
	return Secret ? Secret->WatchState : 0;
}

AActor* UDPSecretSubsystem::FindWitness(const APawn* Player, bool& bNear) const
{
	UWorld* World = GetWorld();
	const FString Map = UGameplayStatics::GetCurrentLevelName(World, true);
	const float Range = (Map.Contains(TEXT("OpenWorld")) || Map.Contains(TEXT("Beach"))) ? SeeOutdoors : SeeIndoors;
	const FVector Chest = Player->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const bool bPhantom = ReadBool(Player, TEXT("GoneGhost?"));     // a glowing ghost gets noticed even by people who are running from him
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (!(A->IsA<ACharacter>() || A->IsA<ADPCitizen>() || A->IsA<ADPTrafficCar>()) || !IsWitness(A, Player))
		{
			continue;
		}
		const FVector Eyes = A->GetActorLocation() + FVector(0.f, 0.f, A->IsA<ADPTrafficCar>() ? 120.f : 60.f);
		const FVector To = Chest - Eyes;
		const float Dist = To.Size();
		if (Dist > Range * 1.5f)
		{
			continue;
		}
		bNear = true;
		if (Dist > Range || (!bPhantom && FVector::DotProduct(A->GetActorForwardVector(), To.GetSafeNormal()) < -0.17f))     // about 200 degrees in front of them
		{
			continue;
		}
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DPSecret), false, A);
		Query.AddIgnoredActor(Player);
		if (!World->LineTraceSingleByChannel(Hit, Eyes, Chest, ECC_Visibility, Query))
		{
			return A;
		}
	}
	return nullptr;
}

void UDPSecretSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	WorldAge += DeltaTime;
	Allowed = FMath::Max(0.f, Allowed - DeltaTime);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || !FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?")))
	{
		LastForm = -1;
		return;
	}
	const int32 Form = ReadBool(Player, TEXT("GoneGhost?")) ? 1 : 0;
	WatchTimer -= DeltaTime;
	if (WatchTimer <= 0.f)
	{
		WatchTimer = 0.2f;
		bool bAnyNear = false;
		WatchState = (RuleIsOff(Player) || ReadBool(Player, TEXT("isInvisible?")) || !FindWitness(Player, bAnyNear)) ? 0 : (Form == 1 ? 2 : 1);
	}
	if (LastForm >= 0 && Form != LastForm && !RuleIsOff(Player))
	{
		Window = WatchSeconds;
		bNearDuringWindow = false;
	}
	LastForm = Form;
	if (Window <= 0.f)
	{
		return;
	}
	Window -= DeltaTime;
	if (RuleIsOff(Player) || ReadBool(Player, TEXT("isInvisible?")))
	{
		Window = 0.f;       // a cutscene began, or nobody can see him anyway
		return;
	}
	bool bNear = false;
	if (AActor* Who = FindWitness(Player, bNear))
	{
		Caught(Player, Who);
		return;
	}
	bNearDuringWindow |= bNear;
	if (Window <= 0.f && bNearDuringWindow)
	{
		// a close call: explain the rule once
		UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
		UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this);
		if (Progress && Missions && !Progress->HasStoryFlag(TEXT("Tip_SecretRule")))
		{
			Progress->SetStoryFlag(TEXT("Tip_SecretRule"));
			Missions->ShowTip(NSLOCTEXT("DP", "SecretTip", "That was close. Don't let anyone see you change: find a quiet spot first. Sam and Tucker are the only ones who know."), 12.f);
		}
	}
}

void UDPSecretSubsystem::CatchNow(const UObject* WorldContextObject, const AActor* Who)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UDPSecretSubsystem* Secret = World ? World->GetSubsystem<UDPSecretSubsystem>() : nullptr;
	APawn* Player = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
	if (Secret && Player && !Secret->bCaught)
	{
		Secret->Caught(Player, Who);
	}
}

void UDPSecretSubsystem::Caught(APawn* Player, const AActor* Who)
{
	bCaught = true;
	Window = 0.f;
	UGameSoundLibrary::PlayGameSound(this, TEXT("Caught"));
	UE_LOG(LogDannyPhantom, Log, TEXT("Caught changing form by %s"), Who ? *Who->GetName() : TEXT("?"));
	if (Who) { UDPReputationGlue::Fire(this, TEXT("Caught"), Who->GetActorLocation(), Who); }
	if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		Player->DisableInput(PC);
	}
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCaught(NSLOCTEXT("DP", "CaughtTitle", "YOU'VE BEEN CAUGHT"), WhoText(Who));
	}
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UDPSecretSubsystem::Reload, 2.5f, false);
}

void UDPSecretSubsystem::Reload()
{
	if (UDPMissionSubsystem* Missions = UDPMissionSubsystem::Get(this))
	{
		Missions->ShowCaught(FText::GetEmpty(), FText::GetEmpty());
	}
	UDPGameFlowLibrary::LoadQuickSave(this);
}
