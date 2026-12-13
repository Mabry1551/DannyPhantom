#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPSecretSubsystem.generated.h"

/**
 * Danny's secret. If anyone who does not know it sees him change into or out of his ghost form, the player is
 * "caught": a full-screen notice, then the last checkpoint is loaded.
 * Who knows: Sam and Tucker, and any actor given the tag "KnowsSecret" (add it in the level or from a story beat).
 * Off during cutscenes and dialogue, for a few seconds after a level loads, whenever the mission system itself
 * changes Danny, on mission steps marked "Secret Rule Off", and once the story flag TownTrustsPhantom is set.
 * Console: DP.SecretRule 0/1.
 */
UCLASS()
class DANNYPHANTOM_API UDPSecretSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPSecretSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** The story is about to change Danny's form itself: nobody is "caught" for the next few seconds. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Secret", meta = (WorldContext = "WorldContextObject"))
	static void AllowChange(const UObject* WorldContextObject, float Seconds = 3.f);

	/** Could this actor give the secret away (a person who does not know it)? */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Secret")
	static bool IsWitness(const AActor* Actor, const APawn* Player);

	/** A scripted moment decides he has been seen (e.g. caged Jack looking straight at Phantom): caught, whatever the usual rule says. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Secret", meta = (WorldContext = "WorldContextObject"))
	static void CatchNow(const UObject* WorldContextObject, const AActor* Who);

	/** 0 = nobody who matters can see Danny, 1 = someone can (as Fenton), 2 = someone can while he is a ghost. Updated 5 times a second. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Secret", meta = (WorldContext = "WorldContextObject"))
	static int32 GetWatchState(const UObject* WorldContextObject);

private:
	bool RuleIsOff(const APawn* Player) const;
	/** A person who can see Danny right now, or null. bNear reports whether any person was close at all. */
	AActor* FindWitness(const APawn* Player, bool& bNear) const;
	void Caught(APawn* Player, const AActor* Who);
	void Reload();

	float WorldAge = 0.f;
	float Window = 0.f;
	float Allowed = 0.f;
	int32 LastForm = -1;
	bool bCaught = false;
	bool bNearDuringWindow = false;
	int32 WatchState = 0;
	float WatchTimer = 0.f;
	FTimerHandle ReloadTimer;
};
