#include "DPWorldTools.h"

#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "UnrealEdGlobals.h"
#include "Selection.h"
#include "Engine/World.h"
#include "LandscapeSplineControlPoint.h"
#include "LandscapeSplineSegment.h"
#include "LandscapeSplinesComponent.h"
#include "UObject/UObjectIterator.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "NiagaraTypes.h"
#include "NiagaraUserRedirectionParameterStore.h"
#include "NiagaraScript.h"
#include "NiagaraParameterStore.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraSystemFactoryNew.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Factories/Factory.h"
#include "UObject/UnrealType.h"

TArray<FString> UDPWorldTools::GetLandscapeSplineSegments()
{
	TArray<FString> Out;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return Out;
	}
	for (TObjectIterator<ULandscapeSplineSegment> It; It; ++It)
	{
		ULandscapeSplineSegment* Segment = *It;
		ULandscapeSplinesComponent* Component = Segment ? Segment->GetTypedOuter<ULandscapeSplinesComponent>() : nullptr;
		if (!Component || Component->GetWorld() != World || !IsValid(Segment))
		{
			continue;
		}
		const TArray<FLandscapeSplineInterpPoint>& Points = Segment->GetPoints();
		if (Points.Num() < 2)
		{
			continue;
		}
		const FTransform ToWorld = Component->GetComponentTransform();
		const ULandscapeSplineControlPoint* A = Segment->Connections[0].ControlPoint;
		const ULandscapeSplineControlPoint* B = Segment->Connections[1].ControlPoint;
		double HalfWidth = 0.0;
		FString Line;
		for (const FLandscapeSplineInterpPoint& Point : Points)
		{
			const FVector Center = ToWorld.TransformPosition(Point.Center);
			HalfWidth = FMath::Max(HalfWidth, FVector::Dist(ToWorld.TransformPosition(Point.Left), ToWorld.TransformPosition(Point.Right)) * 0.5);
			Line += FString::Printf(TEXT("%s%.0f,%.0f,%.0f"), Line.IsEmpty() ? TEXT("") : TEXT(";"), Center.X, Center.Y, Center.Z);
		}
		Out.Add(FString::Printf(TEXT("%s|%s|%.0f|%s"), A ? *A->GetPathName(Component->GetOwner()) : TEXT("?"), B ? *B->GetPathName(Component->GetOwner()) : TEXT("?"), HalfWidth, *Line));
	}
	return Out;
}

TArray<FString> UDPWorldTools::GetNiagaraUserParameters(UNiagaraSystem* System)
{
	TArray<FString> Out;
	if (System)
	{
		TArray<FNiagaraVariable> Vars;
		System->GetExposedParameters().GetUserParameters(Vars);
		for (const FNiagaraVariable& Var : Vars)
		{
			Out.Add(FString::Printf(TEXT("%s|%s"), *Var.GetName().ToString(), *Var.GetType().GetName()));
		}
	}
	return Out;
}

int32 UDPWorldTools::SetNiagaraUserColours(UNiagaraSystem* System, FLinearColor Colour)
{
	if (!System)
	{
		return 0;
	}
	System->Modify();
	FNiagaraUserRedirectionParameterStore& Store = System->GetExposedParameters();
	TArray<FNiagaraVariable> Vars;
	Store.GetUserParameters(Vars);
	int32 Count = 0;
	for (const FNiagaraVariable& Var : Vars)
	{
		if (Var.GetType() == FNiagaraTypeDefinition::GetColorDef())
		{
			FNiagaraVariable Full = Var;
			FNiagaraUserRedirectionParameterStore::MakeUserVariable(Full);
			Store.SetParameterValue(Colour, Full);
			++Count;
		}
	}
	System->MarkPackageDirty();
	return Count;
}

UBlueprint* UDPWorldTools::GetLevelBlueprint()
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	return (World && World->PersistentLevel) ? World->PersistentLevel->GetLevelScriptBlueprint(true) : nullptr;
}

int32 UDPWorldTools::SetNiagaraRendererMaterial(UNiagaraSystem* System, UMaterialInterface* Material)
{
	if (!System || !Material)
	{
		return 0;
	}
	int32 Count = 0;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		if (!Data)
		{
			continue;
		}
		for (UNiagaraRendererProperties* R : Data->GetRenderers())
		{
			if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(R))
			{
				Sprite->Modify();
				Sprite->Material = Material;
				Sprite->PostEditChange();
				++Count;
			}
			else if (UNiagaraRibbonRendererProperties* Ribbon = Cast<UNiagaraRibbonRendererProperties>(R))
			{
				Ribbon->Modify();
				Ribbon->Material = Material;
				Ribbon->PostEditChange();
				++Count;
			}
		}
	}
	if (Count > 0)
	{
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
	}
	return Count;
}


// ---- building Niagara effects from scripts ---------------------------------------------------------------------

namespace
{
	FNiagaraEmitterHandle* FindHandle(UNiagaraSystem* System, const FString& Emitter)
	{
		for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (Handle.GetName().ToString() == Emitter)
			{
				return &Handle;
			}
		}
		return nullptr;
	}

	void GatherScripts(UNiagaraSystem* System, TArray<TPair<FString, UNiagaraScript*>>& Out)
	{
		Out.Emplace(TEXT("System"), System->GetSystemSpawnScript());
		Out.Emplace(TEXT("System"), System->GetSystemUpdateScript());
		for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
			{
				TArray<UNiagaraScript*> Scripts;
				Data->GetScripts(Scripts, false);
				for (UNiagaraScript* Script : Scripts)
				{
					Out.Emplace(Handle.GetName().ToString(), Script);
				}
			}
		}
	}
}

UNiagaraSystem* UDPWorldTools::CreateNiagaraSystem(const FString& PackagePath, const FString& Name, const TArray<UNiagaraEmitter*>& Emitters)
{
	UClass* FactoryClass = FindObject<UClass>(nullptr, TEXT("/Script/NiagaraEditor.NiagaraSystemFactoryNew"));
	if (!FactoryClass)
	{
		return nullptr;
	}
	UFactory* Factory = NewObject<UFactory>(GetTransientPackage(), FactoryClass);
	UNiagaraSystemFactoryNew* SystemFactory = static_cast<UNiagaraSystemFactoryNew*>(Factory);
	for (UNiagaraEmitter* Emitter : Emitters)
	{
		if (Emitter)
		{
			SystemFactory->EmittersToAddToNewSystem.Add(FVersionedNiagaraEmitter(Emitter, Emitter->GetExposedVersion().VersionGuid));
		}
	}
	IAssetTools& Tools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	UNiagaraSystem* System = Cast<UNiagaraSystem>(Tools.CreateAsset(Name, PackagePath, UNiagaraSystem::StaticClass(), Factory));
	if (System)
	{
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
	}
	return System;
}

TArray<FString> UDPWorldTools::GetNiagaraRapidParameters(UNiagaraSystem* System)
{
	TArray<FString> Out;
	if (!System)
	{
		return Out;
	}
	TArray<TPair<FString, UNiagaraScript*>> Scripts;
	GatherScripts(System, Scripts);
	for (const TPair<FString, UNiagaraScript*>& Pair : Scripts)
	{
		if (!Pair.Value)
		{
			continue;
		}
		TArray<FNiagaraVariable> Vars;
		Pair.Value->RapidIterationParameters.GetParameters(Vars);
		for (const FNiagaraVariable& Var : Vars)
		{
			const uint8* Data = Pair.Value->RapidIterationParameters.GetParameterData(Var);
			Out.Add(FString::Printf(TEXT("%s|%s|%s|%s"), *Pair.Key, *Var.GetName().ToString(), *Var.GetType().GetName(), Data ? *Var.GetType().ToString(Data) : TEXT("?")));
		}
	}
	return Out;
}

int32 UDPWorldTools::SetNiagaraRapidParameter(UNiagaraSystem* System, const FString& Name, const TArray<float>& Values)
{
	if (!System || Values.Num() == 0)
	{
		return 0;
	}
	auto V = [&Values](int32 i) { return Values.IsValidIndex(i) ? Values[i] : Values.Last(); };
	TArray<TPair<FString, UNiagaraScript*>> Scripts;
	GatherScripts(System, Scripts);
	int32 Count = 0;
	for (const TPair<FString, UNiagaraScript*>& Pair : Scripts)
	{
		if (!Pair.Value)
		{
			continue;
		}
		TArray<FNiagaraVariable> Vars;
		Pair.Value->RapidIterationParameters.GetParameters(Vars);
		for (const FNiagaraVariable& Var : Vars)
		{
			if (Var.GetName().ToString() != Name)
			{
				continue;
			}
			const FNiagaraTypeDefinition& Type = Var.GetType();
			Pair.Value->Modify();
			bool bSet = true;
			if (Type == FNiagaraTypeDefinition::GetFloatDef()) { const float X = V(0); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else if (Type == FNiagaraTypeDefinition::GetIntDef()) { const int32 X = FMath::RoundToInt(V(0)); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else if (Type == FNiagaraTypeDefinition::GetBoolDef()) { FNiagaraBool X; X.SetValue(V(0) != 0.f); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else if (Type == FNiagaraTypeDefinition::GetVec2Def()) { const FVector2f X(V(0), V(1)); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else if (Type == FNiagaraTypeDefinition::GetVec3Def() || Type == FNiagaraTypeDefinition::GetPositionDef()) { const FVector3f X(V(0), V(1), V(2)); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else if (Type == FNiagaraTypeDefinition::GetVec4Def()) { const FVector4f X(V(0), V(1), V(2), V(3)); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else if (Type == FNiagaraTypeDefinition::GetColorDef()) { const FLinearColor X(V(0), V(1), V(2), V(3)); Pair.Value->RapidIterationParameters.SetParameterData(reinterpret_cast<const uint8*>(&X), Var); }
			else { bSet = false; }
			if (bSet) { ++Count; }
		}
	}
	if (Count > 0)
	{
		System->MarkPackageDirty();
	}
	return Count;
}

bool UDPWorldTools::SetNiagaraEmitterProperty(UNiagaraSystem* System, const FString& Emitter, const FString& Property, const FString& Value)
{
	FNiagaraEmitterHandle* Handle = System ? FindHandle(System, Emitter) : nullptr;
	FVersionedNiagaraEmitterData* Data = Handle ? Handle->GetEmitterData() : nullptr;
	const UScriptStruct* Struct = FindObject<UScriptStruct>(nullptr, TEXT("/Script/Niagara.VersionedNiagaraEmitterData"));
	FProperty* Prop = Struct ? Struct->FindPropertyByName(*Property) : nullptr;
	if (!Data || !Prop)
	{
		return false;
	}
	if (UNiagaraEmitter* Asset = Handle->GetInstance().Emitter) { Asset->Modify(); }
	const bool bOk = Prop->ImportText_InContainer(*Value, Data, nullptr, PPF_None) != nullptr;
	System->MarkPackageDirty();
	return bOk;
}

int32 UDPWorldTools::SetNiagaraRendererProperty(UNiagaraSystem* System, const FString& Emitter, const FString& Property, const FString& Value)
{
	FNiagaraEmitterHandle* Handle = System ? FindHandle(System, Emitter) : nullptr;
	FVersionedNiagaraEmitterData* Data = Handle ? Handle->GetEmitterData() : nullptr;
	if (!Data)
	{
		return 0;
	}
	int32 Count = 0;
	for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
	{
		FProperty* Prop = Renderer ? Renderer->GetClass()->FindPropertyByName(*Property) : nullptr;
		if (!Prop)
		{
			continue;
		}
		Renderer->Modify();
		if (Prop->ImportText_InContainer(*Value, Renderer, Renderer, PPF_None) != nullptr)
		{
			FPropertyChangedEvent Changed(Prop);
			Renderer->PostEditChangeProperty(Changed);
			++Count;
		}
	}
	if (Count > 0)
	{
		System->MarkPackageDirty();
	}
	return Count;
}

bool UDPWorldTools::SetNiagaraSystemProperty(UNiagaraSystem* System, const FString& Property, const FString& Value)
{
	if (!System)
	{
		return false;
	}
	System->Modify();
	if (Property == TEXT("WarmupTime"))
	{
		System->SetWarmupTime(FCString::Atof(*Value));
		return true;
	}
	FProperty* Prop = System->GetClass()->FindPropertyByName(*Property);
	return Prop && Prop->ImportText_InContainer(*Value, System, System, PPF_None) != nullptr;
}

void UDPWorldTools::CompileNiagaraSystem(UNiagaraSystem* System)
{
	if (System)
	{
		System->RequestCompile(true);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
	}
}

FString UDPWorldTools::CopyActorsToText(const TArray<AActor*>& Actors)
{
	FString Text;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World || !GUnrealEd)
	{
		return Text;
	}
	GEditor->SelectNone(false, true, false);
	for (AActor* Actor : Actors)
	{
		if (Actor) { GEditor->SelectActor(Actor, true, false, true); }
	}
	GUnrealEd->edactCopySelected(World, &Text);
	GEditor->SelectNone(false, true, false);
	return Text;
}

TArray<AActor*> UDPWorldTools::PasteActorsFromText(const FString& Text)
{
	TArray<AActor*> Pasted;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World || !GUnrealEd || Text.IsEmpty())
	{
		return Pasted;
	}
	GEditor->SelectNone(false, true, false);
	GUnrealEd->edactPasteSelected(World, false, false, false, &Text);
	for (FSelectionIterator It(GEditor->GetSelectedActorIterator()); It; ++It)
	{
		if (AActor* Actor = Cast<AActor>(*It)) { Pasted.Add(Actor); }
	}
	GEditor->SelectNone(false, true, false);
	return Pasted;
}
