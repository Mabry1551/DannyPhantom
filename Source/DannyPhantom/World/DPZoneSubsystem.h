#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/DPTypes.h"
#include "DPZoneSubsystem.generated.h"

class UBoxComponent;
class UPostProcessComponent;

/** How a zone looks and behaves right now, worked out from the story. */
UENUM(BlueprintType)
enum class EDPZoneLook : uint8
{
	/** Before the ghosts got loose. */
	Quiet,
	/** A ghost holds it: haze, roaming ghosts, fewer people, people flee Phantom. */
	Haunted,
	/** The mission that frees it is running. */
	Contested,
	/** Freed: no ghosts, more people, people here trust Phantom. */
	Freed
};

/**
 * One part of the open world. Place it, size the box, pick the zone. Everything about how the zone behaves can be
 * tuned here. Not streamed: zones are always loaded so the map and the rules work everywhere.
 */
UCLASS()
class DANNYPHANTOM_API ADPZoneArea : public AActor
{
	GENERATED_BODY()

public:
	ADPZoneArea();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	EDPZone Zone = EDPZone::Park;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone")
	TObjectPtr<UBoxComponent> Area;

	/** Ghosts that wander here while the zone is haunted (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Ghosts", meta = (ClampMin = "0"))
	int32 MaxRoamingGhosts = 2;

	/** Seconds before a beaten roaming ghost is replaced. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Ghosts", meta = (ClampMin = "5"))
	float RespawnSeconds = 60.f;

	/** Which ghost roams here (empty = the generic ghost). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Ghosts")
	TSubclassOf<APawn> GhostClass;

	/** No roaming ghosts while one of these missions is running (missions that use this space). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Ghosts")
	TArray<FName> QuietDuringMissions;

	/** Share of the usual townspeople while haunted, and once freed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|People", meta = (ClampMin = "0.1"))
	float PeopleWhenHaunted = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|People", meta = (ClampMin = "0.1"))
	float PeopleWhenFreed = 1.25f;

	bool Contains(const FVector& Point) const;

	TArray<TWeakObjectPtr<APawn>> Roamers;
	float NextSpawnTime = 0.f;
};

/**
 * The zones of town: works out each zone's state from the story (which missions are finished), shows it (a banner on
 * entering, a faint green haze while haunted), keeps a few roaming ghosts in haunted zones, and pays out once when a
 * zone is freed. Other code asks it whether people at a spot trust Phantom and how busy the streets should be.
 * Console: DP.Zones 0/1, DP.ZoneGhosts 0/1, DP.ZoneHaze 0/1.
 */
UCLASS()
class DANNYPHANTOM_API UDPZoneSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDPZoneSubsystem* Get(const UObject* WorldContextObject);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPZoneSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Zones")
	EDPZoneLook GetZoneLook(EDPZone Zone) const;

	static FText ZoneName(EDPZone Zone);
	static FText ZoneHolder(EDPZone Zone);
	static FName ZoneFreedBy(EDPZone Zone);
	static int32 ZoneReward(EDPZone Zone);
	static FText LookText(EDPZoneLook Look);
	static FLinearColor LookColour(EDPZoneLook Look);

	ADPZoneArea* AreaAt(const FVector& Point);
	const TArray<TWeakObjectPtr<ADPZoneArea>>& GetAreas();

	/** The zone's short name used in saves and story flags (e.g. "Park"); also its reputation area. */
	static FName ZoneKeyOf(EDPZone Zone);

	/** How many townspeople a street should have here, as a share of normal. */
	static float PeopleScaleAt(const UObject* WorldContextObject, const FVector& Point);

private:
	void RefreshAreas();
	void TickPayoff(float DeltaTime);
	void TickPlayerZone(APawn* Player);
	void TickHaze(float DeltaTime, APawn* Player);
	void TickRoaming(APawn* Player);
	bool SpawnSpotOk(const FVector& Spot, const APawn* Player) const;

	TArray<TWeakObjectPtr<ADPZoneArea>> Areas;
	bool bAreasRead = false;
	float SlowTimer = 0.f;
	float WorldAge = 0.f;
	float PayGap = 6.f;
	float CalloutOff = 0.f;
	TWeakObjectPtr<ADPZoneArea> PlayerArea;
	EDPZoneLook PlayerLook = EDPZoneLook::Quiet;

	UPROPERTY(Transient)
	TObjectPtr<AActor> HazeActor;

	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Haze;

	float HazeWeight = 0.f;
};
