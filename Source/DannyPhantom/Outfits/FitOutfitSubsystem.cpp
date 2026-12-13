#include "Outfits/FitOutfitSubsystem.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Outfits/FitOutfitData.h"

DEFINE_LOG_CATEGORY_STATIC(LogOutfits, Log, All);

namespace
{
	const FName PartTag(TEXT("FitPart"));

	// the material a (possibly dynamic) material was made from
	const UMaterialInterface* SourceOf(const UMaterialInterface* Material)
	{
		const UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Material);
		return Dynamic ? Dynamic->Parent.Get() : Material;
	}
}

UFitOutfitSubsystem* UFitOutfitSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UFitOutfitSubsystem>() : nullptr;
}

void UFitOutfitSubsystem::RegisterForm(const FFitFormInfo& Info)
{
	for (FFitFormInfo& F : Forms)
	{
		if (F.Form == Info.Form)
		{
			F = Info;
			return;
		}
	}
	Forms.Add(Info);
}

const FFitFormInfo* UFitOutfitSubsystem::FindForm(FName Form) const
{
	return Forms.FindByPredicate([Form](const FFitFormInfo& F) { return F.Form == Form; });
}

void UFitOutfitSubsystem::RefreshList()
{
	bListed = true;
	Outfits.Reset();
	FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	TArray<FAssetData> Found;
	Registry.Get().GetAssetsByClass(UFitOutfitData::StaticClass()->GetClassPathName(), Found, true);
	for (const FAssetData& Asset : Found)
	{
		if (UFitOutfitData* Outfit = Cast<UFitOutfitData>(Asset.GetAsset()))
		{
			Outfits.Add(Outfit);
		}
	}
	Outfits.Sort([](const UFitOutfitData& A, const UFitOutfitData& B)
	{
		return A.SortOrder != B.SortOrder ? A.SortOrder < B.SortOrder : A.DisplayName.ToString() < B.DisplayName.ToString();
	});
	UE_LOG(LogOutfits, Log, TEXT("Outfits found: %d"), Outfits.Num());
}

TArray<UFitOutfitData*> UFitOutfitSubsystem::GetOutfitsForForm(FName Form)
{
	if (!bListed) { RefreshList(); }
	TArray<UFitOutfitData*> Out;
	for (UFitOutfitData* Outfit : Outfits)
	{
		if (Outfit && (Outfit->Form == Form || Outfit->Form.IsNone()))
		{
			Out.Add(Outfit);
		}
	}
	return Out;
}

UFitOutfitData* UFitOutfitSubsystem::FindOutfit(FName OutfitId)
{
	if (!bListed) { RefreshList(); }
	for (UFitOutfitData* Outfit : Outfits)
	{
		if (Outfit && Outfit->ResolvedId() == OutfitId)
		{
			return Outfit;
		}
	}
	return nullptr;
}

bool UFitOutfitSubsystem::IsUnlocked(const UFitOutfitData* Outfit) const
{
	if (!Outfit)
	{
		return false;
	}
	if (Outfit->Unlock == EFitUnlock::Free || Outfit->bIsDefault || Outfit->UnlockFlag.IsNone())
	{
		return true;
	}
	return OnQueryFlag.IsBound() && OnQueryFlag.Execute(Outfit->UnlockFlag);
}

UFitOutfitData* UFitOutfitSubsystem::GetEquipped(FName Form)
{
	if (const FName* Chosen = Data.Equipped.Find(Form))
	{
		UFitOutfitData* Outfit = FindOutfit(*Chosen);
		if (Outfit && IsUnlocked(Outfit))
		{
			return Outfit;
		}
	}
	for (UFitOutfitData* Outfit : GetOutfitsForForm(Form))
	{
		if (Outfit->bIsDefault)
		{
			return Outfit;
		}
	}
	return nullptr;
}

bool UFitOutfitSubsystem::Equip(FName Form, FName OutfitId)
{
	UFitOutfitData* Outfit = FindOutfit(OutfitId);
	if (!Outfit || !IsUnlocked(Outfit) || !(Outfit->Form == Form || Outfit->Form.IsNone()))
	{
		return false;
	}
	Data.Equipped.Add(Form, OutfitId);
	UE_LOG(LogOutfits, Log, TEXT("Outfit for %s: %s"), *Form.ToString(), *OutfitId.ToString());
	OnEquippedChanged.Broadcast();
	return true;
}

void UFitOutfitSubsystem::SetData(const FFitSaveData& InData)
{
	Data = InData;
	OnEquippedChanged.Broadcast();
}

void UFitOutfitSubsystem::RemoveParts(USkeletalMeshComponent* Body)
{
	TArray<USceneComponent*> Children;
	Body->GetChildrenComponents(false, Children);
	for (USceneComponent* Child : Children)
	{
		if (Child && Child->ComponentHasTag(PartTag))
		{
			Child->DestroyComponent();
		}
	}
}

bool UFitOutfitSubsystem::IsWearing(const USkeletalMeshComponent* Body, const UFitOutfitData* Outfit, const FFitFormInfo* Form) const
{
	if (!Body || !Outfit)
	{
		return true;       // nothing to put on
	}
	const USkeletalMesh* Wanted = Outfit->WholeMesh.IsNull() ? (Form ? Form->BaseMesh.Get() : nullptr) : Outfit->WholeMesh.Get();
	if (Wanted && Body->GetSkeletalMeshAsset() != Wanted)
	{
		// only a mismatch if the wanted model could actually go on (same skeleton)
		const USkeletalMesh* Now = Body->GetSkeletalMeshAsset();
		if (!Now || Now->GetSkeleton() == Wanted->GetSkeleton())
		{
			return false;
		}
	}
	if (!Wanted && !Outfit->WholeMesh.IsNull())
	{
		return false;      // not loaded yet: it has never been applied
	}
	for (const FFitMaterialSlot& Slot : Outfit->Materials)
	{
		if (Slot.SlotIndex < 0 || Slot.SlotIndex >= Body->GetNumMaterials() || Slot.Material.IsNull())
		{
			continue;
		}
		if (SourceOf(Body->GetMaterial(Slot.SlotIndex)) != Slot.Material.Get())
		{
			return false;
		}
	}
	int32 PartsOn = 0;
	TArray<USceneComponent*> Children;
	Body->GetChildrenComponents(false, Children);
	const FName Marker(*FString::Printf(TEXT("FitOutfit_%s"), *Outfit->ResolvedId().ToString()));
	for (const USceneComponent* Child : Children)
	{
		if (Child && Child->ComponentHasTag(PartTag))
		{
			if (!Child->ComponentHasTag(Marker))
			{
				return false;      // parts from another outfit are still on
			}
			++PartsOn;
		}
	}
	int32 PartsWanted = 0;
	for (const FFitPart& Part : Outfit->Parts) { if (!Part.Mesh.IsNull()) { ++PartsWanted; } }
	return PartsOn == PartsWanted;
}

bool UFitOutfitSubsystem::ApplyTo(USkeletalMeshComponent* Body, const UFitOutfitData* Outfit, const FFitFormInfo* Form)
{
	if (!Body || !Outfit)
	{
		return false;
	}
	RemoveParts(Body);

	// the body model: the outfit's own, or back to the form's normal one
	USkeletalMesh* Wanted = Outfit->WholeMesh.IsNull() ? (Form ? Form->BaseMesh.LoadSynchronous() : nullptr) : Outfit->WholeMesh.LoadSynchronous();
	const USkeletalMesh* Now = Body->GetSkeletalMeshAsset();
	if (Wanted && Wanted != Now)
	{
		if (Now && Wanted->GetSkeleton() != Now->GetSkeleton())
		{
			UE_LOG(LogOutfits, Warning, TEXT("Outfit '%s': model %s does not use the body's skeleton (%s), so it was not put on."),
				*Outfit->ResolvedId().ToString(), *Wanted->GetName(), Now->GetSkeleton() ? *Now->GetSkeleton()->GetName() : TEXT("none"));
		}
		else
		{
			Body->SetSkeletalMeshAsset(Wanted);
		}
	}

	for (const FFitMaterialSlot& Slot : Outfit->Materials)
	{
		UMaterialInterface* Material = Slot.Material.LoadSynchronous();
		if (!Material || Slot.SlotIndex < 0 || Slot.SlotIndex >= Body->GetNumMaterials())
		{
			continue;
		}
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, Body);
		Body->SetMaterial(Slot.SlotIndex, Dynamic);
		OnMaterialApplied.Broadcast(Body, Slot.SlotIndex, Dynamic);
	}

	const FName Marker(*FString::Printf(TEXT("FitOutfit_%s"), *Outfit->ResolvedId().ToString()));
	for (const FFitPart& Part : Outfit->Parts)
	{
		USkeletalMesh* Mesh = Part.Mesh.LoadSynchronous();
		if (!Mesh)
		{
			continue;
		}
		const USkeletalMesh* BodyMesh = Body->GetSkeletalMeshAsset();
		if (BodyMesh && Mesh->GetSkeleton() != BodyMesh->GetSkeleton())
		{
			UE_LOG(LogOutfits, Warning, TEXT("Outfit '%s': part %s (%s) does not use the body's skeleton, so it was left off."),
				*Outfit->ResolvedId().ToString(), *Part.Slot.ToString(), *Mesh->GetName());
			continue;
		}
		USkeletalMeshComponent* Piece = NewObject<USkeletalMeshComponent>(Body->GetOwner());
		Piece->ComponentTags.Add(PartTag);
		Piece->ComponentTags.Add(Marker);
		Piece->SetupAttachment(Body);
		Piece->SetSkeletalMeshAsset(Mesh);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(Body->CastShadow);
		for (int32 i = 0; i < Part.Materials.Num(); ++i)
		{
			if (UMaterialInterface* Material = Part.Materials[i].LoadSynchronous()) { Piece->SetMaterial(i, Material); }
		}
		Piece->RegisterComponent();
		Piece->SetLeaderPoseComponent(Body);      // it moves with the body's bones
	}
	return true;
}
