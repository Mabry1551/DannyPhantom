#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/DPTypes.h"
#include "DPProgressSaveGame.generated.h"

/** Save file for game progress. Kept in its own slot, next to the existing BP_SaveGame. */
UCLASS()
class DANNYPHANTOM_API UDPProgressSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 Version = 1;

	UPROPERTY(SaveGame)
	FDPProgressData Progress;
};
