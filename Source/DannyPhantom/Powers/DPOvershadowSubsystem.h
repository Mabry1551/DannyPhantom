#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DPOvershadowSubsystem.generated.h"

class ACharacter;
class UAnimationAsset;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;

/**
 * Overshadow: ghost Danny dives into a person and walks around as them.
 * Targets: townspeople, actors tagged "CanOvershadow", and actors carrying the current mission step's AllowOvershadowTag.
 * The player keeps driving Danny's own (hidden) character, so the camera and movement feel the same; the person is moved
 * along with him and plays their walk or idle loop. Ghost power drains while inside; he is thrown out when it runs low.
 * Console: DP.Overshadow 0/1, DP.UnlockOvershadow. Tuning: [DannyPhantom.Balance] OvershadowSeconds, OvershadowRange.
 */
UCLASS()
class DANNYPHANTOM_API UDPOvershadowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDPOvershadowSubsystem* Get(const UObject* WorldContextObject);

	/** True while Danny is inside someone (or diving in). */
	UFUNCTION(BlueprintPure, Category = "Danny Phantom|Overshadow", meta = (WorldContext = "WorldContextObject"))
	static bool IsOvershadowing(const UObject* WorldContextObject);

	/** True for the person Danny is inside. */
	static bool IsHost(const AActor* Actor);

	/** The Overshadow button: dive into the person in front, or leave the one he is in. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Overshadow")
	void ButtonPressed();

	/** Leave the person now. */
	UFUNCTION(BlueprintCallable, Category = "Danny Phantom|Overshadow")
	void Release();

	/** "<button>: Overshadow" / "<button>: Leave", or empty. */
	FText GetPrompt() const;

	/** The person Danny is inside, or null. */
	static AActor* GetHostActor(const UObject* WorldContextObject);

	/** The name in the host's "Owner:<Name>" tag (e.g. Paulina: her house opens for her), or None. */
	static FName GetHostOwner(const UObject* WorldContextObject);

	/** Going through a door while inside someone who lives somewhere: they come along into the next map. */
	void CarryHostThroughDoor();

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDPOvershadowSubsystem, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

private:
	enum class EState : uint8 { None, Entering, Inside };

	void StartOn(ACharacter* Player, AActor* Target);
	void ResumeCarry();
	FTimerHandle CarryTimer;

	ACharacter* GetDanny() const;
	bool CanStart(const ACharacter* Player) const;
	AActor* FindTarget(const ACharacter* Player) const;
	void FinishEntering();
	void HoldHost(float DeltaTime);
	void SetHostPose(bool bMoving);
	void SwapInput(bool bInside);
	void RestoreGlobal();

	EState State = EState::None;
	float StateTime = 0.f;
	float GlowTimer = 0.f;
	TWeakObjectPtr<ACharacter> Danny;
	TWeakObjectPtr<AActor> Host;
	FVector EnterFrom = FVector::ZeroVector;
	FVector MeshScale = FVector::OneVector;
	float HostHalf = 88.f;
	float SavedWalkSpeed = 0.f;
	bool bSavedSuppressed = false;
	bool bSuppressedByUs = false;
	bool bHostTicked = true;
	FName ReportTag;
	TWeakObjectPtr<UAnimationAsset> HostLoop;
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSub;
	TArray<TWeakObjectPtr<UInputMappingContext>> RemovedContexts;
	TWeakObjectPtr<UInputMappingContext> AddedContext;
	float Seconds = 30.f;
	float Range = 300.f;
};
