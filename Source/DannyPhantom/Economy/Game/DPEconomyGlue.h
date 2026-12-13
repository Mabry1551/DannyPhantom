#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Economy/EcoTypes.h"
#include "DPEconomyGlue.generated.h"

/**
 * The game-specific half of the economy: it tells the generic wallet and shops what each item effect means in THIS
 * game, shows money on this game's HUD, and re-applies lasting upgrades after a load.
 *
 * Effect names understood here:
 *   Health            restore Amount health (refused at full health)
 *   ThermosReach      thermos reaches Amount cm further, per purchase
 *   CaptureThreshold  named ghosts can be captured Amount earlier (0.05 = at 25% instead of 20%), per purchase
 *   Armour            every hit hurts Amount less (0.1 = 10% less), per purchase
 *   StoryFlag         sets the story flag named in Param (used as the hook for outfits)
 */
UCLASS()
class DANNYPHANTOM_API UDPEconomyGlue : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	FText CanBuy(const FEcoShopItem& Item) const;
	void Apply(const FEcoShopItem& Item);
	bool HasFlag(FName Flag) const;
	void ApplyUpgrades();
	bool Tick(float DeltaTime);

	UFUNCTION()
	void HandleMoneyChanged(int32 NewAmount, int32 Change, FText Reason);

	class APawn* GetPlayer() const;

	FTSTicker::FDelegateHandle TickHandle;
};
