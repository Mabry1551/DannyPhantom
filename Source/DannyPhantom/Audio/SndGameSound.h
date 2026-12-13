#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SndGameSound.generated.h"

/**
 * One call for every small game sound. A sound is found by name: <Folder>/<Prefix><Name>, by default
 * /Game/Audio/SFX/Game/SFX_<Name>. Replacing a sound = importing a new file with the same name over it.
 * A missing sound is skipped quietly. Folder and prefix can be changed in DefaultGame.ini, section [GameSounds].
 */
UCLASS()
class DANNYPHANTOM_API UGameSoundLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Plays the named sound: at Location if bAtLocation, otherwise flat (menus, HUD). Menu sounds still play while paused. */
	UFUNCTION(BlueprintCallable, Category = "Game Sounds", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Location,bAtLocation"))
	static void PlayGameSound(const UObject* WorldContextObject, FName Name, FVector Location = FVector::ZeroVector, bool bAtLocation = false);
};
