#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPMapDiscoverySubsystem.generated.h"

/** One named place on the town map (from Content/Data/TownMap.json). */
struct FDPMapPlace
{
	FString Name;
	FString Kind;
	FVector At = FVector::ZeroVector;
	/** "always", "visit" (Danny comes near it in town) or "map:<MapName>" (Danny goes inside). */
	FString Unlock;
};

/**
 * Which places Danny has found. A place's name only shows on the town map once it is unlocked: by walking near it,
 * by going inside it (houses), or with God Mode. Kept as story flags (MapPlace_<name>), so it is saved with the story.
 */
UCLASS()
class DANNYPHANTOM_API UDPMapDiscoverySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** The places in TownMap.json (read once). */
	static const TArray<FDPMapPlace>& GetPlaces();

	static bool IsUnlocked(const UObject* WorldContextObject, const FDPMapPlace& Place);
	static FName FlagFor(const FDPMapPlace& Place);

private:
	void CheckNearby();
	FTimerHandle CheckTimer;
};
