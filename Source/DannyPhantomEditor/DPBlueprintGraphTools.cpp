#include "DPBlueprintGraphTools.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraphUtilities.h"
#include "Engine/Blueprint.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Core/DPPowerLibrary.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_SwitchEnum.h"
#include "K2Node_Event.h"
#include "K2Node_Self.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Components/TextBlock.h"

namespace
{
	void CollectGraphs(UBlueprint* Blueprint, TArray<UEdGraph*>& Out)
	{
		if (!Blueprint)
		{
			return;
		}
		Out.Append(Blueprint->UbergraphPages);
		Out.Append(Blueprint->FunctionGraphs);
		Out.Append(Blueprint->MacroGraphs);
	}

	const TCHAR* GateTag = TEXT("DP power gate: ");

	bool IsAlreadyGated(const UEdGraphPin* OutExec)
	{
		if (OutExec->LinkedTo.Num() != 1)
		{
			return false;
		}
		const UEdGraphNode* Next = OutExec->LinkedTo[0]->GetOwningNode();
		return Cast<UK2Node_IfThenElse>(Next) && Next->NodeComment.StartsWith(GateTag);
	}

	/** Creates Branch(CanUsePowerByName(PowerName)) and splices it into OutExec's links. */
	void SpliceGate(UEdGraph* Graph, UEdGraphPin* OutExec, const FString& PowerName, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_CallFunction> CallCreator(*Graph);
		UK2Node_CallFunction* Call = CallCreator.CreateNode();
		Call->SetFromFunction(UDPPowerLibrary::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UDPPowerLibrary, CanUsePowerByName)));
		Call->NodePosX = X;
		Call->NodePosY = Y + 110;
		CallCreator.Finalize();
		if (UEdGraphPin* NamePin = Call->FindPin(TEXT("PowerListName")))
		{
			GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*NamePin, PowerName);
		}

		FGraphNodeCreator<UK2Node_IfThenElse> BranchCreator(*Graph);
		UK2Node_IfThenElse* Branch = BranchCreator.CreateNode();
		Branch->NodePosX = X;
		Branch->NodePosY = Y;
		Branch->NodeComment = FString(GateTag) + PowerName;
		BranchCreator.Finalize();

		Call->GetReturnValuePin()->MakeLinkTo(Branch->GetConditionPin());
		TArray<UEdGraphPin*> Targets = OutExec->LinkedTo;
		OutExec->BreakAllPinLinks();
		OutExec->MakeLinkTo(Branch->GetExecPin());
		for (UEdGraphPin* Target : Targets)
		{
			Branch->GetThenPin()->MakeLinkTo(Target);
		}
	}

	UEdGraph* FindGraph(UBlueprint* Blueprint, const FString& GraphName)
	{
		TArray<UEdGraph*> Graphs;
		CollectGraphs(Blueprint, Graphs);
		for (UEdGraph* Graph : Graphs)
		{
			if (Graph && Graph->GetName() == GraphName)
			{
				return Graph;
			}
		}
		return nullptr;
	}
}

TArray<FString> UDPBlueprintGraphTools::GetGraphNames(UBlueprint* Blueprint)
{
	TArray<UEdGraph*> Graphs;
	CollectGraphs(Blueprint, Graphs);
	TArray<FString> Names;
	for (UEdGraph* Graph : Graphs)
	{
		if (Graph)
		{
			Names.Add(Graph->GetName());
		}
	}
	return Names;
}

FString UDPBlueprintGraphTools::ExportGraphText(UBlueprint* Blueprint, const FString& GraphName)
{
	UEdGraph* Graph = FindGraph(Blueprint, GraphName);
	if (!Graph)
	{
		return FString();
	}
	TSet<UObject*> Nodes;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node)
		{
			Nodes.Add(Node);
		}
	}
	FString Text;
	FEdGraphUtilities::ExportNodesToText(Nodes, Text);
	return Text;
}

bool UDPBlueprintGraphTools::ExportAllGraphsToFile(UBlueprint* Blueprint, const FString& FilePath)
{
	FString All;
	for (const FString& Name : GetGraphNames(Blueprint))
	{
		All += FString::Printf(TEXT("===== GRAPH %s =====\n"), *Name);
		All += ExportGraphText(Blueprint, Name);
		All += TEXT("\n");
	}
	return FFileHelper::SaveStringToFile(All, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

int32 UDPBlueprintGraphTools::ImportNodesIntoGraph(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeText)
{
	UEdGraph* Graph = FindGraph(Blueprint, GraphName);
	if (!Graph || NodeText.IsEmpty())
	{
		return 0;
	}
	Graph->Modify();
	TSet<UEdGraphNode*> Imported;
	FEdGraphUtilities::ImportNodesFromText(Graph, NodeText, Imported);
	for (UEdGraphNode* Node : Imported)
	{
		if (Node)
		{
			Node->CreateNewGuid();
			Node->PostPasteNode();
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	CompileBlueprint(Blueprint);
	return Imported.Num();
}

int32 UDPBlueprintGraphTools::GateCustomEventWithPower(UBlueprint* Blueprint, const FString& EventName, const FString& PowerListName)
{
	TArray<UEdGraph*> Graphs;
	CollectGraphs(Blueprint, Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UK2Node_CustomEvent* Event = Cast<UK2Node_CustomEvent>(Node);
			if (!Event || Event->CustomFunctionName.ToString() != EventName)
			{
				continue;
			}
			UEdGraphPin* Then = Event->FindPin(UEdGraphSchema_K2::PN_Then);
			if (!Then || Then->LinkedTo.Num() == 0 || IsAlreadyGated(Then))
			{
				return 0;
			}
			Graph->Modify();
			SpliceGate(Graph, Then, PowerListName, Event->NodePosX + 260, Event->NodePosY);
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
			return 1;
		}
	}
	return 0;
}

int32 UDPBlueprintGraphTools::GateEnumSwitchCases(UBlueprint* Blueprint, const FString& EnumName)
{
	int32 Added = 0;
	TArray<UEdGraph*> Graphs;
	CollectGraphs(Blueprint, Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		TArray<UK2Node_SwitchEnum*> Switches;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UK2Node_SwitchEnum* Switch = Cast<UK2Node_SwitchEnum>(Node);
			if (Switch && Switch->Enum && Switch->Enum->GetName() == EnumName)
			{
				Switches.Add(Switch);
			}
		}
		for (UK2Node_SwitchEnum* Switch : Switches)
		{
			int32 Row = 0;
			for (int32 i = 0; i < Switch->EnumEntries.Num(); ++i)
			{
				UEdGraphPin* CasePin = Switch->FindPin(Switch->EnumEntries[i]);
				const int32 EnumIndex = Switch->Enum->GetIndexByName(FName(*(Switch->Enum->GetName() + TEXT("::") + Switch->EnumEntries[i].ToString())));
				const FString Display = EnumIndex != INDEX_NONE ? Switch->Enum->GetDisplayNameTextByIndex(EnumIndex).ToString()
					: (Switch->EnumFriendlyNames.IsValidIndex(i) ? Switch->EnumFriendlyNames[i].ToString() : FString());
				if (!CasePin || CasePin->LinkedTo.Num() == 0 || Display.IsEmpty() || Display == TEXT("Default") || IsAlreadyGated(CasePin))
				{
					continue;
				}
				Graph->Modify();
				SpliceGate(Graph, CasePin, Display, Switch->NodePosX + 320, Switch->NodePosY + Row * 220);
				++Row;
				++Added;
			}
		}
	}
	if (Added > 0)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	}
	return Added;
}

bool UDPBlueprintGraphTools::WireInterfaceEventToFunction(UBlueprint* Blueprint, const FString& InterfaceAssetPath, const FString& EventName, const FString& FunctionName)
{
	if (!Blueprint)
	{
		return false;
	}
	FString ClassPath = InterfaceAssetPath;
	if (!ClassPath.EndsWith(TEXT("_C")))
	{
		ClassPath = InterfaceAssetPath + TEXT(".") + FPackageName::GetShortName(InterfaceAssetPath) + TEXT("_C");
	}
	UClass* Interface = LoadObject<UClass>(nullptr, *ClassPath);
	UFunction* EventFunc = Interface ? Interface->FindFunctionByName(FName(*EventName)) : nullptr;
	UFunction* Target = Blueprint->ParentClass ? Blueprint->ParentClass->FindFunctionByName(FName(*FunctionName)) : nullptr;
	if (!Interface || !EventFunc || !Target)
	{
		UE_LOG(LogTemp, Warning, TEXT("WireInterfaceEventToFunction: interface %s, event %s, function %s not all found"),
			Interface ? TEXT("ok") : TEXT("missing"), EventFunc ? TEXT("ok") : TEXT("missing"), Target ? TEXT("ok") : TEXT("missing"));
		return false;
	}
	bool bImplements = false;
	for (const FBPInterfaceDescription& Desc : Blueprint->ImplementedInterfaces)
	{
		bImplements |= Desc.Interface == Interface;
	}
	if (!bImplements)
	{
		FBlueprintEditorUtils::ImplementNewInterface(Blueprint, Interface->GetClassPathName());
	}
	UEdGraph* EventGraph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
	if (!EventGraph)
	{
		return false;
	}
	for (UEdGraphNode* Node : EventGraph->Nodes)
	{
		const UK2Node_Event* Existing = Cast<UK2Node_Event>(Node);
		if (Existing && Existing->EventReference.GetMemberName() == EventFunc->GetFName())
		{
			return true;
		}
	}
	EventGraph->Modify();
	FGraphNodeCreator<UK2Node_Event> EventCreator(*EventGraph);
	UK2Node_Event* Event = EventCreator.CreateNode();
	Event->EventReference.SetExternalMember(EventFunc->GetFName(), Interface);
	Event->bOverrideFunction = true;
	Event->NodePosX = 0;
	Event->NodePosY = 400;
	EventCreator.Finalize();

	FGraphNodeCreator<UK2Node_CallFunction> CallCreator(*EventGraph);
	UK2Node_CallFunction* Call = CallCreator.CreateNode();
	Call->SetFromFunction(Target);
	Call->NodePosX = 400;
	Call->NodePosY = 400;
	CallCreator.Finalize();

	UEdGraphPin* Then = Event->FindPin(UEdGraphSchema_K2::PN_Then);
	UEdGraphPin* Exec = Call->FindPin(UEdGraphSchema_K2::PN_Execute);
	if (Then && Exec)
	{
		Then->MakeLinkTo(Exec);
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return CompileBlueprint(Blueprint);
}

bool UDPBlueprintGraphTools::CompileBlueprint(UBlueprint* Blueprint)
{
	if (!Blueprint)
	{
		return false;
	}
	FCompilerResultsLog Results;
	FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None, &Results);
	return Results.NumErrors == 0;
}


namespace
{
	UEdGraph* FindGraphByName(UBlueprint* Blueprint, const FString& GraphName)
	{
		TArray<UEdGraph*> Graphs;
		CollectGraphs(Blueprint, Graphs);
		for (UEdGraph* Graph : Graphs)
		{
			if (Graph && Graph->GetName() == GraphName)
			{
				return Graph;
			}
		}
		return nullptr;
	}

	UEdGraphNode* FindNodeByName(UEdGraph* Graph, const FString& NodeName)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (Node && Node->GetName() == NodeName)
			{
				return Node;
			}
		}
		return nullptr;
	}

	bool IsExec(const UEdGraphPin* Pin)
	{
		return Pin && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec;
	}
}

TArray<FString> UDPBlueprintGraphTools::DescribeNodes(UBlueprint* Blueprint, const FString& GraphName, const TArray<FString>& NodeNames)
{
	TArray<FString> Out;
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	for (const FString& Name : NodeNames)
	{
		UEdGraphNode* Node = Graph ? FindNodeByName(Graph, Name) : nullptr;
		Out.Add(Node ? FString::Printf(TEXT("%s: %s"), *Name, *Node->GetNodeTitle(ENodeTitleType::ListView).ToString()) : FString::Printf(TEXT("%s: NOT FOUND"), *Name));
	}
	return Out;
}

int32 UDPBlueprintGraphTools::RemoveGraphNodes(UBlueprint* Blueprint, const FString& GraphName, const TArray<FString>& NodeNames, const TArray<FString>& BypassNodeNames)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	if (!Graph)
	{
		return 0;
	}
	Graph->Modify();
	int32 Removed = 0;
	TArray<FString> All = NodeNames;
	for (const FString& B : BypassNodeNames) { All.AddUnique(B); }
	for (const FString& Name : All)
	{
		UEdGraphNode* Node = FindNodeByName(Graph, Name);
		if (!Node)
		{
			continue;
		}
		Node->Modify();
		if (BypassNodeNames.Contains(Name))
		{
			UEdGraphPin* ExecIn = nullptr;
			UEdGraphPin* ExecOut = nullptr;
			int32 ExecOuts = 0;
			for (UEdGraphPin* Pin : Node->Pins)
			{
				if (!IsExec(Pin)) { continue; }
				if (Pin->Direction == EGPD_Input && !ExecIn) { ExecIn = Pin; }
				if (Pin->Direction == EGPD_Output)
				{
					++ExecOuts;
					if (Pin->PinName == UEdGraphSchema_K2::PN_Then || Pin->PinName == TEXT("OutputPin") || !ExecOut) { ExecOut = Pin; }
				}
			}
			if (ExecIn && ExecOut)
			{
				TArray<UEdGraphPin*> Sources = ExecIn->LinkedTo;
				TArray<UEdGraphPin*> Targets = ExecOut->LinkedTo;
				for (UEdGraphPin* Src : Sources)
				{
					for (UEdGraphPin* Dst : Targets)
					{
						Src->MakeLinkTo(Dst);
					}
				}
			}
		}
		Node->BreakAllNodeLinks();
		FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);
		++Removed;
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Removed;
}

int32 UDPBlueprintGraphTools::RemoveFunctionGraphs(UBlueprint* Blueprint, const TArray<FString>& FunctionNames)
{
	if (!Blueprint)
	{
		return 0;
	}
	int32 Removed = 0;
	for (const FString& Name : FunctionNames)
	{
		UEdGraph* Found = nullptr;
		for (UEdGraph* Graph : Blueprint->FunctionGraphs)
		{
			if (Graph && Graph->GetName() == Name) { Found = Graph; break; }
		}
		if (Found)
		{
			FBlueprintEditorUtils::RemoveGraph(Blueprint, Found, EGraphRemoveFlags::Default);
			++Removed;
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Removed;
}

int32 UDPBlueprintGraphTools::RemoveMemberVariables(UBlueprint* Blueprint, const TArray<FString>& VariableNames)
{
	if (!Blueprint)
	{
		return 0;
	}
	int32 Removed = 0;
	for (const FString& Name : VariableNames)
	{
		const FName VarName(*Name);
		if (FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VarName) != INDEX_NONE)
		{
			FBlueprintEditorUtils::RemoveMemberVariable(Blueprint, VarName);
			++Removed;
		}
	}
	return Removed;
}

bool UDPBlueprintGraphTools::SetDesignerWidgetVisible(UBlueprint* WidgetBlueprint, const FString& WidgetName, bool bVisible)
{
	UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(WidgetBlueprint);
	UWidget* Widget = (WBP && WBP->WidgetTree) ? WBP->WidgetTree->FindWidget(FName(*WidgetName)) : nullptr;
	if (!Widget)
	{
		return false;
	}
	WBP->Modify();
	Widget->Modify();
	Widget->SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	FBlueprintEditorUtils::MarkBlueprintAsModified(WBP);
	return true;
}

FString UDPBlueprintGraphTools::CompileWithReport(UBlueprint* Blueprint)
{
	if (!Blueprint)
	{
		return TEXT("no blueprint");
	}
	FCompilerResultsLog Results;
	Results.bSilentMode = true;
	FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None, &Results);
	FString Out = FString::Printf(TEXT("%s: %d errors, %d warnings"), *Blueprint->GetName(), Results.NumErrors, Results.NumWarnings);
	for (const TSharedRef<FTokenizedMessage>& Msg : Results.Messages)
	{
		if (Msg->GetSeverity() == EMessageSeverity::Error || Msg->GetSeverity() == EMessageSeverity::Warning)
		{
			Out += TEXT("\n  ") + Msg->ToText().ToString();
		}
	}
	return Out;
}

bool UDPBlueprintGraphTools::ReplaceFunctionCall(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, UClass* FunctionOwner, FName FunctionName)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UK2Node_CallFunction* Node = Cast<UK2Node_CallFunction>(Graph ? FindNodeByName(Graph, NodeName) : nullptr);
	UFunction* Function = FunctionOwner ? FunctionOwner->FindFunctionByName(FunctionName) : nullptr;
	if (!Node || !Function)
	{
		return false;
	}
	Node->Modify();
	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Input && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec)
		{
			Pin->BreakAllPinLinks();
			Pin->DefaultValue = Pin->AutogeneratedDefaultValue;   // back to the default, so no stale pin is kept
			Pin->DefaultObject = nullptr;
			Pin->DefaultTextValue = FText::GetEmpty();
		}
	}
	Node->SetFromFunction(Function);
	Node->ReconstructNode();
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return true;
}

TArray<FString> UDPBlueprintGraphTools::GetDesignerWidgetNames(UBlueprint* WidgetBlueprint)
{
	TArray<FString> Out;
	UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(WidgetBlueprint);
	if (WBP && WBP->WidgetTree)
	{
		WBP->WidgetTree->ForEachWidget([&Out](UWidget* Widget)
		{
			if (Widget)
			{
				Out.Add(FString::Printf(TEXT("%s (%s)"), *Widget->GetName(), *Widget->GetClass()->GetName()));
			}
		});
	}
	return Out;
}

bool UDPBlueprintGraphTools::InsertCallAfterEvent(UBlueprint* Blueprint, const FString& GraphName, FName EventName, UClass* FunctionOwner, FName FunctionName, FName SelfPinName)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UFunction* Function = FunctionOwner ? FunctionOwner->FindFunctionByName(FunctionName) : nullptr;
	if (!Graph || !Function)
	{
		return false;
	}
	UK2Node_Event* Event = nullptr;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		UK2Node_Event* Candidate = Cast<UK2Node_Event>(Node);
		if (Candidate && (Candidate->GetFunctionName() == EventName || Candidate->EventReference.GetMemberName() == EventName))
		{
			Event = Candidate;
			break;
		}
	}
	const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
	UEdGraphPin* EventThen = Event ? Event->FindPin(UEdGraphSchema_K2::PN_Then) : nullptr;
	if (!EventThen)
	{
		return false;
	}
	// already there?
	for (UEdGraphPin* Linked : EventThen->LinkedTo)
	{
		const UK2Node_CallFunction* Existing = Linked ? Cast<UK2Node_CallFunction>(Linked->GetOwningNode()) : nullptr;
		if (Existing && Existing->GetTargetFunction() == Function)
		{
			return true;
		}
	}
	Graph->Modify();
	UK2Node_CallFunction* Call = NewObject<UK2Node_CallFunction>(Graph);
	Call->SetFromFunction(Function);
	Call->CreateNewGuid();
	Call->PostPlacedNewNode();
	Call->AllocateDefaultPins();
	Call->NodePosX = Event->NodePosX + 260;
	Call->NodePosY = Event->NodePosY - 140;
	Graph->AddNode(Call, false, false);

	TArray<UEdGraphPin*> OldTargets = EventThen->LinkedTo;
	EventThen->BreakAllPinLinks();
	Schema->TryCreateConnection(EventThen, Call->GetExecPin());
	if (UEdGraphPin* CallThen = Call->GetThenPin())
	{
		for (UEdGraphPin* Old : OldTargets)
		{
			Schema->TryCreateConnection(CallThen, Old);
		}
	}
	if (!SelfPinName.IsNone())
	{
		if (UEdGraphPin* Input = Call->FindPin(SelfPinName))
		{
			UK2Node_Self* Self = NewObject<UK2Node_Self>(Graph);
			Self->CreateNewGuid();
			Self->PostPlacedNewNode();
			Self->AllocateDefaultPins();
			Self->NodePosX = Call->NodePosX - 180;
			Self->NodePosY = Call->NodePosY + 90;
			Graph->AddNode(Self, false, false);
			if (UEdGraphPin* SelfOut = Self->FindPin(UEdGraphSchema_K2::PN_Self))
			{
				Schema->TryCreateConnection(SelfOut, Input);
			}
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return true;
}

bool UDPBlueprintGraphTools::ReplaceFunctionCallKeepTarget(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, UClass* FunctionOwner, FName FunctionName, FName TargetParam)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UK2Node_CallFunction* Node = Cast<UK2Node_CallFunction>(Graph ? FindNodeByName(Graph, NodeName) : nullptr);
	UFunction* Function = FunctionOwner ? FunctionOwner->FindFunctionByName(FunctionName) : nullptr;
	if (!Node || !Function)
	{
		return false;
	}
	Node->Modify();
	TArray<UEdGraphPin*> TargetSources;
	if (UEdGraphPin* Self = Node->FindPin(UEdGraphSchema_K2::PN_Self))
	{
		TargetSources = Self->LinkedTo;
	}
	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Input && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec)
		{
			Pin->BreakAllPinLinks();
			Pin->DefaultValue = Pin->AutogeneratedDefaultValue;
			Pin->DefaultObject = nullptr;
			Pin->DefaultTextValue = FText::GetEmpty();
		}
	}
	Node->SetFromFunction(Function);
	Node->ReconstructNode();
	if (UEdGraphPin* NewPin = Node->FindPin(TargetParam))
	{
		for (UEdGraphPin* Source : TargetSources)
		{
			if (Source)
			{
				NewPin->MakeLinkTo(Source);
			}
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return true;
}

TArray<FString> UDPBlueprintGraphTools::GetDesignerTexts(UBlueprint* WidgetBlueprint)
{
	TArray<FString> Out;
	UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(WidgetBlueprint);
	if (WBP && WBP->WidgetTree)
	{
		WBP->WidgetTree->ForEachWidget([&Out](UWidget* Widget)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
			{
				Out.Add(FString::Printf(TEXT("%s|%s"), *Text->GetName(), *Text->GetText().ToString()));
			}
		});
	}
	return Out;
}

FString UDPBlueprintGraphTools::SetPinDefault(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, FName PinName, const FString& NewValue)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UEdGraphNode* Node = Graph ? FindNodeByName(Graph, NodeName) : nullptr;
	UEdGraphPin* Pin = Node ? Node->FindPin(PinName, EGPD_Input) : nullptr;
	if (!Pin || Pin->LinkedTo.Num() > 0)
	{
		return FString();       // no such pin, or it is wired to something (then the typed-in value is not used)
	}
	const FString Old = Pin->DefaultValue;
	Node->Modify();
	Pin->Modify();
	Pin->DefaultValue = NewValue;
	Node->PinDefaultValueChanged(Pin);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Old.IsEmpty() ? FString(TEXT("(empty)")) : Old;
}

TArray<FString> UDPBlueprintGraphTools::GetDesignerLayout(UBlueprint* WidgetBlueprint)
{
	TArray<FString> Out;
	UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(WidgetBlueprint);
	if (WBP && WBP->WidgetTree)
	{
		WBP->WidgetTree->ForEachWidget([&Out](UWidget* Widget)
		{
			if (!Widget) { return; }
			FString Line = FString::Printf(TEXT("%s (%s) parent=%s vis=%d"), *Widget->GetName(), *Widget->GetClass()->GetName(), Widget->GetParent() ? *Widget->GetParent()->GetName() : TEXT("-"), static_cast<int32>(Widget->GetVisibility()));
			if (const UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(Widget->Slot))
			{
				const FAnchorData L = S->GetLayout();
				Line += FString::Printf(TEXT(" | anchors (%.2f,%.2f)-(%.2f,%.2f) offsets L%.0f T%.0f R%.0f B%.0f align (%.2f,%.2f) auto=%d"), L.Anchors.Minimum.X, L.Anchors.Minimum.Y, L.Anchors.Maximum.X, L.Anchors.Maximum.Y,
					L.Offsets.Left, L.Offsets.Top, L.Offsets.Right, L.Offsets.Bottom, L.Alignment.X, L.Alignment.Y, S->GetAutoSize() ? 1 : 0);
			}
			Line += FString::Printf(TEXT(" | render translate (%.0f,%.0f) scale (%.2f,%.2f)"), Widget->GetRenderTransform().Translation.X, Widget->GetRenderTransform().Translation.Y, Widget->GetRenderTransform().Scale.X, Widget->GetRenderTransform().Scale.Y);
			Out.Add(Line);
		});
	}
	return Out;
}

FString UDPBlueprintGraphTools::SwapCallForStatic(UBlueprint* Blueprint, const FString& GraphName, const FString& NodeName, UClass* FunctionOwner, FName FunctionName, FName TargetParam)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UK2Node_CallFunction* Old = Cast<UK2Node_CallFunction>(Graph ? FindNodeByName(Graph, NodeName) : nullptr);
	UFunction* Function = FunctionOwner ? FunctionOwner->FindFunctionByName(FunctionName) : nullptr;
	if (!Old || !Function)
	{
		return FString();
	}
	const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
	Graph->Modify();
	Old->Modify();
	UK2Node_CallFunction* Call = NewObject<UK2Node_CallFunction>(Graph);
	Call->SetFromFunction(Function);
	Call->CreateNewGuid();
	Call->PostPlacedNewNode();
	Call->AllocateDefaultPins();
	Call->NodePosX = Old->NodePosX;
	Call->NodePosY = Old->NodePosY;
	Graph->AddNode(Call, false, false);

	TArray<UEdGraphPin*> ExecIn, ThenOut, Aim;
	if (UEdGraphPin* P = Old->GetExecPin()) { ExecIn = P->LinkedTo; }
	if (UEdGraphPin* P = Old->GetThenPin()) { ThenOut = P->LinkedTo; }
	if (UEdGraphPin* P = Old->FindPin(UEdGraphSchema_K2::PN_Self)) { Aim = P->LinkedTo; }
	Old->BreakAllNodeLinks();
	for (UEdGraphPin* P : ExecIn) { if (P) { Schema->TryCreateConnection(P, Call->GetExecPin()); } }
	if (UEdGraphPin* CallThen = Call->GetThenPin())
	{
		for (UEdGraphPin* P : ThenOut) { if (P) { Schema->TryCreateConnection(CallThen, P); } }
	}
	bool bAimed = Aim.Num() == 0;
	if (UEdGraphPin* Target = Call->FindPin(TargetParam))
	{
		for (UEdGraphPin* P : Aim) { if (P && Schema->TryCreateConnection(P, Target)) { bAimed = true; } }
	}
	Graph->RemoveNode(Old);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return bAimed ? Call->GetName() : FString::Printf(TEXT("%s (target not wired)"), *Call->GetName());
}

// Adds one wire: FromNode's output pin to ToNode's input pin (nothing that is already wired is taken away).
bool UDPBlueprintGraphTools::ConnectPins(UBlueprint* Blueprint, const FString& GraphName, const FString& FromNode, FName FromPin, const FString& ToNode, FName ToPin)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UEdGraphNode* A = Graph ? FindNodeByName(Graph, FromNode) : nullptr;
	UEdGraphNode* B = Graph ? FindNodeByName(Graph, ToNode) : nullptr;
	UEdGraphPin* Out = A ? A->FindPin(FromPin, EGPD_Output) : nullptr;
	UEdGraphPin* In = B ? B->FindPin(ToPin, EGPD_Input) : nullptr;
	if (!Out || !In)
	{
		return false;
	}
	if (!Out->LinkedTo.Contains(In))
	{
		A->Modify();
		B->Modify();
		Out->MakeLinkTo(In);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	}
	return true;
}

bool UDPBlueprintGraphTools::DisconnectPins(UBlueprint* Blueprint, const FString& GraphName, const FString& FromNode, FName FromPin, const FString& ToNode, FName ToPin)
{
	UEdGraph* Graph = FindGraphByName(Blueprint, GraphName);
	UEdGraphNode* A = Graph ? FindNodeByName(Graph, FromNode) : nullptr;
	UEdGraphNode* B = Graph ? FindNodeByName(Graph, ToNode) : nullptr;
	UEdGraphPin* Out = A ? A->FindPin(FromPin, EGPD_Output) : nullptr;
	UEdGraphPin* In = B ? B->FindPin(ToPin, EGPD_Input) : nullptr;
	if (!Out || !In || !Out->LinkedTo.Contains(In))
	{
		return false;
	}
	A->Modify();
	B->Modify();
	Out->BreakLinkTo(In);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return true;
}
