#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DPStealthSubsystem.generated.h"

/**
 * Invisibility that ghosts respect. While Danny is invisible the ordinary ghosts lose him: their behaviour tree is
 * paused and they drift about searching near the spot where he vanished. When he reappears they carry on.
 * (Bosses decide for themselves what to do about an invisible Danny.)
 */
UCLASS()
class DANNYPHANTOM_API UDPStealthSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UDPStealthSubsystem* Get(const UObject* WorldContextObject);

	/** True while Danny is invisible. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Stealth")
	bool IsPlayerHidden() const { return bHidden; }

	/** Where he was when he vanished. */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Stealth")
	FVector GetLastKnownLocation() const { return LastKnown; }

	/** Makes Danny visible again (if he is invisible) and stops him vanishing again for a few seconds. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Stealth")
	void ForceVisible(float CooldownSeconds = 6.f);

	/** How far from the last known spot the ghosts search (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Danny Phantom|Stealth")
	float SearchRadius = 700.f;

private:
	void Update();

	FTimerHandle UpdateTimer;
	bool bHidden = false;
	FVector LastKnown = FVector::ZeroVector;
	TMap<TWeakObjectPtr<class APawn>, float> Searching;          // ghost -> seconds until its next search step
};
