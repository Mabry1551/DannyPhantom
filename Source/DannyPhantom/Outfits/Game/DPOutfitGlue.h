#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPOutfitGlue.generated.h"

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

/**
 * The game-specific half of outfits. It tells the generic outfit system about this game's two forms (Human = Danny
 * Fenton, Ghost = Danny Phantom), answers what an unlock flag means, and keeps the right outfit on the player:
 * the player Blueprint swaps the body model and its first material every time Danny changes form (SetFenton /
 * SetPhantom), so this watches the body and puts the outfit back a moment after each change.
 *
 * Unlock flag names understood here:
 *   Mission:M8     that mission has been finished
 *   Tokens:3       at least that many hidden tokens have been found
 *   anything else  a story flag (shop items set these, e.g. Outfit_BeachShirt)
 * Console: DP.Outfits 0/1.
 */
UCLASS()
class DANNYPHANTOM_API UDPOutfitGlue : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPOutfitGlue, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

private:
	bool HasFlag(FName Flag) const;
	void HandleMaterial(USkeletalMeshComponent* Body, int32 Slot, UMaterialInstanceDynamic* Material);

	FDelegateHandle MaterialHandle;
	float Settle = 0.f;
	TWeakObjectPtr<const UObject> FailedOutfit;
	TWeakObjectPtr<const UObject> FailedMesh;
};
