#include "Bosses/DPEnergyWave.h"
#include "Audio/SndGameSound.h"

#include "Combat/DPCombatSubsystem.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DannyPhantom.h"
#include "Core/DPProgressSubsystem.h"
#include "UObject/UnrealType.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"

ADPEnergyWave::ADPEnergyWave()
{
	PrimaryActorTick.bCanEverTick = true;

	Hurt = CreateDefaultSubobject<UBoxComponent>(TEXT("Hurt"));
	Hurt->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Hurt->SetCollisionResponseToAllChannels(ECR_Ignore);
	Hurt->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Hurt->SetGenerateOverlapEvents(true);
	RootComponent = Hurt;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto Make = [this](const TCHAR* Name) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		return C;
	};
	Glow = Make(TEXT("Glow"));
	Crest = Make(TEXT("Crest"));
	if (Cube.Succeeded()) { Glow->SetStaticMesh(Cube.Object); }
	if (Cyl.Succeeded()) { Crest->SetStaticMesh(Cyl.Object); }

	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	Effect->SetupAttachment(RootComponent);
	GlowMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Bosses/Ember/FX/M_EmberWave.M_EmberWave")));
	EffectAsset = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Powers/EctoBallPlasmius/NS_PlasmiusOrb.NS_PlasmiusOrb")));
}

void ADPEnergyWave::BeginPlay()
{
	Super::BeginPlay();
	Hurt->SetBoxExtent(FVector(45.f, Width * 0.5f, Height * 0.5f));
	// a thin tall sheet with a rolling tube along its top edge
	Glow->SetRelativeScale3D(FVector(0.16f, Width / 100.f, Height / 100.f));
	Crest->SetRelativeLocation(FVector(0.f, 0.f, Height * 0.5f));
	Crest->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
	Crest->SetRelativeScale3D(FVector(0.55f, 0.55f, Width / 100.f));
	UMaterialInterface* Mat = FPackageName::DoesPackageExist(GlowMaterial.GetLongPackageName()) ? GlowMaterial.LoadSynchronous() : nullptr;
	if (UNiagaraSystem* FX = FPackageName::DoesPackageExist(EffectAsset.GetLongPackageName()) ? EffectAsset.LoadSynchronous() : nullptr)
	{
		Effect->SetAsset(FX);
		Effect->Activate(true);
		// more copies spaced along the wave
		for (int32 i = 1; i < EffectCount; ++i)
		{
			const float Y = -Width * 0.5f + Width * static_cast<float>(i) / static_cast<float>(FMath::Max(1, EffectCount - 1));
			UNiagaraFunctionLibrary::SpawnSystemAttached(FX, RootComponent, NAME_None, FVector(0.f, Y, EffectHeight), FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
		}
	}
	for (UStaticMeshComponent* C : { Glow.Get(), Crest.Get() })
	{
		if (Mat)
		{
			C->SetMaterial(0, Mat);
		}
		if (UMaterialInstanceDynamic* Dyn = C->CreateAndSetMaterialInstanceDynamic(0))
		{
			Dyn->SetVectorParameterValue(TEXT("Colour"), Colour);
		}
	}
	Effect->SetRelativeLocation(FVector(0.f, -Width * 0.5f, EffectHeight));
	Effect->SetVariableLinearColor(TEXT("Colour"), Colour);
	Effect->SetVariableLinearColor(TEXT("Color"), Colour);
	Hurt->OnComponentBeginOverlap.AddDynamic(this, &ADPEnergyWave::HandleOverlap);
	SetLifeSpan(LifeSeconds);
}

void ADPEnergyWave::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	AddActorWorldOffset(GetActorForwardVector() * Speed * DeltaSeconds, false);
	const FVector RightEnd = GetActorLocation() + GetActorRightVector() * Width * 0.5f;
	for (const FName& Param : BeamEndParameters)
	{
		Effect->SetVariableVec3(Param, RightEnd);
		Effect->SetVariablePosition(Param, RightEnd);
	}
	// a little pulse so it reads as sound
	const float Pulse = 1.f + 0.18f * FMath::Sin(Age * 22.f);
	Crest->SetRelativeScale3D(FVector(0.55f * Pulse, 0.55f * Pulse, Width / 100.f));
}

void ADPEnergyWave::HandleOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (bHit || !OtherActor || !PC || OtherActor != PC->GetPawn())
	{
		return;
	}
	bHit = true;
	// shield up: the wave bursts on it, the shield breaks and needs a moment before it can be used again
	const FBoolProperty* Blocking = FindFProperty<FBoolProperty>(OtherActor->GetClass(), TEXT("isBlocking?"));
	if (Blocking && Blocking->GetPropertyValue_InContainer(OtherActor))
	{
		if (UFunction* Drop = OtherActor->FindFunction(TEXT("Destroy Shield")))
		{
			if (Drop->NumParms == 0) { OtherActor->ProcessEvent(Drop, nullptr); }
		}
		if (UDPProgressSubsystem* Progress = UDPProgressSubsystem::Get(this))
		{
			Progress->StartPowerCooldown(EDPPower::EctoShield, ShieldBreakCooldown);
		}
		UE_LOG(LogDannyPhantom, Log, TEXT("Energy wave blocked by the shield; shield broken for %.1f s"), ShieldBreakCooldown);
		UGameSoundLibrary::PlayGameSound(this, TEXT("ShieldBlock"), OtherActor->GetActorLocation(), true);
		Destroy();
		return;
	}
	// the amount comes from the balance table (row EmberWave unless this wave was given another name)
	const bool bHurt = UDPCombatSubsystem::DealAttack(this, OtherActor, AttackName, this);
	UE_LOG(LogDannyPhantom, Log, TEXT("Energy wave hit the player (%s, %s)"), *AttackName.ToString(), bHurt ? TEXT("hurt") : TEXT("no damage: safe moment"));
}
