#pragma once

#include "CoreMinimal.h"
#include "Economy/EcoTypes.h"
#include "Outfits/FitTypes.h"
#include "Reputation/RepTypes.h"
#include "DPTypes.generated.h"

/** Every power Danny can have. Base powers are upgraded at Fenton Works; zone powers at their zone's station. */
UENUM(BlueprintType)
enum class EDPPower : uint8
{
	None,
	GoingGhost,
	Flight,
	FingerZap,
	Intangibility,
	Invisibility,
	Thermos,
	EctoBall,
	EctoShield,
	EctoBeam,
	EctoTeleport,
	IceBeam,
	IceSpikes,
	GhostlyWail,
	Overshadow          // unlocked right after Ice Spikes
};

UENUM(BlueprintType)
enum class EDPCompanion : uint8
{
	None,
	Sam,
	Tucker,
	Jazz
};

/** The five zones of the open world, in liberation order. */
UENUM(BlueprintType)
enum class EDPZone : uint8
{
	SchoolArea,
	NastyBurgerArea,
	Subdivision,
	SamsHouseArea,
	Beach,
	// added later; new ones go at the end so old saves keep their meaning
	Park,
	FentonWorksArea,
	EastSide
};

UENUM(BlueprintType)
enum class EDPZoneState : uint8
{
	/** Not open to the player yet. */
	Locked,
	/** Ghosts patrol and respawn. */
	Infested,
	/** The story has unlocked this zone's liberation mission; ghosts still respawn. */
	LiberationAvailable,
	/** Cleared for good: no ghosts, upgrade station active. */
	Peaceful
};

UENUM(BlueprintType)
enum class EDPModifier : uint8
{
	BigHeads,
	PlayAsEvilDanny,
	PlayAsPlasmius,
	TinyDanny,
	LowGravity,
	FentonToast,
	EmberRadio,
	DiscoGhosts,
	InfinitePower
};

/** Everything about the player's progress that is saved with the game. */
USTRUCT(BlueprintType)
struct FDPProgressData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<EDPPower> UnlockedPowers;

	/** Upgrade level per unlocked power. A power starts at level 1 when unlocked. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TMap<EDPPower, int32> PowerLevels;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<EDPCompanion> UnlockedCompanions;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	EDPCompanion ActiveCompanion = EDPCompanion::None;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TMap<EDPZone, EDPZoneState> ZoneStates;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<FName> CompletedMissions;

	/** The mission that was under way at the last quicksave, and the step it was on (-1 = none). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	FSoftObjectPath CheckpointMission;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	int32 CheckpointObjective = -1;

	/** The power in the attack slot, by the power list's own numbering (0 = ecto orb ...); -1 before any pick. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	int32 OffensivePowerSlot = -1;

	/** The power in the defence slot: 8 invisibility, 9 intangibility, 10 shield. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	int32 DefensivePowerSlot = 10;

	/** Where each drivable car was last left, by the car's own name. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TMap<FName, FTransform> VehicleSpots;

	/** Free-form story flags, e.g. "GameComplete", "JazzKnows". */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<FName> StoryFlags;

	/** IDs of homework pages already picked up (each page can be picked up once). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<FName> CollectedHomework;

	/** Homework pages not yet spent at Mr. Lancer's shop. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	int32 HomeworkBalance = 0;

	/** IDs of hidden upgrade-point spots already found (each can be found once). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<FName> CollectedUpgradePoints;

	/** Upgrade points not yet spent at an upgrade station. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	int32 UpgradePoints = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<EDPModifier> OwnedModifiers;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	TSet<EDPModifier> EnabledModifiers;

	/** Money, money pickups found and shop purchases (owned by the wallet subsystem; copied here when saving). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	FEcoWalletData Wallet;

	/** The outfit worn in each form (owned by the outfit subsystem; copied here when saving). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	FFitSaveData Outfits;

	/** What the town, each zone and each person feel about Phantom (owned by the reputation subsystem; copied here when saving). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progress")
	FRepSaveData Reputation;
};
