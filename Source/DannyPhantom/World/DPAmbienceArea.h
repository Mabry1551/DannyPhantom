#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPAmbienceArea.generated.h"

class UBoxComponent;

/**
 * A box with its own background sound. While the player is inside, the loop named Sound Name (a sound asset in
 * /Game/Audio/Ambience, e.g. Amb_Lab) replaces the map's own loop. Can also switch the music off while inside
 * (for places with their own music, like a concert).
 */
UCLASS()
class DANNYPHANTOM_API ADPAmbienceArea : public AActor
{
	GENERATED_BODY()

public:
	ADPAmbienceArea();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ambience")
	TObjectPtr<UBoxComponent> Box;

	/** Name of a sound asset in /Game/Audio/Ambience. Empty = keep the map's loop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambience")
	FString SoundName;

	/** No background music while the player is in here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambience")
	bool bMuteMusic = false;

	/** If not empty, this area only counts while one of these missions is running. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambience")
	TArray<FName> OnlyDuringMissions;

	/** When areas overlap, the higher number wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambience")
	int32 Priority = 0;

	bool Contains(const FVector& Point) const;
	bool IsActiveFor(FName MissionId) const { return OnlyDuringMissions.Num() == 0 || OnlyDuringMissions.Contains(MissionId); }
};
