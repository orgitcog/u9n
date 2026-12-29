// DTETestArena.cpp
// Deep Tree Echo - code-built test arena (see DTETestArena.h)

#include "DTETestArena.h"
#include "DeepTreeEchoCore.h"
#include "ApproachReward.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

// ============================================================================
// Target
// ============================================================================

ADTETestArenaTarget::ADTETestArenaTarget()
{
    PrimaryActorTick.bCanEverTick = false;
    AutoPossessAI = EAutoPossessAI::Disabled;

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    RootComponent = Mesh;
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
    {
        Mesh->SetStaticMesh(Cube.Object);
    }
}

// ============================================================================
// Agent
// ============================================================================

ADTETestArenaAgent::ADTETestArenaAgent()
{
    PrimaryActorTick.bCanEverTick = true;

    // An AI controller makes UFloatingPawnMovement apply the core's
    // AddMovementInput calls (it only consumes input from a local controller)
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    Core = CreateDefaultSubobject<UDeepTreeEchoCore>(TEXT("DeepTreeEchoCore"));
    Core->bDriveOwnerMovement = true;
    Core->bSenseEnvironment = true;
    Core->SenseRadius = 10000.0f;

    if (UFloatingPawnMovement* Move = Cast<UFloatingPawnMovement>(GetMovementComponent()))
    {
        // Near-instant response, so each reward credits the action just taken
        Move->MaxSpeed = 600.0f;
        Move->Acceleration = 100000.0f;
        Move->Deceleration = 100000.0f;
    }
    if (GetCollisionComponent())
    {
        GetCollisionComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void ADTETestArenaAgent::BeginPlay()
{
    if (Core)
    {
        // Read by the core when it initializes the pipeline in its BeginPlay
        Core->ActionExplorationStd = ExplorationStd;
        if (RhythmHalfCycle > 0)
        {
            Core->bFollowBeat = true;
            Core->ActionLearningRate = 0.001f;
        }
    }

    Rhythm = dte::FRhythmTask(RhythmHalfCycle);

    Super::BeginPlay();

    // Per frame: this actor rewards the last action, then the core picks the
    // next action, then the movement component applies it.
    if (Core)
    {
        Core->PrimaryComponentTick.TickInterval = 0.0f;
        Core->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);
        if (UPawnMovementComponent* Move = GetMovementComponent())
        {
            Move->PrimaryComponentTick.AddPrerequisite(Core, Core->PrimaryComponentTick);
        }
    }
}

void ADTETestArenaAgent::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    ADTETestArenaGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ADTETestArenaGameMode>() : nullptr;
    if (Mode)
    {
        const FVector Clamped = Mode->ClampToArena(GetActorLocation());
        if (!Clamped.Equals(GetActorLocation()))
        {
            SetActorLocation(Clamped);
        }
    }

    if (!Core || !Target || DeltaSeconds <= 0.0f)
    {
        return;
    }

    const float Distance = static_cast<float>(FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()));
    const UPawnMovementComponent* Move = GetMovementComponent();
    const float MaxSpeed = Move ? Move->GetMaxSpeed() : 600.0f;

    const float Reward = PrevDirection * dte::ComputeApproachReward(PrevDistance, Distance, MaxSpeed * DeltaSeconds);
    if (PrevDistance >= 0.0f)
    {
        Core->ReceiveReward(Reward);
        ++RewardedTicks;
        RecentMeanReward += (Reward - RecentMeanReward) * 0.001f;
    }

    if (Distance < ReachRadius)
    {
        ++Reaches;
        ResetProgress();
        if (Mode)
        {
            Mode->RespawnTarget();
        }
    }
    else
    {
        PrevDistance = Distance;
    }

    // The core acts next: tell it about the beat, and remember what the
    // rhythm wants of that action
    if (Rhythm.IsBeat())
    {
        Core->SignalBeat();
    }
    PrevDirection = Rhythm.Direction();
    Rhythm.Advance();
}

// ============================================================================
// Game mode
// ============================================================================

ADTETestArenaGameMode::ADTETestArenaGameMode()
{
    PrimaryActorTick.bCanEverTick = true;

    // No player pawn: it would be one more pawn for the agent to sense
    DefaultPawnClass = nullptr;
    AgentClass = ADTETestArenaAgent::StaticClass();
    TargetClass = ADTETestArenaTarget::StaticClass();
}

void ADTETestArenaGameMode::StartPlay()
{
    Super::StartPlay();

    if (Seed != 0)
    {
        Random.Initialize(Seed);
    }
    else
    {
        Random.GenerateNewSeed();
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    Target = World->SpawnActor<ADTETestArenaTarget>(
        TargetClass ? *TargetClass : ADTETestArenaTarget::StaticClass(),
        FVector(0.0f, 0.0f, ArenaHeight), FRotator::ZeroRotator, Params);
    RespawnTarget();

    Agent = World->SpawnActor<ADTETestArenaAgent>(
        AgentClass ? *AgentClass : ADTETestArenaAgent::StaticClass(),
        FVector(0.0f, 0.0f, ArenaHeight), FRotator::ZeroRotator, Params);
    if (Agent)
    {
        Agent->Target = Target;
    }

    if (APlayerController* PC = World->GetFirstPlayerController())
    {
        if (Agent)
        {
            PC->SetViewTarget(Agent);
        }
    }

    UE_LOG(LogTemp, Log, TEXT("DTE Arena: agent and target spawned (arena %.0f cm square, seed %d)"),
        2.0f * ArenaHalfSize, Seed);
}

void ADTETestArenaGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (LogInterval <= 0.0f || !Agent)
    {
        return;
    }

    LogTimer += DeltaSeconds;
    if (LogTimer >= LogInterval)
    {
        const int32 NewReaches = Agent->Reaches - ReachesAtLastLog;
        UE_LOG(LogTemp, Log,
            TEXT("DTE Arena: %d reaches in the last %.0fs (%d total), recent mean reward %.3f, %lld rewarded ticks"),
            NewReaches, LogTimer, Agent->Reaches, Agent->RecentMeanReward, Agent->RewardedTicks);
        ReachesAtLastLog = Agent->Reaches;
        LogTimer = 0.0f;
    }
}

void ADTETestArenaGameMode::RespawnTarget()
{
    if (!Target)
    {
        return;
    }
    const FVector Location(
        Random.FRandRange(-ArenaHalfSize, ArenaHalfSize),
        Random.FRandRange(-ArenaHalfSize, ArenaHalfSize),
        ArenaHeight);
    Target->SetActorLocation(Location);
    if (Agent)
    {
        Agent->ResetProgress();
    }
}

FVector ADTETestArenaGameMode::ClampToArena(const FVector& Location) const
{
    return FVector(
        FMath::Clamp(Location.X, -static_cast<double>(ArenaHalfSize), static_cast<double>(ArenaHalfSize)),
        FMath::Clamp(Location.Y, -static_cast<double>(ArenaHalfSize), static_cast<double>(ArenaHalfSize)),
        static_cast<double>(ArenaHeight));
}
