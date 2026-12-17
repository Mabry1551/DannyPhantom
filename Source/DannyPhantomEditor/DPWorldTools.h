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

	/** Makes a new Niagara system asset holding copies of these emitters (the engine's emitter templates, say). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static class UNiagaraSystem* CreateNiagaraSystem(const FString& PackagePath, const FString& Name, const TArray<class UNiagaraEmitter*>& Emitters);

	/** Every tunable number of a Niagara system's modules, one "emitter|name|type|value" line each. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetNiagaraRapidParameters(class UNiagaraSystem* System);

	/** Sets a module number by its full name (as GetNiagaraRapidParameters lists it); Values: 1 to 4 numbers. Returns how many places it was set. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 SetNiagaraRapidParameter(class UNiagaraSystem* System, const FString& Name, const TArray<float>& Values);

	/** Sets a property of one emitter (bLocalSpace, CalculateBoundsMode, FixedBounds...) from text. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool SetNiagaraEmitterProperty(class UNiagaraSystem* System, const FString& Emitter, const FString& Property, const FString& Value);

	/** Sets a property of every renderer of one emitter (Material, Alignment, FacingMode, SortMode...) from text. Returns how many were set. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 SetNiagaraRendererProperty(class UNiagaraSystem* System, const FString& Emitter, const FString& Property, const FString& Value);

	/** Sets a property of the system itself (bFixedBounds, FixedBounds, WarmupTime...) from text. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool SetNiagaraSystemProperty(class UNiagaraSystem* System, const FString& Property, const FString& Value);

	/** Recompiles a Niagara system after changes and marks it to save. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static void CompileNiagaraSystem(class UNiagaraSystem* System);

	/** The chosen actors of the open map as text (the same text the editor's Copy makes), to paste into another map. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static FString CopyActorsToText(const TArray<AActor*>& Actors);

	/** Pastes actors from CopyActorsToText into the open map, where they stood. Returns the new actors. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<AActor*> PasteActorsFromText(const FString& Text);

	/** The Level Blueprint of the map open in the editor. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static class UBlueprint* GetLevelBlueprint();
};
