#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "DPTownClock.generated.h"

/**
 * The town's time of day, for people's routines (teachers leave school at five, and so on). A day runs from 7:00 to
 * 20:00 and then the next day starts at 7:00; one game minute passes every real second (DP.ClockSpeed). The clock
 * stops while the game is paused. During a mission's night steps it is night (21:00 on), and the next morning comes
 * after. Console: DP.Clock 16.9 (set the hour), DP.ClockSpeed 1 (game minutes per real second).
 */
UCLASS()
class DANNYPHANTOM_API UDPTownClockSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPTownClockSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickable() const override { return !IsTemplate(); }
	virtual bool IsTickableWhenPaused() const override { return false; }
	virtual UWorld* GetTickableGameObjectWorld() const override;

	static UDPTownClockSubsystem* Get(const UObject* WorldContextObject);

	/** Hour of the day, 0 to 24 (16.5 = half past four in the afternoon). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Clock", meta = (WorldContext = "WorldContextObject"))
	static float GetHour(const UObject* WorldContextObject);

	/** The time as people say it, e.g. "4:52 PM". */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Clock", meta = (WorldContext = "WorldContextObject"))
	static FText GetTimeText(const UObject* WorldContextObject);

	/** Jump to this hour (people's routines catch up). */
	void SetHour(float NewHour);

	double Hours = 7.5;
	int32 Day = 1;
	/** Goes up by one each time the clock jumps (a new day, night falling, the console), so routines know to catch up. */
	int32 JumpCount = 0;
};
