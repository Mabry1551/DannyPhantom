#include "Outfits/Game/DPOutfitGlue.h"

#include "Components/SkeletalMeshComponent.h"
#include "Core/DPProgressSubsystem.h"
#include "DannyPhantom.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Outfits/FitOutfitData.h"
#include "Outfits/FitOutfitSubsystem.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarDPOutfits(TEXT("DP.Outfits"), 1, TEXT("1: the chosen outfit is kept on the player. 0: outfits are left alone (whatever is on stays on)."));

namespace
{
	const FName HumanForm(TEXT("Human"));
	const FName GhostForm(TEXT("Ghost"));

	bool IsGhost(const APawn* Player)
	{
		const FBoolProperty* P = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("GoneGhost?")) : nullptr;
		return P && P->GetPropertyValue_InContainer(Player);
	}
}

void UDPOutfitGlue::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	if (!Outfits)
	{
		return;
	}
	FFitFormInfo Human;
	Human.Form = HumanForm;
	Human.Label = NSLOCTEXT("DP", "FormHuman", "Danny");
	Human.BaseMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/danny/DannyFenton/DannyFenton1.DannyFenton1")));
	Human.PreviewAnimation = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(TEXT("/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle.Breathing_Idle")));
	Outfits->RegisterForm(Human);
	FFitFormInfo Ghost;
	Ghost.Form = GhostForm;
	Ghost.Label = NSLOCTEXT("DP", "FormGhost", "Phantom");
	Ghost.BaseMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/danny/DannyPhantom/DannyPhantom.DannyPhantom")));
	Ghost.PreviewAnimation = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(TEXT("/Game/Characters/danny/DannyPhantom/Animations/Idle.Idle")));
	Outfits->RegisterForm(Ghost);

	Outfits->OnQueryFlag.BindUObject(this, &UDPOutfitGlue::HasFlag);
	MaterialHandle = Outfits->OnMaterialApplied.AddUObject(this, &UDPOutfitGlue::HandleMaterial);
}

void UDPOutfitGlue::Deinitialize()
{
	if (UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this))
	{
		Outfits->OnMaterialApplied.Remove(MaterialHandle);
	}
	Super::Deinitialize();
}

bool UDPOutfitGlue::HasFlag(FName Flag) const
{
	const UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this);
	if (!Progress)
	{
		return false;
	}
	const FString Name = Flag.ToString();
	FString Rest;
	if (Name.Split(TEXT("Mission:"), nullptr, &Rest))
	{
		return Progress->GetProgress().CompletedMissions.Contains(FName(*Rest));
	}
	if (Name.Split(TEXT("Tokens:"), nullptr, &Rest))
	{
		return Progress->GetProgress().CollectedUpgradePoints.Num() >= FCString::Atoi(*Rest);
	}
	return Progress->HasStoryFlag(Flag);
}

// The player Blueprint keeps its own handle on the body's first material: the ghost form fades it for invisibility
// ("FirstInvisMAT"), the human form keeps one too ("IntangibleMAT"). Point those at the outfit's material so the
// powers go on working on what is actually being worn.
void UDPOutfitGlue::HandleMaterial(USkeletalMeshComponent* Body, int32 Slot, UMaterialInstanceDynamic* Material)
{
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || Body != Player->GetMesh() || Slot != 0 || !Material)
	{
		return;
	}
	const TCHAR* Variable = IsGhost(Player) ? TEXT("FirstInvisMAT") : TEXT("IntangibleMAT");
	if (const FObjectProperty* P = FindFProperty<FObjectProperty>(Player->GetClass(), Variable))
	{
		if (Material->IsA(P->PropertyClass))
		{
			P->SetObjectPropertyValue_InContainer(Player, Material);
		}
	}
}

void UDPOutfitGlue::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (CVarDPOutfits.GetValueOnGameThread() == 0)
	{
		return;
	}
	UFitOutfitSubsystem* Outfits = UFitOutfitSubsystem::Get(this);
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (!Outfits || !Body || !Body->GetSkeletalMeshAsset())
	{
		Settle = 0.f;
		return;
	}
	const FName FormName = IsGhost(Player) ? GhostForm : HumanForm;
	const FFitFormInfo* Form = Outfits->FindForm(FormName);
	const UFitOutfitData* Outfit = Outfits->GetEquipped(FormName);
	if (!Form || !Outfit)
	{
		return;
	}
	// in the middle of a transformation the flag and the body can disagree for a moment: wait until they match
	const USkeletalMesh* Base = Form->BaseMesh.Get();
	if (Base && Body->GetSkeletalMeshAsset()->GetSkeleton() != Base->GetSkeleton())
	{
		Settle = 0.f;
		return;
	}
	if (Outfits->IsWearing(Body, Outfit, Form))
	{
		Settle = 0.f;
		return;
	}
	if (FailedOutfit.Get() == Outfit && FailedMesh.Get() == Body->GetSkeletalMeshAsset())
	{
		return;       // already tried on this body and it did not take; do not try every frame
	}
	Settle += DeltaTime;
	if (Settle < 0.1f)
	{
		return;       // let the Blueprint finish its own change first
	}
	Settle = 0.f;
	Outfits->ApplyTo(Body, Outfit, Form);
	if (Outfits->IsWearing(Body, Outfit, Form))
	{
		FailedOutfit = nullptr;
		UE_LOG(LogDannyPhantom, Log, TEXT("Outfit on (%s): %s"), *FormName.ToString(), *Outfit->ResolvedId().ToString());
	}
	else
	{
		FailedOutfit = Outfit;
		FailedMesh = Body->GetSkeletalMeshAsset();
		UE_LOG(LogDannyPhantom, Warning, TEXT("Outfit %s could not be put on the %s body"), *Outfit->ResolvedId().ToString(), *FormName.ToString());
	}
}
