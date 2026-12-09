#include "World/DPInteriorRoof.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMathLibrary.h"
#include "TimerManager.h"
#include "Engine/World.h"

ADPInteriorRoof::ADPInteriorRoof()
{
	PrimaryActorTick.bCanEverTick = false;
	Inside = CreateDefaultSubobject<UBoxComponent>(TEXT("Inside"));
	Inside->SetBoxExtent(FVector(1000.f, 1000.f, 500.f));
	Inside->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Inside;
}

void ADPInteriorRoof::BeginPlay()
{
	Super::BeginPlay();
	bApplied = false;
	Check();
	GetWorldTimerManager().SetTimer(CheckTimer, this, &ADPInteriorRoof::Check, 0.15f, true);
}

void ADPInteriorRoof::Check()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const bool bNow = UKismetMathLibrary::IsPointInBoxWithTransform(Pawn->GetActorLocation(), Inside->GetComponentTransform(), Inside->GetUnscaledBoxExtent());
	if (bNow != bInside || !bApplied)
	{
		bApplied = true;
		Apply(bNow);
	}
}

void ADPInteriorRoof::Apply(bool bNowInside)
{
	bInside = bNowInside;
	for (AActor* Roof : RoofActors)
	{
		if (Roof)
		{
			Roof->SetActorHiddenInGame(bInside);
			Roof->SetActorEnableCollision(!bInside);
		}
	}
}
