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
 * Targets: anyone. Townspeople, story characters and every other character in the level who is a person (not a ghost or
 * a boss). An actor tagged "NoOvershadow" is never a target; one tagged "CanOvershadow", or carrying the current mission
 * step's AllowOvershadowTag, always is. DP.OvershadowAnyone 0 goes back to townspeople and tagged actors only.
 * The player keeps driving Danny's own (hidden) character, so the camera and movement feel the same; the person is moved
 * along with him and plays their walk or idle loop. Ghost power drains while inside; he is thrown out when it runs low.
 * Whenever he is thrown out without pressing the button, the log says why and a short line on screen tells the player.
 * Console: DP.Overshadow 0/1, DP.OvershadowAnyone 0/1, DP.UnlockOvershadow. Tuning: [DannyPhantom.Balance] OvershadowSeconds, OvershadowRange.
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
	/** Out of the person for a reason other than the button: says why in the log and, if Tip is not empty, on screen. */
	void ThrowOut(const TCHAR* Why, const FText& Tip);

	EState State = EState::None;
	float StateTime = 0.f;
	float GlowTimer = 0.f;
	float InsideTime = 0.f;        // seconds since he got inside
	float TroubleTime = 0.f;       // how long a reason to throw him out has lasted
	TWeakObjectPtr<ACharacter> Danny;
	TWeakObjectPtr<AActor> Host;
	FVector EnterFrom = FVector::ZeroVector;
	FVector MeshScale = FVector::OneVector;
	float HostHalf = 88.f;
	float SavedWalkSpeed = 0.f;
	bool bHoldingPowers = false;
	bool bHostTicked = true;
	FName ReportTag;
	TWeakObjectPtr<UAnimationAsset> HostLoop;
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSub;
	TArray<TWeakObjectPtr<UInputMappingContext>> RemovedContexts;
	TWeakObjectPtr<UInputMappingContext> AddedContext;
	float Seconds = 30.f;
	float Range = 300.f;
};
