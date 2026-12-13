#include "Economy/Game/DPMoneyPickup.h"
#include "Audio/SndGameSound.h"

#include "Components/StaticMeshComponent.h"
#include "Economy/EcoWalletSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ADPMoneyPickup::ADPMoneyPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Disc(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Gold(TEXT("/Game/Materials/Placeholder/MI_PH_Yellow.MI_PH_Yellow"));
	if (Disc.Succeeded())
	{
		Mesh->SetStaticMesh(Disc.Object);
	}
	if (Gold.Succeeded())
	{
		Mesh->SetMaterial(0, Gold.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.42f, 0.42f, 0.05f));
	Mesh->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));      // on edge, like a coin
}

void ADPMoneyPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, FMath::Sin(Age * 2.6f) * 12.f));
}

bool ADPMoneyPickup::IsAlreadyCollected(const FName& Id) const
{
	const UEcoWalletSubsystem* Wallet = UEcoWalletSubsystem::Get(this);
	return Wallet && Wallet->IsPickupCollected(Id);
}

bool ADPMoneyPickup::Collect(const FName& Id, int32& OutNewBalance)
{
	UEcoWalletSubsystem* Wallet = UEcoWalletSubsystem::Get(this);
	if (!Wallet || !Wallet->CollectPickup(Id, Amount, NSLOCTEXT("DP", "MoneyFound", "Found")))
	{
		return false;
	}
	OutNewBalance = Wallet->GetMoney();
	UGameSoundLibrary::PlayGameSound(this, TEXT("CoinPickup"), GetActorLocation(), true);
	return true;
}
