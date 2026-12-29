// DTETestArena.h
// Deep Tree Echo - code-built test arena
//
// A test "map" that needs no level asset: set ADTETestArenaGameMode as the
// game mode of any level (an empty one works) and press Play. It spawns:
//   - ADTETestArenaAgent: a pawn carrying UDeepTreeEchoCore, which senses the
//     target through the core's built-in sensing and moves from the core's
//     action preferences (bDriveOwnerMovement)
//   - ADTETestArenaTarget: a pawn the agent should approach; it respawns at a
//     random spot when reached
// The agent rewards the core each tick with dte::ComputeApproachReward, so
// the readout learns to steer toward the target from reward alone (see
// DeepTreeEcho/Testing/Benchmarks/ArenaApproachBenchmark.cpp for the headless
// version and expected learning rates).
//
// Copyright (c) 2026 Deep Tree Echo Project

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Math/RandomStream.h"
#include "RhythmTask.h"
#include "DTETestArena.generated.h"

class UDeepTreeEchoCore;
class UStaticMeshComponent;
class ADTETestArenaTarget;
class ADTETestArenaGameMode;

/**
 * The thing to approach. A pawn, so the core's built-in sensing (which looks
 * at nearby pawns) sees it.
 */
UCLASS(Blueprintable)
class DEEPTREEECHO_API ADTETestArenaTarget : public APawn
{
    GENERATED_BODY()

public:
    ADTETestArenaTarget();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE Arena")
    UStaticMeshComponent* Mesh;
};

/**
 * The learning agent: a floating pawn with UDeepTreeEchoCore. Each tick it
 * rewards the core for progress toward its target and reports reaches to
 * the game mode.
 */
UCLASS(Blueprintable)
class DEEPTREEECHO_API ADTETestArenaAgent : public ADefaultPawn
{
    GENERATED_BODY()

public:
    ADTETestArenaAgent();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE Arena")
    UDeepTreeEchoCore* Core;

    /** Target to approach; set by the game mode */
    UPROPERTY(BlueprintReadWrite, Category = "DTE Arena")
    ADTETestArenaTarget* Target = nullptr;

    /** Distance (cm) that counts as reaching the target */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena", meta = (ClampMin = "10.0"))
    float ReachRadius = 150.0f;

    /** Std of the exploration noise on the core's action outputs */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena", meta = (ClampMin = "0.0"))
    float ExplorationStd = 0.3f;

    /**
     * 0: the approach task. Above 0: the rhythm task, approaching for this
     * many ticks and then retreating for as many, on a beat given once per
     * cycle (Core/RhythmTask.h). A full cycle must stay under 48 ticks.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena", meta = (ClampMin = "0", ClampMax = "23"))
    int32 RhythmHalfCycle = 0;

    /** Targets reached since BeginPlay */
    UPROPERTY(BlueprintReadOnly, Category = "DTE Arena|Stats")
    int32 Reaches = 0;

    /** Exponential moving average of the per-tick reward (about 1000 ticks) */
    UPROPERTY(BlueprintReadOnly, Category = "DTE Arena|Stats")
    float RecentMeanReward = 0.0f;

    /** Ticks rewarded since BeginPlay */
    UPROPERTY(BlueprintReadOnly, Category = "DTE Arena|Stats")
    int64 RewardedTicks = 0;

    /** Forget the previous distance, e.g. after the target moved */
    void ResetProgress() { PrevDistance = -1.0f; }

private:
    float PrevDistance = -1.0f;
    dte::FRhythmTask Rhythm;

    /** Whether approaching was right (+1) or wrong (-1) for the last action */
    float PrevDirection = 1.0f;
};

/**
 * Builds the arena when play starts: one agent at the origin and one target
 * at a random spot within ArenaHalfSize. The player views from the agent and
 * has no pawn of their own, so the agent senses only the target.
 */
UCLASS(Blueprintable)
class DEEPTREEECHO_API ADTETestArenaGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ADTETestArenaGameMode();

    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    /** Half the side of the square the agent and target stay in (cm) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena", meta = (ClampMin = "200.0"))
    float ArenaHalfSize = 2000.0f;

    /** Height (cm) the agent and target sit at */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena")
    float ArenaHeight = 200.0f;

    /** Seed for target placement; 0 picks one from the clock */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena")
    int32 Seed = 1;

    /** Seconds between progress lines in the log (0 = off) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena", meta = (ClampMin = "0.0"))
    float LogInterval = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena")
    TSubclassOf<ADTETestArenaAgent> AgentClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE Arena")
    TSubclassOf<ADTETestArenaTarget> TargetClass;

    UPROPERTY(BlueprintReadOnly, Category = "DTE Arena")
    ADTETestArenaAgent* Agent = nullptr;

    UPROPERTY(BlueprintReadOnly, Category = "DTE Arena")
    ADTETestArenaTarget* Target = nullptr;

    /** Move the target to a new random spot (called when it is reached) */
    UFUNCTION(BlueprintCallable, Category = "DTE Arena")
    void RespawnTarget();

    /** Keep a location inside the arena square */
    FVector ClampToArena(const FVector& Location) const;

private:
    FRandomStream Random;
    float LogTimer = 0.0f;
    int32 ReachesAtLastLog = 0;
};
