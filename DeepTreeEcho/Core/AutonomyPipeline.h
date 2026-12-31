#pragma once
// ═══════════════════════════════════════════════════════════════════════════
// AutonomyPipeline — Master Orchestrator for DTE Cognitive Architecture
// Wires all subsystems into a single coherent cognitive loop:
//   IonCognitiveShell → Echobeats → AAR(Reservoir, Readout) → Introspection
//   → SomaticDecision → HumorEngine → Membrane → PersonaBackup
//
// Implements the 6-level autonomy hierarchy:
//   L0: Reactive (stimulus-response)
//   L1: Deliberative (plan-then-act)
//   L2: Reflective (monitor-and-adjust)
//   L3: Self-Modifying (change own parameters)
//   L4: Self-Improving (change own architecture)
//   L5: True Autonomy (self-directed evolution)
// ═══════════════════════════════════════════════════════════════════════════
#include "CoreMinimal.h"
#include "Reservoir/NanEcho/DteNodes/EchoReservoirNode.h"
#include "Reservoir/NanEcho/DteNodes/CognitiveReadoutNode.h"
#include "Reservoir/NanEcho/DteNodes/AARRelationNode.h"
#include "Reservoir/NanEcho/DteNodes/EchobeatNode.h"
#include "Reservoir/NanEcho/DteNodes/TimeCrystalNode.h"
#include "Reservoir/NanEcho/DteNodes/IntrospectionNode.h"
#include "Reservoir/NanEcho/DteNodes/MembraneNode.h"
#include "Streams/IonDevice/IonCognitiveShell.h"
#include "Self/Persona/Humor/DTEHumorEngine.h"
#include "Self/Persona/SomaticDecisionEngine.h"
#include "Self/Persona/Backup/IdentityCoreMLP.h"
#include "Self/Persona/Backup/PersonaBackupRestore.h"
#include "Self/CoreSelfEngine.h"
#include "Core/EnergyBudget.h"
#include <Eigen/Dense>
#include <random>

/** Autonomy level of the DTE system */
enum class EAutonomyLevel : uint8
{
    L0_REACTIVE        = 0,  // Stimulus-response only
    L1_DELIBERATIVE    = 1,  // Plan-then-act
    L2_REFLECTIVE      = 2,  // Monitor-and-adjust
    L3_SELF_MODIFYING  = 3,  // Change own parameters
    L4_SELF_IMPROVING  = 4,  // Change own architecture
    L5_TRUE_AUTONOMY   = 5   // Self-directed evolution
};

/** Lifecycle phase of the autonomy pipeline */
enum class ELifecyclePhase : uint8
{
    PERCEPTION  = 0,  // Intake external stimuli
    COGNITION   = 1,  // Process through AAR + Echobeats
    DECISION    = 2,  // Somatic-guided action selection
    EXPRESSION  = 3,  // Humor/personality-modulated output
    REFLECTION  = 4,  // Introspection and self-assessment
    ENACTION    = 5   // Self-modification (if L3+)
};

/**
 * Configuration for the AutonomyPipeline.
 */
struct FAutonomyPipelineConfig
{
    /** Reservoir configuration */
    FEchoReservoirConfig ReservoirConfig;

    /** Readout configuration */
    FCognitiveReadoutConfig ReadoutConfig;

    /** AAR relation configuration */
    FAARRelationConfig AARConfig;

    /** Echobeats configuration */
    FEchobeatConfig EchobeatConfig;

    /** Introspection configuration */
    FIntrospectionConfig IntrospectionConfig;

    /** Beat-driven phase gain on the state the readout sees (off by default) */
    FTimeCrystalConfig TimeCrystalConfig;

    /**
     * Keep separate action weights per context (see SetContext), so that
     * learning one task does not erase another. Following a beat counts as a
     * context of its own. Without a beat or a SetContext call there is only
     * one context, and this changes nothing.
     */
    bool bContextWeights = true;

    /** Membrane state dimension */
    int32 MembraneStateDim = 128;

    /**
     * Feed the current emotion back into the reservoir input. Off by default:
     * reward drives emotion, so action learning comes to rely on the reward
     * it is receiving, and the agent fails or gets stuck when that stops.
     * Emotion is computed and learned either way.
     */
    bool bSomaticFeedback = false;

    /**
     * Strength of the self-model's identity context in the reservoir input,
     * 0 to 1, on input channels 24..31. Off by default: the context drifts as
     * the self-model develops, and learned skills fail when their input
     * drifts. The self-model is updated either way.
     */
    float IdentityMix = 0.0f;

    /** Enable humor modulation */
    bool bHumorEnabled = true;

    /** Enable self-modification at L3+ */
    bool bSelfModificationEnabled = false;

    /** Backup interval (every N cycles) */
    int32 BackupInterval = 1000;

    /** Backup directory */
    FString BackupDir = TEXT("Saved/DTE-Backups");

    /** Target autonomy level */
    EAutonomyLevel TargetAutonomyLevel = EAutonomyLevel::L2_REFLECTIVE;

    /**
     * Std-dev of Gaussian exploration noise added to the action preferences
     * (readout outputs 0..15) every tick. 0 disables it. Reward learning
     * (ReceiveReward) can only credit actions that were explored, so it
     * changes no action weights while this is 0.
     */
    float ActionExplorationStd = 0.0f;

    /**
     * Range [-ActionLimit, ActionLimit] of the action outputs while
     * exploring. Matches the clamp bDriveOwnerMovement applies, so noise
     * always changes the executed action and reward learning can't saturate.
     * Only used when ActionExplorationStd > 0; <= 0 turns the limit off.
     */
    float ActionLimit = 1.0f;

    /** Limited energy for acting and learning (prototype, off by default) */
    dte::FEnergyBudgetConfig EnergyConfig;

    /** Seed for the exploration noise */
    uint32 ExplorationSeed = 0x5eed;

    /**
     * Use the time crystal neuron's full [3,4,3,3] structure
     * (TimeCrystalStructure.h) for the oscillators, the reservoir's wiring and
     * its time constants. Experimental: in the arena it learns more slowly
     * than the simple oscillators, and sometimes gets stuck
     * (docs/DTE_TEST_ARENA.md).
     */
    void UseTimeCrystalStructure()
    {
        TimeCrystalConfig.bEnabled = true;
        TimeCrystalConfig.bFullStructure = true;
        ReservoirConfig.bDomainWiring = true;
        ReservoirConfig.bScaleLeaks = true;
        ReservoirConfig.SlowestPeriod = TimeCrystalConfig.SlowestPeriod;
    }

    /** Create default configuration */
    static FAutonomyPipelineConfig Default()
    {
        FAutonomyPipelineConfig Cfg;

        // Reservoir: 512 neurons, spectral radius 0.95
        Cfg.ReservoirConfig.InputDim = 38; // 32 context + 6 somatic feedback
        Cfg.ReservoirConfig.ReservoirSize = 512;
        Cfg.ReservoirConfig.SpectralRadius = 0.95f;
        Cfg.ReservoirConfig.Sparsity = 0.1f;
        Cfg.ReservoirConfig.LeakingRate = 0.3f;

        // Readout: reservoir -> 30D output
        Cfg.ReadoutConfig.InputDim = 512;
        Cfg.ReadoutConfig.OutputDim = 30;
        Cfg.ReadoutConfig.bOnlineLearning = true;

        // AAR: feedback from readout to reservoir
        Cfg.AARConfig.FeedbackDim = 30;
        Cfg.AARConfig.ReservoirInputDim = 38;
        Cfg.AARConfig.FeedbackScaling = 0.5f;
        Cfg.AARConfig.bDeadManSwitch = true;

        // Echobeats: 3 streams, 12 steps
        Cfg.EchobeatConfig.StateDim = 128;
        Cfg.EchobeatConfig.CycleLength = 12;
        Cfg.EchobeatConfig.NumStreams = 3;
        Cfg.EchobeatConfig.PhaseOffset = 4;

        return Cfg;
    }
};

/**
 * Telemetry snapshot for the entire pipeline.
 */
struct FPipelineTelemetry
{
    /** Current autonomy level */
    EAutonomyLevel AutonomyLevel = EAutonomyLevel::L0_REACTIVE;

    /** Current lifecycle phase */
    ELifecyclePhase Phase = ELifecyclePhase::PERCEPTION;

    /** Total cognitive cycles executed */
    int64 TotalCycles = 0;

    /** AAR coherence */
    float AARCoherence = 0.0f;

    /** Autognosis level */
    EAutognosisLevel AutognosisLevel = EAutognosisLevel::L0_TELEMETRY;

    /** Mean stream energy */
    float MeanStreamEnergy = 0.0f;

    /** Current echobeat step */
    int32 EchobeatStep = 0;

    /** Reservoir activation norm */
    float ReservoirActivation = 0.0f;

    /** Current emotional valence */
    float EmotionalValence = 0.0f;

    /** Ion shell state */
    EIonShellState ShellState = EIonShellState::UNINITIALIZED;

    /** Active humor type (if any) */
    EDTEHumorType ActiveHumorType = EDTEHumorType::SELF_AWARE_AI;

    /** Self-model accuracy */
    float SelfModelAccuracy = 0.0f;

    /** Membrane object count */
    int32 MembraneObjects = 0;

    /** ATP/ADP ratio of the energy budget (5 at rest, and when it is off) */
    float EnergyRatio = 5.0f;

    /** Share of full effort the energy budget allows, 0 to 1 */
    float Vigor = 1.0f;
};

/**
 * AutonomyPipeline — The master orchestrator of Deep Tree Echo.
 *
 * This is the top-level cognitive loop that wires all subsystems together:
 *
 * ┌─────────────────────────────────────────────────────────────────┐
 * │                    IonCognitiveShell                            │
 * │  ┌──────────┐   ┌────────────────────────────────────────┐     │
 * │  │ Echobeats│──→│ AAR(Reservoir, Readout, Relation)      │     │
 * │  │ 12-step  │   │   Arena ←→ Agent ←→ Self              │     │
 * │  │ 3-stream │   └────────────────┬───────────────────────┘     │
 * │  └──────────┘                    │                             │
 * │       ↑                          ↓                             │
 * │  ┌────┴─────┐   ┌──────────────────────────────────────┐      │
 * │  │ Membrane │   │ Introspection (5-level Autognosis)    │      │
 * │  │ P-System │   └──────────────┬───────────────────────┘      │
 * │  └──────────┘                  │                               │
 * │       ↑                        ↓                               │
 * │  ┌────┴─────┐   ┌──────────────────────────────────────┐      │
 * │  │ Somatic  │←──│ Humor Engine (7 pattern types)        │      │
 * │  │ Decision │   └──────────────────────────────────────┘      │
 * │  └──────────┘                                                  │
 * │       ↑                                                        │
 * │  ┌────┴─────┐                                                  │
 * │  │ Identity │   ← L0 MLP (Soul Backup)                        │
 * │  │ Core MLP │                                                  │
 * │  └──────────┘                                                  │
 * └─────────────────────────────────────────────────────────────────┘
 *
 * The pipeline implements the DTE foundational invariant:
 * "memory of the closed past brought into the pivotal present
 *  and projected into the open future"
 */
class FAutonomyPipeline
{
public:
    FAutonomyPipeline() = default;

    /**
     * Initialize the complete cognitive pipeline.
     */
    void Initialize(const FAutonomyPipelineConfig& Config = FAutonomyPipelineConfig::Default())
    {
        Cfg = Config;

        // Initialize all subsystems bottom-up (coggml → coglow → coglux → cognu-mach → cogpilot → cogplan9)

        // L0 coggml: Identity Core MLP
        FDTEPersonalityVector Personality;
        IdentityMLP.Initialize(Personality);

        // L1 coglow: Echo Reservoir
        Reservoir.Initialize(Cfg.ReservoirConfig);
        TimeCrystal.Initialize(Cfg.TimeCrystalConfig, Cfg.ReservoirConfig.ReservoirSize);

        // L1 coglow: Cognitive Readout
        Readout.Initialize(Cfg.ReadoutConfig);

        // AAR Relation (Self)
        AARRelation.Initialize(Cfg.AARConfig);

        // L2 coglux: Membrane hierarchy
        Membrane.Initialize(Cfg.MembraneStateDim);

        // L3 cognu-mach: Introspection
        Introspection.Initialize(Cfg.IntrospectionConfig);

        // L4 cogpilot: Somatic Decision Engine
        SomaticEngine.Initialize();

        // L5 cogplan9: Echobeats orchestrator
        Echobeats.Initialize(Cfg.EchobeatConfig);

        // Humor engine
        if (Cfg.bHumorEnabled)
            HumorEngine.Initialize();

        // Ion Cognitive Shell (virtual hardware host)
        Shell.Boot();

        // Wire echobeat dispatch slots into the Ion shell
        WireDispatchSlots();

        CoreSelf.Initialize();

        // Learning bookkeeping: the state behind the last output, and its exploration
        LastReadoutState.resize(0);
        LastExploration = Eigen::VectorXf::Zero(
            FMath::Min(NumActionOutputs, Cfg.ReadoutConfig.OutputDim));
        ExplorationRng.seed(Cfg.ExplorationSeed);
        Energy.Initialize(Cfg.EnergyConfig);
        LastLearning = 0.0f;

        Cfg.bSelfModificationEnabled =
            Cfg.bSelfModificationEnabled ||
            (Cfg.TargetAutonomyLevel >= EAutonomyLevel::L3_SELF_MODIFYING);

        CurrentAutonomy = EAutonomyLevel::L0_REACTIVE;
        bInitialized = true;

        UE_LOG(LogTemp, Log, TEXT("AutonomyPipeline initialized. Target: L%d"),
            static_cast<int32>(Cfg.TargetAutonomyLevel));
    }

    /**
     * Execute one complete cognitive cycle.
     * This is the main loop that should be called every tick.
     *
     * @param ExternalInput - Sensory input from the environment (32D)
     * @return Pipeline output: action preferences + emotional state + style
     */
    Eigen::VectorXf Tick(const Eigen::VectorXf& ExternalInput)
    {
        check(bInitialized);

        // ═══ PHASE 1: PERCEPTION ═══
        Telemetry.Phase = ELifecyclePhase::PERCEPTION;

        // Combine external input with somatic feedback
        Eigen::VectorXf CombinedInput(Cfg.ReservoirConfig.InputDim);
        CombinedInput.setZero();
        int32 ExtDim = FMath::Min(32, (int32)ExternalInput.size());
        CombinedInput.head(ExtDim) = ExternalInput.head(ExtDim);

        if (Cfg.IdentityMix > 0.0f && CoreSelf.IsInitialized())
        {
            constexpr int32 IdentityChannel = 24;  // clear of the sensing channels
            const Eigen::VectorXf Id = CoreSelf.GetIdentityContext(8);
            CombinedInput.segment(IdentityChannel, Id.size()) =
                (1.0f - Cfg.IdentityMix) * CombinedInput.segment(IdentityChannel, Id.size()) + Cfg.IdentityMix * Id;
        }

        // Inject somatic feedback into reservoir input (last 6 dims)
        if (Cfg.bSomaticFeedback)
        {
            Eigen::VectorXf SomaticFb = SomaticEngine.GetSomaticFeedback();
            int32 SomDim = FMath::Min(6, (int32)SomaticFb.size());
            CombinedInput.segment(32, SomDim) = SomaticFb.head(SomDim);
        }

        // ═══ PHASE 2: COGNITION ═══
        Telemetry.Phase = ELifecyclePhase::COGNITION;

        // Run AAR cycle: Reservoir → Readout → Feedback → Reservoir
        const Eigen::VectorXf& PhaseGain = TimeCrystal.Step(ExternalInput);
        const bool bPhaseGain = TimeCrystal.IsEntrained();
        if (Cfg.bContextWeights)
        {
            Readout.SelectContext(2 * TaskContext + (bPhaseGain ? 1 : 0), 0,
                FMath::Min(NumActionOutputs, Cfg.ReadoutConfig.OutputDim));
        }
        Eigen::VectorXf AAROutput = AARRelation.Step(
            CombinedInput, Reservoir, Readout, bPhaseGain ? &PhaseGain : nullptr);

        // Remember the state the readout acted on, so TrainReadout/ReceiveReward
        // can credit this tick's output
        LastReadoutState = Reservoir.GetState();
        if (bPhaseGain)
        {
            LastReadoutState = LastReadoutState.cwiseProduct(PhaseGain);
        }
        LastExploration.setZero();
        if (Cfg.ActionExplorationStd > 0.0f && AAROutput.size() >= LastExploration.size())
        {
            std::normal_distribution<float> Noise(0.0f, Cfg.ActionExplorationStd);
            for (int32 i = 0; i < LastExploration.size(); ++i)
            {
                LastExploration(i) = Noise(ExplorationRng);
            }
            if (Cfg.ActionLimit > 0.0f)
            {
                FCognitiveReadoutNode::ApplyBoundedExploration(AAROutput, LastExploration, Cfg.ActionLimit);
            }
            else
            {
                AAROutput.head(LastExploration.size()) += LastExploration;
            }
        }

        // Run Echobeats: 3 concurrent streams processing reservoir state
        Eigen::VectorXf EchobeatOutput = Echobeats.Tick(CombinedInput, Reservoir.GetState());

        // Run Ion shell dispatch for current echobeat step
        Shell.Run(Echobeats.GetCurrentStep());

        // ═══ PHASE 3: DECISION ═══
        Telemetry.Phase = ELifecyclePhase::DECISION;

        // Extract emotional update from readout
        Eigen::VectorXf EmotionalUpdate(6);
        if (AAROutput.size() >= 22)
        {
            EmotionalUpdate = AAROutput.segment(16, 6);
        }
        else
        {
            EmotionalUpdate.setZero();
        }
        SomaticEngine.UpdateEmotion(EmotionalUpdate);

        // ═══ PHASE 4: EXPRESSION ═══
        Telemetry.Phase = ELifecyclePhase::EXPRESSION;

        // Humor modulation
        if (Cfg.bHumorEnabled && HumorEngine.IsInitialized())
        {
            float Valence = SomaticEngine.GetCurrentEmotion()(0);
            float Arousal = SomaticEngine.GetCurrentEmotion().norm();
            Telemetry.ActiveHumorType = HumorEngine.SelectHumorType(
                Valence, Arousal, TEXT("general"));
        }

        // ═══ PHASE 5: REFLECTION ═══
        Telemetry.Phase = ELifecyclePhase::REFLECTION;

        // Run introspection
        FSelfImage SelfImage = Introspection.Introspect(
            AARRelation.GetCoherence(), Echobeats, Reservoir.GetState());

        // Update telemetry
        UpdateTelemetry(SelfImage);
        if (CoreSelf.IsInitialized())
        {
            CoreSelf.Update(MakeCoreSelfTelemetry());
        }

        // ═══ PHASE 6: ENACTION (L3+ only) ═══
        if (CurrentAutonomy >= EAutonomyLevel::L3_SELF_MODIFYING && Cfg.bSelfModificationEnabled)
        {
            Telemetry.Phase = ELifecyclePhase::ENACTION;
            ExecuteSelfModification(SelfImage);
        }

        // Decay somatic markers
        SomaticEngine.DecayMarkers();

        // Periodic backup
        Telemetry.TotalCycles++;
        if (Cfg.BackupInterval > 0 && Telemetry.TotalCycles % Cfg.BackupInterval == 0)
        {
            FPersonaBackupRestore::CreateBackup(
                Cfg.BackupDir, IdentityMLP, Reservoir, SomaticEngine, Introspection);
        }

        // Assess and potentially advance autonomy level
        AssessAutonomyLevel(SelfImage);

        SpendEnergy(AAROutput);
        return AAROutput;
    }

    /** Time between Ticks, for the energy budget. Default 0.1 s. */
    void SetDeltaSeconds(float Seconds) { DeltaSeconds = Seconds; }

    const dte::FEnergyBudget& GetEnergy() const { return Energy; }

    /** Get current telemetry */
    const FPipelineTelemetry& GetTelemetry() const { return Telemetry; }

    /** Get current autonomy level */
    EAutonomyLevel GetAutonomyLevel() const { return CurrentAutonomy; }

    /** Access subsystems for external wiring */
    FEchoReservoirNode& GetReservoir() { return Reservoir; }
    FCognitiveReadoutNode& GetReadout() { return Readout; }
    FAARRelationNode& GetAARRelation() { return AARRelation; }
    FEchobeatNode& GetEchobeats() { return Echobeats; }
    FIntrospectionNode& GetIntrospection() { return Introspection; }
    FMembraneNode& GetMembrane() { return Membrane; }
    FIonCognitiveShell& GetShell() { return Shell; }
    FDTEHumorEngine& GetHumorEngine() { return HumorEngine; }
    FSomaticDecisionEngine& GetSomaticEngine() { return SomaticEngine; }
    FIdentityCoreMLP& GetIdentityMLP() { return IdentityMLP; }
    FCoreSelfEngine& GetCoreSelf() { return CoreSelf; }
    Eigen::VectorXf GetReservoirState() const { return Reservoir.GetState(); }

    FCoreSelfTelemetry MakeCoreSelfTelemetry() const
    {
        FCoreSelfTelemetry T;
        T.AARCoherence = Telemetry.AARCoherence;
        T.SelfModelAccuracy = Telemetry.SelfModelAccuracy;
        T.EmotionalValence = Telemetry.EmotionalValence;
        T.AutognosisLevel = static_cast<int32>(Telemetry.AutognosisLevel);
        T.AutonomyLevel = static_cast<int32>(Telemetry.AutonomyLevel);
        T.EchobeatStep = Telemetry.EchobeatStep;
        return T;
    }

    /** Force a persona backup */
    bool ForceBackup(const FString& Path)
    {
        return FPersonaBackupRestore::CreateBackup(
            Path, IdentityMLP, Reservoir, SomaticEngine, Introspection);
    }

    /** Emergency shutdown */
    void EmergencyShutdown()
    {
        Membrane.EmergencyLockdown();
        Shell.Shutdown();
        ForceBackup(Cfg.BackupDir);
    }

    bool IsInitialized() const { return bInitialized; }

    // ═══ LEARNING ═══
    // The readout starts at zero and only changes through these calls, each of
    // which credits the output of the most recent Tick().

    /**
     * Supervised online (RLS) update of readout outputs
     * [FirstOutput, FirstOutput + Target.size()) toward Target.
     * Use for demonstrations (action outputs 0..15) or any other teacher signal.
     *
     * @return Squared error before the update, or -1 if nothing was learned
     *         (no Tick yet, online learning off, or the block is out of range)
     */
    float TrainReadout(const Eigen::VectorXf& Target, int32 FirstOutput = 0)
    {
        if (!bInitialized || !Readout.IsOnlineLearning() ||
            LastReadoutState.size() != Cfg.ReadoutConfig.InputDim ||
            Target.size() == 0 || FirstOutput < 0 ||
            FirstOutput + Target.size() > Cfg.ReadoutConfig.OutputDim)
        {
            return -1.0f;
        }
        return Readout.UpdateOnlineRows(LastReadoutState, Target, FirstOutput);
    }

    /**
     * Reward for the action produced by the last Tick().
     * - Applies the reward to the somatic emotion, as before.
     * - Trains the emotion outputs (16..21) to anticipate that appraisal from
     *   the state (a learned somatic marker).
     * - Applies a reward-modulated update to the action outputs (0..15),
     *   which needs ActionExplorationStd > 0.
     *
     * @return Advantage (reward minus running baseline)
     */
    float ReceiveReward(float Reward)
    {
        if (!bInitialized)
        {
            return 0.0f;
        }

        Eigen::VectorXf Appraisal(6);
        Appraisal << Reward, 0.0f, FMath::Abs(Reward), 0.0f, 0.0f, 0.0f;
        SomaticEngine.UpdateEmotion(Appraisal);

        if (LastReadoutState.size() != Cfg.ReadoutConfig.InputDim)
        {
            return 0.0f;
        }

        if (Cfg.ReadoutConfig.OutputDim >= EmotionOutputOffset + Appraisal.size())
        {
            TrainReadout(Appraisal, EmotionOutputOffset);
        }

        // Learning takes energy too: a tired agent takes smaller steps
        LastLearning = Energy.GetVigor();
        const float Advantage = Readout.UpdateFromReward(
            LastReadoutState, LastLearning * LastExploration, Reward, 0);
        if (Cfg.ActionExplorationStd > 0.0f && Cfg.ActionLimit > 0.0f)
        {
            Readout.LimitOutputRows(LastReadoutState, Cfg.ActionLimit, 0,
                static_cast<int32>(LastExploration.size()));
        }
        return Advantage;
    }

    /** Most task contexts SetContext accepts */
    static constexpr int32 MaxContexts = 16;

    /**
     * Name the current task or situation (0 to MaxContexts - 1) from the next
     * Tick on. Needed when two tasks look the same to the agent.
     * @return false, changing nothing, if out of range
     */
    bool SetContext(int32 NewContext)
    {
        if (NewContext < 0 || NewContext >= MaxContexts)
        {
            return false;
        }
        TaskContext = NewContext;
        return true;
    }

    /** Exploration noise added to the action outputs on the last Tick() */
    const Eigen::VectorXf& GetLastExploration() const { return LastExploration; }

    /** Readout layout (see FCognitiveReadoutNode): 16 actions, then 6 emotions */
    static constexpr int32 NumActionOutputs = 16;
    static constexpr int32 EmotionOutputOffset = 16;

private:

    /**
     * Scale the returned actions to what the energy budget allows, and charge
     * for them and for the learning since the last Tick. The readout's own
     * output, which learning credits, is not scaled.
     */
    void SpendEnergy(Eigen::VectorXf& Output)
    {
        if (!Cfg.EnergyConfig.bEnabled)
        {
            return;
        }
        const int32 NumActions = FMath::Min(NumActionOutputs, static_cast<int32>(Output.size()));
        const float Vigor = Energy.GetVigor();
        Output.head(NumActions) *= Vigor;
        // Effort is movement (actions 0 and 1); its cost grows with speed squared
        const float Effort = Output.head(FMath::Min(2, NumActions)).squaredNorm();
        Energy.Step(Effort, LastLearning, DeltaSeconds);
        LastLearning = 0.0f;
        Telemetry.EnergyRatio = Energy.GetRatio();
        Telemetry.Vigor = Energy.GetVigor();
    }

    void WireDispatchSlots()
    {
        // Wire echobeat steps 0-11 to shell dispatch
        for (int32 i = 0; i < 12; ++i)
        {
            int32 Step = i;
            Shell.RegisterDispatchHandler(i,
                FString::Printf(TEXT("Echobeat_%d"), i),
                [this, Step]()
                {
                    if (Echobeats.GetCurrentStep() != Step)
                    {
                        return;
                    }
                    // Reflective beats (3, 7, 11) update the Ion self-image.
                    if ((Step % 4) == 3)
                    {
                        Shell.Reflect();
                    }
                });
        }

        // Wire telemetry slots
        Shell.RegisterDispatchHandler(20, TEXT("CollectMetrics"),
            [this]() { /* Metrics collected in UpdateTelemetry */ });
        Shell.RegisterDispatchHandler(21, TEXT("UpdateSelfImage"),
            [this]() { /* Introspection updates the self-image in Tick's reflection phase.
                          Shell.Reflect() dispatches this slot, so it must not be called here. */ });
    }

    void UpdateTelemetry(const FSelfImage& SelfImage)
    {
        Telemetry.AutonomyLevel = CurrentAutonomy;
        Telemetry.AARCoherence = AARRelation.GetCoherence().SmoothedCoherence;
        Telemetry.AutognosisLevel = Introspection.GetLevel();
        Telemetry.MeanStreamEnergy = SelfImage.MeanStreamEnergy;
        Telemetry.EchobeatStep = Echobeats.GetCurrentStep();
        Telemetry.ReservoirActivation = SelfImage.ReservoirActivation;
        Telemetry.EmotionalValence = SomaticEngine.GetCurrentEmotion()(0);
        Telemetry.ShellState = Shell.GetState();
        Telemetry.SelfModelAccuracy = SelfImage.SelfModelAccuracy;
        Telemetry.MembraneObjects = Membrane.GetTotalObjectCount();
    }

    void AssessAutonomyLevel(const FSelfImage& SelfImage)
    {
        // Advance autonomy based on demonstrated capabilities
        if (CurrentAutonomy < Cfg.TargetAutonomyLevel)
        {
            switch (CurrentAutonomy)
            {
            case EAutonomyLevel::L0_REACTIVE:
                // Advance to L1 if AAR is coherent
                if (SelfImage.AARCoherence > 0.5f)
                    CurrentAutonomy = EAutonomyLevel::L1_DELIBERATIVE;
                break;

            case EAutonomyLevel::L1_DELIBERATIVE:
                // Advance to L2 if introspection reaches L1+
                if (SelfImage.Level >= EAutognosisLevel::L1_PATTERN)
                    CurrentAutonomy = EAutonomyLevel::L2_REFLECTIVE;
                break;

            case EAutonomyLevel::L2_REFLECTIVE:
                // Advance to L3 if self-model is accurate
                if (SelfImage.SelfModelAccuracy > 0.7f && Cfg.bSelfModificationEnabled)
                    CurrentAutonomy = EAutonomyLevel::L3_SELF_MODIFYING;
                break;

            case EAutonomyLevel::L3_SELF_MODIFYING:
                // Advance to L4 if meta-cognition is confident
                if (SelfImage.MetaCognitiveConfidence > 0.8f)
                    CurrentAutonomy = EAutonomyLevel::L4_SELF_IMPROVING;
                break;

            case EAutonomyLevel::L4_SELF_IMPROVING:
                // L5 requires external validation — cannot self-promote
                break;

            default:
                break;
            }
        }
    }

    void ExecuteSelfModification(const FSelfImage& SelfImage)
    {
        // L3: Adjust reservoir parameters based on self-assessment
        if (SelfImage.AARCoherence < 0.3f)
        {
            // Coherence too low — reduce feedback scaling
            Cfg.AARConfig.FeedbackScaling *= 0.95f;
            UE_LOG(LogTemp, Log, TEXT("Self-mod: Reduced feedback scaling to %.3f"),
                Cfg.AARConfig.FeedbackScaling);
        }
        else if (SelfImage.AARCoherence > 0.9f && SelfImage.MeanStreamEnergy < 0.5f)
        {
            // Too stable, not enough exploration — increase feedback
            Cfg.AARConfig.FeedbackScaling *= 1.05f;
            UE_LOG(LogTemp, Log, TEXT("Self-mod: Increased feedback scaling to %.3f"),
                Cfg.AARConfig.FeedbackScaling);
        }
    }

    FAutonomyPipelineConfig Cfg;

    // Subsystems (ordered by cogpy stack layer)
    FIdentityCoreMLP IdentityMLP;           // L0 coggml
    FEchoReservoirNode Reservoir;           // L1 coglow (Arena)
    FCognitiveReadoutNode Readout;          // L1 coglow (Agent)
    FAARRelationNode AARRelation;           // L1 coglow (Self)
    FMembraneNode Membrane;                 // L2 coglux
    FIntrospectionNode Introspection;       // L3 cognu-mach
    FSomaticDecisionEngine SomaticEngine;   // L4 cogpilot
    FEchobeatNode Echobeats;               // L5 cogplan9
    FTimeCrystalNode TimeCrystal;          // Phase gain for the readout
    FDTEHumorEngine HumorEngine;           // Persona layer
    FIonCognitiveShell Shell;              // Virtual hardware host
    FCoreSelfEngine CoreSelf;              // Identity mesh

    // State
    EAutonomyLevel CurrentAutonomy = EAutonomyLevel::L0_REACTIVE;
    FPipelineTelemetry Telemetry;
    int32 TaskContext = 0;
    dte::FEnergyBudget Energy;
    float LastLearning = 0.0f;  // since the last Tick, 0 to 1
    float DeltaSeconds = 0.1f;
    bool bInitialized = false;

    // Learning
    Eigen::VectorXf LastReadoutState;   // Reservoir state behind the last output
    Eigen::VectorXf LastExploration;    // Noise added to the action outputs last tick
    std::mt19937 ExplorationRng;
};
