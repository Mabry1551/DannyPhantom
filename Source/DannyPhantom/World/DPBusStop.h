#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPBusStop.generated.h"

class UCameraComponent;
class UDPInteractableComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * A bus stop sign the player can use to leave a map. Interact: a bus pulls up, Danny and anyone walking with him
 * disappear (they get on), the bus drives off, the screen fades to black and the next map opens.
 * The bus drives along this actor's X axis. The bus here is a stand-in made of basic shapes; swap the meshes on the
 * Bus components for a real model later.
 * Point Exit Zone at one of the BP_TeleportZone actors to reuse its Level Name and arrival Location. The zone's own
 * walk-in trigger is switched off while this bus stop is in the level.
 */
UCLASS()
class DANNYPHANTOM_API ADPBusStop : public AActor
{
	GENERATED_BODY()

public:
	ADPBusStop();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UStaticMeshComponent> SignPole;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UStaticMeshComponent> SignPlate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UTextRenderComponent> SignText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UDPInteractableComponent> Interactable;

	/** Everything under this moves as the bus. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<USceneComponent> BusRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UStaticMeshComponent> BusBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UStaticMeshComponent> BusWindows;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UStaticMeshComponent> BusWheelsFront;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UStaticMeshComponent> BusWheelsRear;

	/** The view used while the bus scene plays. Move it in the level to frame the stop. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<UCameraComponent> Camera;

	/** Map to open after the bus leaves (used if Exit Zone is empty or has no Level Name). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	FName LevelName;

	/** A BP_TeleportZone in this level. Its Level Name and Location are used, and its walk-in trigger is switched off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	TObjectPtr<AActor> ExitZone;

	/** Where the player arrives in the next map when there is no Exit Zone (a spawn name such as Spawn_1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	FString ArrivalLocation;

	/** Where the bus stops, relative to the sign. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	FVector BusStopOffset = FVector(0.f, -400.f, 0.f);

	/** How far away (along X) the bus starts and how far it drives before the fade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop", meta = (ClampMin = "500"))
	float DriveDistance = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop", meta = (ClampMin = "0.5"))
	float ArriveSeconds = 3.5f;

	/** How long the bus waits at the stop after everyone has got on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop", meta = (ClampMin = "0"))
	float BoardSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop", meta = (ClampMin = "0.5"))
	float LeaveSeconds = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop", meta = (ClampMin = "0.1"))
	float FadeSeconds = 1.5f;

	/** Dialogue scene played if the player tries the bus while a mission still needs them here (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	FName NotYetDialogue;

	/** Until this story flag is set the town is scared of ghosts: the driver will not let Danny on in ghost form. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	FName GhostsWelcomeFlag = TEXT("TownTrustsPhantom");

	/** What plays when the bus turns ghost Danny away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus Stop")
	FName NoGhostsDialogue = TEXT("BusStop_Ghost");

	/** Starts the bus scene (also what Interact does). */
	UFUNCTION(BlueprintCallable, Category = "Bus Stop")
	void CallBus(AActor* Interactor);

	UFUNCTION(BlueprintPure, Category = "Bus Stop")
	bool IsBusComing() const { return Phase != 0; }

	/**
	 * The bus comes, these people get on (they are hidden) and it drives off, with no camera change and no level change.
	 * If the player uses the stop while this is happening, the same bus takes the player too. False if a bus is already here.
	 */
	UFUNCTION(BlueprintCallable, Category = "Bus Stop")
	bool RunBusForPassengers(const TArray<AActor*>& Passengers);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	void HideRiders();
	void Travel();

	/** 0 idle, 1 arriving, 2 boarding, 3 leaving, 4 gone. */
	int32 Phase = 0;
	float PhaseTime = 0.f;
	bool bFadeStarted = false;
	TWeakObjectPtr<APawn> Rider;
	/** True while the bus is here for other passengers only (no player on board). */
	bool bPassengerRun = false;
	TArray<TWeakObjectPtr<AActor>> WaitingPassengers;
};
