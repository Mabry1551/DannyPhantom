#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPEnergyWave.generated.h"

class UBoxComponent;
class UNiagaraComponent;
class UStaticMeshComponent;

/**
 * A wall of energy that rolls across the floor (Ember's guitar strum). It is wide and low: fly or jump over it.
 * Touching it calls Damage Event on the player once. The look is a glowing bar plus an optional Niagara effect
 * stretched along it; swap either in a Blueprint child.
 */
UCLASS()
class DANNYPHANTOM_API ADPEnergyWave : public AActor
{
	GENERATED_BODY()

public:
	ADPEnergyWave();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wave")
	TObjectPtr<UBoxComponent> Hurt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wave")
	TObjectPtr<UStaticMeshComponent> Glow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wave")
	TObjectPtr<UStaticMeshComponent> Crest;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wave")
	TObjectPtr<UNiagaraComponent> Effect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Look")
	TSoftObjectPtr<class UMaterialInterface> GlowMaterial;

	/** Optional Niagara effect drawn along the wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Look")
	TSoftObjectPtr<class UNiagaraSystem> EffectAsset;

	/** How many copies of the effect are spread along the wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Look", meta = (ClampMin = "1", ClampMax = "16"))
	int32 EffectCount = 7;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave|Look")
	float EffectHeight = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	float Speed = 950.f;

	/** Side to side size (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	float Width = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	float Height = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	float LifeSeconds = 4.f;

	/** The player Blueprint's own event to call on a hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	FName DamageEvent = TEXT("Damage Medium");

	/** Row of the balance table (/Game/Balance/DT_Attacks) that says how much this wave hurts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	FName AttackName = TEXT("EmberWave");

	/** Danny's shield stops the wave, but the wave breaks the shield and it cannot be raised again for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	float ShieldBreakCooldown = 4.f;

	/** If the Niagara effect is a beam, the name of its end-point parameter (it is stretched along the wave). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	TArray<FName> BeamEndParameters = { TEXT("BeamEnd"), TEXT("Beam End") };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	FLinearColor Colour = FLinearColor(1.0f, 0.12f, 0.75f, 1.f);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	bool bHit = false;
	float Age = 0.f;
};
