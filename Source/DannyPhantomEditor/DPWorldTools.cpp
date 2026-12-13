#include "DPWorldTools.h"

#include "Editor.h"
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
