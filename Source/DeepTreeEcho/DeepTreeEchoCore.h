#pragma once

/**
 * Deep Tree Echo Core - Unified Cognitive Architecture
 * 
 * Central integration point for the Deep Tree Echo cognitive system.
 * Combines:
 * - Hypergraph Memory Space (declarative, procedural, episodic, intentional)
 * - Echo State Networks (reservoir computing, temporal patterns)
 * - P-System Membranes (nested execution contexts)
 * - Recursive Mutual Awareness (3 concurrent consciousness streams)
 * - 4E Embodied Cognition (embodied, embedded, enacted, extended)
 * 
 * Architecture follows OEIS A000081 (rooted trees) for nested shell structure:
 * - 1 nest -> 1 term
 * - 2 nests -> 2 terms
 * - 3 nests -> 4 terms
 * - 4 nests -> 9 terms
 */

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DeepTreeEchoCore.generated.h"

// Forward declarations
class UDeepTreeEchoCognitiveCore;
class UDeepTreeEchoReservoir;
class URecursiveMutualAwarenessSystem;
class UHypergraphMemorySystem;
class UDNABodySchemaBinding;
class UCognitiveCycleManager;
class UEchoSelfIntegration;
class UAutognosisSystem;
class UToroidalCognitiveAdapter;
class UHypergraphBridgeAdapter;
class UEchoSpaceMemoryBridge;
class FAutonomyPipeline;

/** Broadcast each tick with the autonomy pipeline's action preferences (16 values) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDTEActionIntent, const TArray<float>&, ActionPreferences);

/**
 * Cognitive Mode - Current processing mode of the system
 */
UENUM(BlueprintType)
enum class ECognitiveMode : uint8
{
    /** Reactive - Immediate stimulus-response */
    Reactive UMETA(DisplayName = "Reactive"),
    
    /** Deliberative - Planned, goal-directed */
    Deliberative UMETA(DisplayName = "Deliberative"),
    
    /** Reflective - Meta-cognitive, self-aware */
    Reflective UMETA(DisplayName = "Reflective"),
    
    /** Creative - Novel pattern generation */
    Creative UMETA(DisplayName = "Creative"),
    
    /** Integrative - Cross-modal synthesis */
    Integrative UMETA(DisplayName = "Integrative")
};

/**
 * 4E Cognition State - Embodied, Embedded, Enacted, Extended
 */
USTRUCT(BlueprintType)
struct F4ECognitionState
{
    GENERATED_BODY()

    // ========================================
    // EMBODIED - Body-based cognition
    // ========================================

    /** Proprioceptive state (body position awareness) */
    UPROPERTY(BlueprintReadWrite)
    TArray<float> ProprioceptiveState;

    /** Interoceptive state (internal body sensing) */
    UPROPERTY(BlueprintReadWrite)
    TArray<float> InteroceptiveState;

    /** Motor readiness (action preparation) */
    UPROPERTY(BlueprintReadWrite)
    float MotorReadiness = 0.5f;

    /** Somatic markers (emotional body states) */
    UPROPERTY(BlueprintReadWrite)
    TMap<FString, float> SomaticMarkers;

    // ========================================
    // EMBEDDED - Environmental coupling
    // ========================================

    /** Environmental affordances detected */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> DetectedAffordances;

    /** Current niche (environmental context) */
    UPROPERTY(BlueprintReadWrite)
    FString CurrentNiche;

    /** Environmental salience map */
    UPROPERTY(BlueprintReadWrite)
    TMap<FString, float> SalienceMap;

    /** Coupling strength with environment */
    UPROPERTY(BlueprintReadWrite)
    float EnvironmentCoupling = 0.5f;

    // ========================================
    // ENACTED - Action-perception loops
    // ========================================

    /** Current sensorimotor contingencies */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> SensorimotorContingencies;

    /** Active inference predictions */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> ActiveInferencePredictions;

    /** Prediction errors */
    UPROPERTY(BlueprintReadWrite)
    TArray<float> PredictionErrors;

    /** Enactive engagement level */
    UPROPERTY(BlueprintReadWrite)
    float EnactiveEngagement = 0.5f;

    // ========================================
    // EXTENDED - Cognitive scaffolding
    // ========================================

    /** External memory references */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> ExternalMemoryRefs;

    /** Tool use state */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> ActiveTools;

    /** Social cognitive extensions */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> SocialExtensions;

    /** Extension integration level */
    UPROPERTY(BlueprintReadWrite)
    float ExtensionIntegration = 0.5f;
};

/**
 * Relevance Realization State - Attention and salience
 */
USTRUCT(BlueprintType)
struct FRelevanceRealizationState
{
    GENERATED_BODY()

    /** Current relevance frame */
    UPROPERTY(BlueprintReadWrite)
    FString RelevanceFrame;

    /** Attention allocation (what to focus on) */
    UPROPERTY(BlueprintReadWrite)
    TMap<FString, float> AttentionAllocation;

    /** Salience landscape (what stands out) */
    UPROPERTY(BlueprintReadWrite)
    TMap<FString, float> SalienceLandscape;

    /** Framing constraints */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> FramingConstraints;

    /** Relevance coherence (how well-integrated) */
    UPROPERTY(BlueprintReadWrite)
    float RelevanceCoherence = 0.5f;

    /** Pivotal step flag (at relevance realization moment) */
    UPROPERTY(BlueprintReadWrite)
    bool bIsPivotalStep = false;
};

/**
 * Gestalt State - Holistic pattern perception
 */
USTRUCT(BlueprintType)
struct FGestaltState
{
    GENERATED_BODY()

    /** Current gestalt (overall pattern) */
    UPROPERTY(BlueprintReadWrite)
    FString CurrentGestalt;

    /** Figure-ground separation */
    UPROPERTY(BlueprintReadWrite)
    FString Figure;

    UPROPERTY(BlueprintReadWrite)
    FString Ground;

    /** Gestalt principles active */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> ActivePrinciples;

    /** Pattern completion predictions */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> CompletionPredictions;

    /** Gestalt coherence */
    UPROPERTY(BlueprintReadWrite)
    float GestaltCoherence = 0.5f;
};

/**
 * Deep Tree Echo Core Component
 * Main integration point for the cognitive architecture
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DEEPTREEECHO_API UDeepTreeEchoCore : public UActorComponent
{
    GENERATED_BODY()

public:
    UDeepTreeEchoCore();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // ========================================
    // CONFIGURATION
    // ========================================

    /** Enable full cognitive processing */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bEnableCognitiveProcessing = true;

    /** Enable 4E embodied cognition */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bEnable4ECognition = true;

    /** Enable relevance realization */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bEnableRelevanceRealization = true;

    /** Enable hypergraph memory integration */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bEnableMemoryIntegration = true;

    /** Enable DNA body schema binding */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bEnableBodySchemaBinding = true;

    /** Drive FAutonomyPipeline + EchoSelf from this component's tick */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bEnableAutonomyPipeline = true;

    /** Level5 identity backup every N autonomy cycles (not a rival core) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config", meta = (ClampMin = "1"))
    int32 Level5PulseInterval = 1000;

    /** Level6 recursive layer every N echobeat cycles (not a rival core) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config", meta = (ClampMin = "1"))
    int32 Level6PulseInterval = 12;

    /**
     * Create any of the six core subsystems (cognitive core, reservoir,
     * mutual awareness, hypergraph memory, body schema binding, cycle
     * manager) that the owning actor does not already have
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config")
    bool bCreateMissingSubsystems = true;

    /**
     * When no ProcessSensoryInput call arrived this tick, feed the pipeline
     * the owner's own motion and the nearest pawns within SenseRadius
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Sensing")
    bool bSenseEnvironment = true;

    /** Distance (cm) within which other pawns are sensed */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Sensing", meta = (ClampMin = "100.0"))
    float SenseRadius = 5000.0f;

    /** Speed (cm/s) that encodes as 1.0 in the self-motion inputs */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Sensing", meta = (ClampMin = "1.0"))
    float SenseMaxSpeed = 600.0f;

    /**
     * Std of the exploration noise added to the pipeline's action outputs.
     * Reward-only learning of actions needs this above 0. Read at initialization.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Learning", meta = (ClampMin = "0.0"))
    float ActionExplorationStd = 0.0f;

    /** Step size of action learning from reward. Read at initialization. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Learning", meta = (ClampMin = "0.0"))
    float ActionLearningRate = 0.01f;

    /**
     * Give the agent a sense of phase: nested oscillators, started by
     * SignalBeat, that let it learn different actions for different moments
     * of a beat. Use a lower ActionLearningRate (about 0.001) with it. Read
     * at initialization.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Learning")
    bool bFollowBeat = false;

    /**
     * Experimental: with bFollowBeat, use the time crystal neuron's full
     * [3,4,3,3] structure instead of the simple oscillators. Slower and less
     * reliable in tests so far. Read at initialization.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, AdvancedDisplay, Category = "DeepTreeEcho|Learning", meta = (EditCondition = "bFollowBeat"))
    bool bUseTimeCrystalStructure = false;

    /**
     * Prototype: limited energy for acting and learning. The agent tires when
     * it moves or learns, and saves energy when it runs low, so it moves more
     * slowly. Scales OnActionIntent's actions too. Read at initialization.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Energy")
    bool bUseEnergyBudget = false;

    /**
     * Move the owning pawn from action preferences 0 (forward) and 1 (right)
     * through AddMovementInput. Off by default: game code usually binds
     * OnActionIntent instead.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Action")
    bool bDriveOwnerMovement = false;

    /** Fired every pipeline tick with the action preferences */
    UPROPERTY(BlueprintAssignable, Category = "DeepTreeEcho|Action")
    FOnDTEActionIntent OnActionIntent;

    /** 12-step cognitive cycle duration */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeepTreeEcho|Config", meta = (ClampMin = "1.0", ClampMax = "60.0"))
    float CycleDuration = 12.0f;

    // ========================================
    // COMPONENT REFERENCES
    // ========================================

    /** Reference to Cognitive Core component */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Components")
    UDeepTreeEchoCognitiveCore* CognitiveCore;

    /** Reference to Reservoir component */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Components")
    UDeepTreeEchoReservoir* ReservoirSystem;

    /** Reference to Mutual Awareness component */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Components")
    URecursiveMutualAwarenessSystem* MutualAwarenessSystem;

    /** Reference to Hypergraph Memory System */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Components")
    UHypergraphMemorySystem* MemorySystem;

    /** Reference to DNA Body Schema Binding */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Components")
    UDNABodySchemaBinding* BodySchemaBinding;

    /** 12-step / 3-stream clock (found on owner if present) */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Components")
    UCognitiveCycleManager* CycleManager;

    /** EchoSelf metrics + resonance (driven from Core, not a solo tick) */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Self")
    UEchoSelfIntegration* EchoSelf;

    /** Blueprint wrapper around canonical FIntrospectionNode autognosis */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Self")
    UAutognosisSystem* Autognosis;

    /** Toroidal hemispheres synced to echobeat phase */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Self")
    UToroidalCognitiveAdapter* Toroidal;

    /** In-process hypergraph of CoreSelf identity tuples */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Self")
    UHypergraphBridgeAdapter* HypergraphBridge;

    /** In-process identity snapshot memory (no pgvector) */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|Self")
    UEchoSpaceMemoryBridge* EchoSpace;

    // ========================================
    // COGNITIVE STATE
    // ========================================

    /** Current cognitive mode */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    ECognitiveMode CurrentMode = ECognitiveMode::Reactive;

    /** 4E cognition state */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    F4ECognitionState CognitionState4E;

    /** Relevance realization state */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    FRelevanceRealizationState RelevanceState;

    /** Gestalt state */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    FGestaltState GestaltState;

    /** Current cycle step (1-12) */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    int32 CurrentCycleStep = 1;

    /** Current nesting level (1-4) */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    int32 CurrentNestingLevel = 1;

    /** Action preferences from the most recent pipeline tick (16 values) */
    UPROPERTY(BlueprintReadOnly, Category = "DeepTreeEcho|State")
    TArray<float> LastActionPreferences;

    // ========================================
    // PUBLIC API - CORE OPERATIONS
    // ========================================

    /** Initialize the Deep Tree Echo system */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho")
    void InitializeSystem();

    /** Has InitializeSystem() completed? Guards against redundant re-initialization. */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho")
    bool IsSystemInitialized() const { return bIsInitialized; }

    /** Process sensory input through the cognitive architecture */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho")
    void ProcessSensoryInput(const TArray<float>& SensoryData, const FString& Modality);

    /** Generate action output */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho")
    TArray<float> GenerateActionOutput();

    /** Set cognitive mode */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho")
    void SetCognitiveMode(ECognitiveMode NewMode);

    /**
     * Reward the autonomy pipeline for its most recent output. The readout
     * learns from it: emotion outputs learn to anticipate the appraisal, and
     * action outputs learn when exploration is enabled in the pipeline config.
     */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Learning")
    void ReceiveReward(float Reward);

    /**
     * Name the agent's current task or situation (0 to 15). Each keeps its own
     * action weights, so learning one does not erase another. Call it when
     * the task changes in a way the agent cannot sense.
     */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Learning")
    void SetTaskContext(int32 Context);

    /** Let the agent sense a beat on its next pipeline tick (see bFollowBeat) */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Learning")
    void SignalBeat() { bBeatPending = true; }

    /** Energy left, as an ATP/ADP ratio: 5 rested (or no budget), 2 low, 1 exhausted */
    UFUNCTION(BlueprintPure, Category = "DeepTreeEcho|Energy")
    float GetEnergyRatio() const;

    // ========================================
    // PUBLIC API - 4E COGNITION
    // ========================================

    /** Update embodied state */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|4E")
    void UpdateEmbodiedState(const TArray<float>& ProprioceptiveData, const TArray<float>& InteroceptiveData);

    /** Update embedded state (environmental coupling) */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|4E")
    void UpdateEmbeddedState(const TArray<FString>& Affordances, const FString& Niche);

    /** Update enacted state (sensorimotor loops) */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|4E")
    void UpdateEnactedState(const TArray<FString>& Contingencies, const TArray<float>& PredictionErrors);

    /** Update extended state (cognitive scaffolding) */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|4E")
    void UpdateExtendedState(const TArray<FString>& ExternalMemory, const TArray<FString>& Tools);

    /** Get 4E integration score */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|4E")
    float Get4EIntegrationScore() const;

    // ========================================
    // PUBLIC API - RELEVANCE REALIZATION
    // ========================================

    /** Update relevance frame */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Relevance")
    void UpdateRelevanceFrame(const FString& Frame, const TArray<FString>& Constraints);

    /** Allocate attention */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Relevance")
    void AllocateAttention(const FString& Target, float Weight);

    /** Update salience landscape */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Relevance")
    void UpdateSalienceLandscape(const TMap<FString, float>& SalienceUpdates);

    /** Check if at pivotal relevance realization step */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Relevance")
    bool IsPivotalRelevanceStep() const;

    // ========================================
    // PUBLIC API - GESTALT PROCESSING
    // ========================================

    /** Update gestalt perception */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Gestalt")
    void UpdateGestalt(const FString& Gestalt, const FString& Figure, const FString& Ground);

    /** Apply gestalt principle */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Gestalt")
    void ApplyGestaltPrinciple(const FString& Principle);

    /** Get gestalt coherence */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Gestalt")
    float GetGestaltCoherence() const;

    // ========================================
    // PUBLIC API - MEMORY INTEGRATION
    // ========================================

    /** Store experience in episodic memory */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Memory")
    int64 StoreEpisodicMemory(const FString& Label, const TArray<float>& Embedding);

    /** Retrieve memories by similarity */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Memory")
    TArray<int64> RetrieveSimilarMemories(const TArray<float>& QueryEmbedding, float Threshold = 0.5f);

    /** Create belief in intentional memory */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Memory")
    int64 CreateBelief(const FString& Proposition, float Confidence = 0.7f);

    /** Create desire/goal in intentional memory */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Memory")
    int64 CreateDesire(const FString& Goal, float Priority = 0.5f);

    /** Trigger memory consolidation */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Memory")
    void TriggerMemoryConsolidation();

    // ========================================
    // PUBLIC API - BODY SCHEMA
    // ========================================

    /** Get proprioceptive vector from body schema */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|BodySchema")
    TArray<float> GetBodyProprioceptiveState();

    /** Sync body schema to embodied cognition */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|BodySchema")
    void SyncBodySchemaToEmbodiedCognition();

    // ========================================
    // PUBLIC API - CYCLE MANAGEMENT
    // ========================================

    /** Get current cycle step (1-12) */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Cycle")
    int32 GetCurrentCycleStep() const { return CurrentCycleStep; }

    /** Get current nesting level (1-4) */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Cycle")
    int32 GetCurrentNestingLevel() const { return CurrentNestingLevel; }

    /** Is this an expressive mode step (7 of 12)? */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Cycle")
    bool IsExpressiveStep() const;

    /** Is this a reflective mode step (5 of 12)? */
    UFUNCTION(BlueprintCallable, Category = "DeepTreeEcho|Cycle")
    bool IsReflectiveStep() const;

protected:
    virtual void BeginPlay() override;
    virtual void BeginDestroy() override;

private:
    // ========================================
    // INTERNAL STATE
    // ========================================

    /** Cycle timer */
    float CycleTimer = 0.0f;

    /** System initialized flag */
    bool bIsInitialized = false;

    FAutonomyPipeline* AutonomyLoop = nullptr;
    TArray<float> LastSensoryInput;
    int32 AutonomyCycleCounter = 0;

    /** Cycle step whose per-step work last ran (0 = none yet) */
    int32 LastProcessedStep = 0;

    /** Set by ProcessSensoryInput; cleared after each pipeline tick */
    bool bExternalInputThisTick = false;

    /** Set by SignalBeat; cleared after each pipeline tick */
    bool bBeatPending = false;

    // ========================================
    // INTERNAL METHODS
    // ========================================

    /** Update cognitive cycle */
    void UpdateCognitiveLoop(float DeltaTime);

    /** Process at current nesting level */
    void ProcessAtNestingLevel(int32 Level);

    /** Compute nesting level from cycle step */
    int32 ComputeNestingLevel(int32 Step) const;

    /** Integrate 4E components */
    void Integrate4EComponents();

    /** Update relevance realization */
    void UpdateRelevanceRealization();

    /** Update gestalt processing */
    void UpdateGestaltProcessing();

    /** Update memory integration */
    void UpdateMemoryIntegration();

    /** Update body schema synchronization */
    void UpdateBodySchemaSync();

    /** Find and cache component references */
    void FindComponentReferences();
    void TickAutonomyPipeline(float DeltaTime);

    /** Create and register the subsystems FindComponentReferences did not find */
    void CreateMissingSubsystems();

    /** Fill LastSensoryInput from the owner's motion and nearby pawns */
    void SenseEnvironment();

    /** Publish the pipeline's action preferences and optionally move the owner */
    void ApplyActionOutput(const TArray<float>& Actions);
};
