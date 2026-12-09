#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DPCitizens.generated.h"

class ADPCitizenPath;
class UAnimationAsset;
class UCapsuleComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class USplineComponent;

/** One townsperson walking along a DPCitizenPath. Spawned by the path; not placed by hand. */
UCLASS(Blueprintable, NotPlaceable)
class DANNYPHANTOM_API ADPCitizen : public AActor
{
	GENERATED_BODY()

public:
	ADPCitizen();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Citizen")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Citizen")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	void Setup(ADPCitizenPath* InPath, float InDistance, int32 InDirection, float InSpeed, float InSide);

	virtual void Tick(float DeltaSeconds) override;

private:
	void PlayLoop(UAnimationAsset* Anim);
	void Place(bool bSnapTurn);

	TWeakObjectPtr<ADPCitizenPath> Path;
	float Distance = 0.f;
	float Speed = 110.f;
	float Side = 0.f;
	int32 Direction = 1;
	float PauseLeft = 0.f;
	float NextPause = 10.f;
	bool bSleeping = false;
	bool bFled = false;
	float ScaredFor = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> CurrentLoop;
};

/**
 * A walking route for townspeople. Draw the route with the spline, set how many people use it, and they walk it
 * back and forth (or round and round if the spline is a closed loop), stopping now and then.
 * People are only shown and moved while the player is within Active Distance.
 */
UCLASS()
class DANNYPHANTOM_API ADPCitizenPath : public AActor
{
	GENERATED_BODY()

public:
	ADPCitizenPath();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Citizens")
	TObjectPtr<USplineComponent> Spline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens", meta = (ClampMin = "0"))
	int32 CitizenCount = 3;

	/**
	 * The kinds of people on this route (Blueprint children of DP Citizen, each with its own mesh and materials).
	 * One is picked at random for each person. Leave empty to use the plain Meshes list below.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	TArray<TSubclassOf<ADPCitizen>> CitizenClasses;

	/** One is picked at random for each person (only for people whose Blueprint has no mesh of its own). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	TArray<TObjectPtr<USkeletalMesh>> Meshes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	TObjectPtr<UAnimationAsset> WalkAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	TObjectPtr<UAnimationAsset> IdleAnimation;

	/** Used while panicking (optional; the walk animation is used if empty). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	TObjectPtr<UAnimationAsset> RunAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	float MeshScale = 1.f;

	/** Turn of the mesh so it faces forward (-90 for meshes that face +Y). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	float MeshYaw = -90.f;

	/** Each person is scaled by a random amount up to this much either way (0.06 = 6 percent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look", meta = (ClampMin = "0", ClampMax = "0.3"))
	float SizeVariation = 0.06f;

	/** Colours picked at random and set on the material parameter below (does nothing if the material has no such parameter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	TArray<FLinearColor> Tints;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Look")
	FName TintParameter = TEXT("Tint");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Walking", meta = (ClampMin = "10"))
	float WalkSpeedMin = 95.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Walking", meta = (ClampMin = "10"))
	float WalkSpeedMax = 135.f;

	/** People keep this far to their right of the route, so two walking opposite ways pass each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Walking")
	float KeepRight = 45.f;

	/** Seconds between stops (picked at random between these). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Walking")
	FVector2D PauseEvery = FVector2D(10.f, 30.f);

	/** How long a stop lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Walking")
	FVector2D PauseFor = FVector2D(2.f, 6.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens", meta = (ClampMin = "1000"))
	float ActiveDistance = 9000.f;

	/** If not empty, these people are only around while one of these missions is running (e.g. M5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	TArray<FName> ShowOnlyDuringMissions;

	/** These people are away while one of these missions is running. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	TArray<FName> HideDuringMissions;

	/** A crowd: they stand spread along the route instead of walking it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	bool bStandStill = false;

	/** Most walkers step out of shot during cutscenes; a crowd that belongs in the scene stays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	bool bStayDuringCutscenes = false;

	/** While standing, they face the actor with this tag (e.g. the stage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	FName FaceTag;

	/** When this story flag is set they run to the actor tagged Flee To Tag and are gone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	FName FleeOnStoryFlag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	FName FleeToTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	float FleeSpeed = 430.f;

	/** They run when they see Danny in ghost form, until the story flag below is set. Crowds that stand still do not react. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	bool bScaredOfGhosts = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	FName GhostsWelcomeFlag = TEXT("TownTrustsPhantom");

	/** How close ghost Danny has to be to scare them (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Citizens|Story")
	float ScareDistance = 1000.f;

	bool bGhostAbout = false;

	/** Worked out a few times a second by the route. */
	bool bAwayForStory = false;
	bool bFleeing = false;
	FVector FleeGoal = FVector::ZeroVector;
	FVector FacePoint = FVector::ZeroVector;
	bool bHaveFacePoint = false;

	/** Later: makes everyone on this route run (for when ghosts take over the zone). */
	UFUNCTION(BlueprintCallable, Category = "Citizens")
	void SetPanic(bool bInPanic) { bPanic = bInPanic; }

	UFUNCTION(BlueprintPure, Category = "Citizens")
	bool IsPanicking() const { return bPanic; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool bPanic = false;
	void UpdateStory();
	FTimerHandle StoryTimer;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADPCitizen>> Spawned;
};
