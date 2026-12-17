#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DPThermosSubsystem.generated.h"

class APawn;

/**
 * Keeps count of the ghosts inside the Fenton Thermos. It holds Capacity ghosts; when it is full it will not fire
 * and Danny says so. Emptying it next to the ghost portal sends them back for good; emptying it anywhere else
 * lets them back out. A ghost counts as caught when it is destroyed just after the thermos was used on it.
 *
 * Technus is the one ghost with a third way out: into a computer. Let out at a locked console (ADPOpsTerminal) or next
 * to any actor tagged "TechnusComputer", he goes into the machine and the story flag TechnusInComputer is set, which is
 * what unlocks the computer. Sent back through the portal instead, the flag TechnusSentBack is set and the computer
 * stays locked.
 */
UCLASS()
class DANNYPHANTOM_API UDPThermosSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** A "take the ghost back to the portal" step has begun: if the thermos is empty (a reload, or the ghost was beaten
	 *  rather than caught), the mission's ghost is put back in it so the step can always be finished. */
	void EnsureHolding();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UDPThermosSubsystem* Get(const UObject* WorldContextObject);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Thermos")
	int32 Capacity = 1;

	/** Ghosts tagged "Boss" only go in the thermos at or below this share of the health they started with. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Thermos")
	float BossCaptureHealth = 0.2f;

	/** How far the thermos reaches (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Thermos")
	float Reach = 2200.f;

	/** How close to the portal counts as "at the portal" (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Thermos")
	float PortalDistance = 900.f;

	/** Money for each ordinary ghost, and each named ghost, emptied out at the portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermos")
	int32 PortalPayPerGhost = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermos")
	int32 PortalPayPerBoss = 60;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	int32 GetHeldCount() const { return Held.Num(); }

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	bool IsFull() const { return Held.Num() >= Capacity; }

	/** Called by the power gate each time the player uses the thermos. False (and Danny's line) when it is full. */
	bool AllowUse(const UObject* WorldContextObject);

	/** True while the thermos is in Danny's hand. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	static bool IsThermosOut(const APawn* Pawn);

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	bool CanEmpty(const APawn* Pawn) const;

	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	bool IsAtPortal(const APawn* Pawn) const;

	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Thermos")
	void Empty(APawn* Pawn);

	/** How close to an actor tagged TechnusComputer counts as "at the computer" (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Thermos")
	float ComputerDistance = 450.f;

	/** True while Technus is one of the ghosts in the thermos. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	bool HoldsTechnus() const;

	/** True when Technus is in the thermos and Danny stands next to an actor tagged TechnusComputer. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Thermos")
	bool IsAtComputer(const APawn* Pawn) const;

	/** Lets Technus (only him) out of the thermos into Computer and sets the story flag TechnusInComputer. False if he is not in the thermos. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Thermos")
	bool ReleaseTechnusInto(APawn* Pawn, AActor* Computer);

	/** Story flags: he was let into a computer (this unlocks it) / he was sent back through the portal. */
	static const FName TechnusInComputerFlag;
	static const FName TechnusSentBackFlag;

private:
	void Scan();
	bool TryCapture(const APawn* Pawn);
	AActor* FindComputer(const APawn* Pawn) const;

	UFUNCTION()
	void HandleEnemyDestroyed(AActor* DestroyedActor);

	UPROPERTY()
	TArray<TSubclassOf<APawn>> Held;

	/** How many of the held ghosts were named ghosts (bosses): they pay more at the portal. */
	int32 HeldBosses = 0;

	TSet<TWeakObjectPtr<AActor>> Watched;
	TMap<TWeakObjectPtr<AActor>, double> BossFullHealth;
	FTimerHandle ScanTimer;
	double LastUse = -100.0;
	double LastFullLine = -100.0;
};
