#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DPBlueprintGraphTools.generated.h"

class UBlueprint;

/** Editor-only helpers that let scripts read and edit Blueprint graphs as copy/paste text. */
UCLASS()
class DANNYPHANTOMEDITOR_API UDPBlueprintGraphTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Names of every event graph, function and macro graph in the Blueprint. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetGraphNames(UBlueprint* Blueprint);

	/** All nodes of one graph as copy/paste text (empty if the graph is not found). */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static FString ExportGraphText(UBlueprint* Blueprint, const FString& GraphName);

	/** Writes every graph to one text file, each section headed "===== GRAPH <name> =====". */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool ExportAllGraphsToFile(UBlueprint* Blueprint, const FString& FilePath);

	/** Pastes copy/paste text into a graph (as Ctrl+V would), then compiles. Returns the number of nodes added. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 ImportNodesIntoGraph(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeText);

	/**
	 * Puts a power check right after a custom event: Event -> Branch(Can Use Power By Name) -> what the event did before.
	 * Returns 1 if a check was added, 0 if the event was not found, has nothing connected, or is already checked.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 GateCustomEventWithPower(UBlueprint* Blueprint, const FString& EventName, const FString& PowerListName);

	/**
	 * For every "Switch on <EnumName>" node, puts a power check on each connected case (except Default),
	 * using that case's display name as the power. Returns the number of checks added.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 GateEnumSwitchCases(UBlueprint* Blueprint, const FString& EnumName = TEXT("PowerList"));

	/**
	 * Makes the Blueprint implement a Blueprint interface (e.g. /Game/Powers/BPIDamageInteraction) and adds the
	 * interface event EventName, wired to call FunctionName on self. Returns true if wired (or already wired).
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool WireInterfaceEventToFunction(UBlueprint* Blueprint, const FString& InterfaceAssetPath, const FString& EventName, const FString& FunctionName);

	/** Title of each named node in a graph, "<name>: <title>" (or "<name>: NOT FOUND"). For checking before removing. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> DescribeNodes(UBlueprint* Blueprint, const FString& GraphName, const TArray<FString>& NodeNames);

	/**
	 * Removes the named nodes from a graph. For nodes listed in BypassNodeNames, whatever ran into the node is first
	 * wired straight to what ran after it ("then"), so the rest of the chain keeps running. Returns the number removed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 RemoveGraphNodes(UBlueprint* Blueprint, const FString& GraphName, const TArray<FString>& NodeNames, const TArray<FString>& BypassNodeNames);

	/** Removes whole function graphs by name. Returns the number removed. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 RemoveFunctionGraphs(UBlueprint* Blueprint, const TArray<FString>& FunctionNames);

	/** Removes member variables by name (and any of their nodes left in this Blueprint). Returns the number removed. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static int32 RemoveMemberVariables(UBlueprint* Blueprint, const TArray<FString>& VariableNames);

	/** Shows or hides (collapses) a widget in a Widget Blueprint's designer tree. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool SetDesignerWidgetVisible(UBlueprint* WidgetBlueprint, const FString& WidgetName, bool bVisible);

	/** Compiles and returns "OK" or the error and warning lines. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static FString CompileWithReport(UBlueprint* Blueprint);

	/** Compiles the Blueprint; returns false if it has errors. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool CompileBlueprint(UBlueprint* Blueprint);

	/**
	 * Points an existing function-call node at a different function, keeping its execution wires.
	 * Its old inputs are cleared first. Compiles afterwards. False if the node or function is not found.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool ReplaceFunctionCall(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, UClass* FunctionOwner, FName FunctionName);

	/**
	 * Like Replace Function Call, but whatever was wired into the old node's Target pin is wired into the new
	 * function's input named TargetParam (so "Widget -> Set Visibility" can become "Show Widget If Valid (Widget)").
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool ReplaceFunctionCallKeepTarget(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, UClass* FunctionOwner, FName FunctionName, FName TargetParam);

	/** Every text block in a widget Blueprint's designer, one "name|text" line each. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetDesignerTexts(UBlueprint* WidgetBlueprint);

	/** Every widget in a Widget Blueprint's designer, as "Name (Class)". */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetDesignerWidgetNames(UBlueprint* WidgetBlueprint);

	/** Where each widget sits when its parent is a canvas: anchors, offsets, alignment. One line per widget. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static TArray<FString> GetDesignerLayout(UBlueprint* WidgetBlueprint);

	/**
	 * Adds a call to a static function straight after an event (e.g. "Construct") in a Blueprint's graph, before
	 * whatever the event already did. If SelfPinName is given, the Blueprint itself is passed into that input.
	 * Does nothing if the event already calls that function first. Compiles afterwards.
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool InsertCallAfterEvent(UBlueprint* Blueprint, const FString& GraphName, FName EventName, UClass* FunctionOwner, FName FunctionName, FName SelfPinName);

	/** Changes the typed-in value of one input pin on one node (e.g. a number in a multiply). Returns the old value, or "" if not found. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool ConnectPins(UBlueprint* Blueprint, const FString& GraphName, const FString& FromNode, FName FromPin, const FString& ToNode, FName ToPin);

	/** Removes one wire: FromNode's output pin to ToNode's input pin. True if it was there. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static bool DisconnectPins(UBlueprint* Blueprint, const FString& GraphName, const FString& FromNode, FName FromPin, const FString& ToNode, FName ToPin);

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static FString SetPinDefault(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, FName PinName, const FString& NewValue);

	/**
	 * Replaces one call or interface-message node with a NEW call to a static function: the wires into and out of it are
	 * moved across, and whatever the old node was aimed at is wired to TargetParam. Returns the new node's name, or "".
	 */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Editor")
	static FString SwapCallForStatic(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, UClass* FunctionOwner, FName FunctionName, FName TargetParam);
};
