#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DPBuildInfoLibrary.generated.h"

/** Small helper that proves the C++ module is compiled and loaded. */
UCLASS()
class DANNYPHANTOM_API UDPBuildInfoLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Returns a short string describing the C++ module build. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Debug")
	static FString GetDannyPhantomBuildInfo();
};
