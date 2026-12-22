#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "DPArmour.generated.h"

class USkeletalMesh;
class UAnimSequenceBase;
class UDPInteractableComponent;

/**
 * The Fenton armour (the PhantomMech model) worn by Danny. Added to the player while he wears it: the player's own mesh
 * is swapped for the suit (so powers, saving, the camera and missions all keep working), the capsule and camera grow,
 * he turns slower, takes half damage, punches harder (balance row SuitPunch), and cannot use his ghost powers.
 * The suit has its own charge: it drains slowly and he steps out when it runs dry. Animations are chosen in code
 * (idle with occasional variations, walk, run, jump, the dodge roll on a dash) and footsteps clank.
 */
UCLASS(ClassGroup = (DannyPhantom))
class DANNYPHANTOM_API UDPArmourComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDPArmourComponent();

	/** Puts the suit on the player (adds this component if needed). */
	static bool EnterSuit(APawn* Player);
	/** Takes it off again. */
	static bool ExitSuit(APawn* Player);
	static bool IsWearing(const AActor* Player);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour")
	float DamageTaken = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour")
	float ChargeDrainPerSecond = 0.6f;

	float GetCharge() const { return Charge; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Apply();
	void Restore();
	void Play(UAnimSequenceBase* Anim, bool bLoop, float Rate = 1.f);
	UAnimSequenceBase* Anim(const TCHAR* Name) const;

	bool bOn = false;
	float Charge = 100.f;
	float IdleTime = 0.f;
	float StepDistance = 0.f;
	float RollUntil = 0.f;
	float LastDashSeen = -100.f;
	int32 IdleVariant = 0;

	// what the player had before, put back on exit
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> OldMesh;
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> OldAnimClass;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> Playing;
	FTransform OldMeshTransform;
	float OldRadius = 0.f;
	float OldHalfHeight = 0.f;
	float OldWalk = 0.f;
	float OldArm = 0.f;
	FRotator OldTurn = FRotator::ZeroRotator;
	TArray<TObjectPtr<UMaterialInterface>> OldMaterials;
};

/**
 * Where the suit is put on and taken off: place it at the cryo pod in the lab. Interact: "Put on the armour" (needs the
 * story flag MechSuitUnlocked) or "Take off the armour". The suit standing in the pod (DisplaySuit) hides while worn.
 */
UCLASS()
class DANNYPHANTOM_API ADPSuitStation : public AActor
{
	GENERATED_BODY()

public:
	ADPSuitStation();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Armour")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** The suit model standing in the pod (hidden while Danny wears it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour")
	TObjectPtr<AActor> DisplaySuit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour")
	FName RequiredStoryFlag = TEXT("MechSuitUnlocked");

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteract(AActor* Interactor);
	void Refresh();
	FTimerHandle RefreshTimer;
};
