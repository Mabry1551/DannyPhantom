#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/DPHittable.h"
#include "DPRift.generated.h"

class UBoxComponent;
class UNiagaraComponent;
class UStaticMeshComponent;
class UDPInteractableComponent;

/**
 * The green rip in space behind Sam's house (mission M10b). Follows the mission:
 *   Interact step ReachTag  -> open: "Reach into the rift" gives Danny the Ecto Beam, a flash and a notice
 *   Custom step CloseTag    -> charged: about two seconds of Ecto Beam on it pull it shut (burst, sound), the step is done
 * Hidden at every other time. Only the Ecto Beam closes it.
 */
UCLASS()
class DANNYPHANTOM_API ADPRift : public AActor, public IDPHittable
{
	GENERATED_BODY()

public:
	ADPRift();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rift")
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rift")
	TObjectPtr<UStaticMeshComponent> Tear;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rift")
	TObjectPtr<UNiagaraComponent> Sparks;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rift")
	TObjectPtr<UBoxComponent> BeamCatcher;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rift")
	TObjectPtr<UDPInteractableComponent> Interactable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rift|Mission")
	FName MissionId = TEXT("M10b");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rift|Mission")
	FName ReachTag = TEXT("M10b_Rift");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rift|Mission")
	FName CloseTag = TEXT("M10b_RiftClosed");

	/** Seconds of Ecto Beam it takes to close. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rift")
	float BeamSecondsToClose = 2.f;

	virtual void Tick(float DeltaSeconds) override;
	virtual bool TakePlayerHit(float Damage, FName Attack, AActor* Causer) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EState : uint8 { Hidden, Open, Charged, Closing };
	EState State = EState::Hidden;
	float BeamTime = 0.f;
	float LastBeamAt = -10.f;
	float ClosingTime = 0.f;
	bool bToldBeamOnly = false;
	FVector TearScale = FVector(1.f);

	UFUNCTION()
	void HandleObjectiveChanged(int32 ObjectiveIndex);
	UFUNCTION()
	void HandleMissionEvent(class UDPMissionData* Mission);
	UFUNCTION()
	void HandleReached(AActor* Interactor);
	void UpdateState();
	void SetState(EState NewState);
};
