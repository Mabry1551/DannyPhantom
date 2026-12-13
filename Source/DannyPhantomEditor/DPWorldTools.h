#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DPWorldTools.generated.h"

/** Editor-only helpers that let scripts read parts of a level that Python cannot reach. */
UCLASS()
class DANNYPHANTOMEDITOR_API UDPWorldTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Every loaded landscape spline segment (the roads) in the editor world, one line each:
	 * "startControlPoint|endControlPoint|halfWidth|x,y,z;x,y,z;..." with world-space points along the middle of the road.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetLandscapeSplineSegments();

	/** The user parameters of a Niagara system, one "name|type" line each. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetNiagaraUserParameters(class UNiagaraSystem* System);

	/** Sets every colour-type user parameter of a Niagara system. Returns how many were set. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 SetNiagaraUserColours(class UNiagaraSystem* System, FLinearColor Colour);

	/** Sets the material on every sprite and ribbon renderer of a Niagara system, recompiles it and marks it to save. Returns how many were set. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 SetNiagaraRendererMaterial(class UNiagaraSystem* System, class UMaterialInterface* Material);

	/** The Level Blueprint of the map open in the editor. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static class UBlueprint* GetLevelBlueprint();
};
