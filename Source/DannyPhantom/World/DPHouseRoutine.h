#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPHouseRoutine.generated.h"

/** One person in the house and the places they go during the day. */
USTRUCT(BlueprintType)
struct FDPRoutineMember
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	TObjectPtr<AActor> Who;

	/** The spots they walk between (any actors: target points work well). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	TArray<TObjectPtr<AActor>> Spots;

	/** Things that move with them, keeping their place beside them (their talk points). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	TArray<TObjectPtr<AActor>> Followers;

	/** Missions during which the story has them out of the house. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	TArray<FName> AwayMissions;

	/** Missions during whose night steps they are out of the house (e.g. Dad at the stakeout). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	TArray<FName> AwayAtNightInMissions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FVector2D StaySeconds = FVector2D(25.f, 55.f);
};

/**
 * The family's day at home: each member walks from spot to spot and lingers there, and is always somewhere in the
 * house unless the story has them away. A mission placement that moves someone wins while its mission runs; people
 * who ran from the ghost boy are left alone until they come back. Their talk points move with them.
 */
UCLASS()
class DANNYPHANTOM_API ADPHouseRoutine : public AActor
{
	GENERATED_BODY()

public:
	ADPHouseRoutine();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	TArray<FDPRoutineMember> Members;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	float WalkSpeed = 160.f;

protected:
	virtual void BeginPlay() override;

private:
	struct FState
	{
		int32 Spot = -1;
		float Wait = 0.f;
		float Walking = 0.f;
		bool bWalking = false;
		TArray<FVector> Offsets;
	};
	TArray<FState> States;
	bool IsAway(const FDPRoutineMember& M) const;
	bool IsPlacedByMission(const AActor* Who) const;
	void SendTo(int32 Index, int32 Spot);
};
