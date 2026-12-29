#pragma once
// ═══════════════════════════════════════════════════════════════════════════
// CognitiveReadoutNode — NanEcho Readout Layer for Unreal Engine
// Ported from echoself/NanEcho/dte_nodes/cognitive_readout.py
// Maps to: Agent in AAR (Agent-Arena-Relation) architecture
// cogpy layer: L0 coggml (dense tensor operations)
// ═══════════════════════════════════════════════════════════════════════════
#include "CoreMinimal.h"
#include <Eigen/Dense>
#include <map>
#include <cmath>

/**
 * Configuration for the Cognitive Readout layer.
 */
struct FCognitiveReadoutConfig
{
    /** Dimensionality of reservoir state input */
    int32 InputDim = 512;

    /** Dimensionality of output (action preferences, emotional updates, style) */
    int32 OutputDim = 30;

    /** Ridge regression regularization parameter */
    float RidgeAlpha = 1e-4f;

    /** Enable online learning via RLS (Recursive Least Squares) */
    bool bOnlineLearning = true;

    /** RLS forgetting factor (1.0 = no forgetting) */
    float RLSForgettingFactor = 0.999f;

    /** Initial diagonal of the RLS inverse correlation matrix P */
    float RLSInitialP = 1000.0f;

    /**
     * Cap on P's largest diagonal entry. With forgetting < 1, directions the
     * reservoir state never excites grow by 1/lambda every update; without a
     * cap a long-running loop overflows.
     */
    float RLSMaxPDiagonal = 1.0e4f;

    /** Learning rate of the reward-modulated (node perturbation) update */
    float RewardLearningRate = 0.01f;

    /** Rate of the exponential moving average used as the reward baseline */
    float RewardBaselineRate = 0.05f;

    /** Step size of LimitOutputRows (1 = remove the whole overshoot at once) */
    float OutputLimitRate = 0.1f;
};

/**
 * CognitiveReadoutNode — The Agent in the AAR cognitive architecture.
 *
 * Implements a trainable linear readout from the reservoir state space
 * to the action/decision space. Supports both batch training via ridge
 * regression and online adaptation via Recursive Least Squares (RLS).
 *
 * The readout maps the high-dimensional reservoir state (Arena) into
 * actionable decisions — the "urge-to-act" that drives behavior.
 *
 * Output decomposition (30D):
 *   [0..15]  Action preferences (16D)
 *   [16..21] Emotional update (6D: joy, sadness, anger, fear, surprise, disgust)
 *   [22..29] Communication style modulation (8D)
 */
class FCognitiveReadoutNode
{
public:
    FCognitiveReadoutNode() = default;

    /** Initialize readout with given configuration */
    void Initialize(const FCognitiveReadoutConfig& Config)
    {
        Cfg = Config;

        // Initialize output weights to zero (untrained)
        W_out = Eigen::MatrixXf::Zero(Cfg.OutputDim, Cfg.InputDim);

        // Initialize RLS inverse correlation matrix
        if (Cfg.bOnlineLearning)
        {
            P = Eigen::MatrixXf::Identity(Cfg.InputDim, Cfg.InputDim) * Cfg.RLSInitialP;
        }

        RewardBaseline = 0.0f;
        Context = 0;
        StoredContexts.clear();
        bInitialized = true;
    }

    /**
     * Forward pass: compute output from reservoir state.
     * output = W_out * state
     *
     * @param ReservoirState - Current state from EchoReservoirNode
     * @return Output vector decomposed into actions, emotions, style
     */
    Eigen::VectorXf Forward(const Eigen::VectorXf& ReservoirState) const
    {
        check(bInitialized);
        check(ReservoirState.size() == Cfg.InputDim);
        return W_out * ReservoirState;
    }

    /**
     * Batch training via ridge regression.
     * W_out = Y * X^T * (X * X^T + α*I)^{-1}
     *
     * @param States - Matrix of collected reservoir states (InputDim x NumSamples)
     * @param Targets - Matrix of target outputs (OutputDim x NumSamples)
     */
    void TrainBatch(const Eigen::MatrixXf& States, const Eigen::MatrixXf& Targets)
    {
        check(bInitialized);
        check(States.rows() == Cfg.InputDim);
        check(Targets.rows() == Cfg.OutputDim);
        check(States.cols() == Targets.cols());

        Eigen::MatrixXf XXT = States * States.transpose();
        Eigen::MatrixXf Reg = Eigen::MatrixXf::Identity(Cfg.InputDim, Cfg.InputDim) * Cfg.RidgeAlpha;
        Eigen::MatrixXf YXT = Targets * States.transpose();

        // Solve: W_out = Y*X^T * (X*X^T + αI)^{-1}
        W_out = YXT * (XXT + Reg).inverse();
    }

    /**
     * Online learning step via Recursive Least Squares (RLS).
     * Updates weights from a single observation.
     *
     * @param State - Current reservoir state
     * @param Target - Desired output (OutputDim)
     * @return Squared prediction error before the update
     */
    float UpdateOnline(const Eigen::VectorXf& State, const Eigen::VectorXf& Target)
    {
        check(Target.size() == Cfg.OutputDim);
        return UpdateOnlineRows(State, Target, 0);
    }

    /**
     * RLS step for a contiguous block of outputs [FirstRow, FirstRow + Target.size()).
     * Other outputs keep their weights, as if their target equalled their prediction.
     * P is shared by all outputs, so every call counts as one sample.
     *
     * @param State - Reservoir state the outputs were computed from
     * @param Target - Desired values for the block
     * @param FirstRow - Index of the first output in the block
     * @return Squared prediction error of the block before the update
     */
    float UpdateOnlineRows(const Eigen::VectorXf& State, const Eigen::VectorXf& Target, int32 FirstRow)
    {
        check(bInitialized && Cfg.bOnlineLearning);
        check(State.size() == Cfg.InputDim);
        check(FirstRow >= 0 && FirstRow + Target.size() <= Cfg.OutputDim);

        const int32 Rows = static_cast<int32>(Target.size());
        Eigen::VectorXf Error = Target - W_out.middleRows(FirstRow, Rows) * State;

        // RLS update
        Eigen::VectorXf Px = P * State;
        float Denom = Cfg.RLSForgettingFactor + State.dot(Px);
        Eigen::VectorXf K = Px / Denom;

        // Update weights: W_out += Error * K^T
        W_out.middleRows(FirstRow, Rows) += Error * K.transpose();

        // Update inverse correlation matrix, keeping it symmetric and bounded
        P = (P - K * Px.transpose()) / Cfg.RLSForgettingFactor;
        P = 0.5f * (P + P.transpose()).eval();
        const float MaxDiagonal = P.diagonal().maxCoeff();
        if (MaxDiagonal > Cfg.RLSMaxPDiagonal)
        {
            P *= Cfg.RLSMaxPDiagonal / MaxDiagonal;
        }

        return Error.squaredNorm();
    }

    /**
     * Reward-modulated update (node perturbation / REINFORCE for a linear
     * Gaussian policy): W_rows += lr * (Reward - baseline) * Perturbation * State^T.
     * Perturbation is the exploration noise that was added to those outputs
     * when the action was executed; without it the reward cannot be credited.
     *
     * @param State - Reservoir state the outputs were computed from
     * @param Perturbation - Exploration noise added to outputs [FirstRow, FirstRow + size)
     * @param Reward - Reward received for the resulting action
     * @param FirstRow - Index of the first perturbed output
     * @return Advantage (reward minus baseline) used for the update
     */
    float UpdateFromReward(const Eigen::VectorXf& State, const Eigen::VectorXf& Perturbation,
                           float Reward, int32 FirstRow = 0)
    {
        check(bInitialized);
        check(State.size() == Cfg.InputDim);
        check(FirstRow >= 0 && FirstRow + Perturbation.size() <= Cfg.OutputDim);

        const float Advantage = Reward - RewardBaseline;
        RewardBaseline += Cfg.RewardBaselineRate * (Reward - RewardBaseline);

        if (Perturbation.size() > 0 && Perturbation.squaredNorm() > 0.0f)
        {
            W_out.middleRows(FirstRow, Perturbation.size()) +=
                Cfg.RewardLearningRate * Advantage * Perturbation * State.transpose();
        }

        return Advantage;
    }

    /**
     * Turn raw outputs into executed actions within [-Limit, Limit]: clip the
     * output, add the noise, clip again. Output and Perturbation are
     * updated in place; Perturbation becomes the part of the noise that
     * survived clipping, which is what the reward can be credited to.
     */
    static void ApplyBoundedExploration(Eigen::VectorXf& Output, Eigen::VectorXf& Perturbation,
                                        float Limit, int32 FirstRow = 0)
    {
        check(Limit > 0.0f);
        check(FirstRow >= 0 && FirstRow + Perturbation.size() <= Output.size());

        for (int32 i = 0; i < Perturbation.size(); ++i)
        {
            const float Mean = FMath::Clamp(Output(FirstRow + i), -Limit, Limit);
            const float Executed = FMath::Clamp(Mean + Perturbation(i), -Limit, Limit);
            Perturbation(i) = Executed - Mean;
            Output(FirstRow + i) = Executed;
        }
    }

    /**
     * Pull outputs that overshoot [-Limit, Limit] at this state back towards
     * the limit (normalized LMS step on the overshoot). Without this,
     * reward learning grows the weights without bound once actions are
     * clipped, and the policy can no longer be moved by later rewards.
     * Rows whose output is within the limit are unchanged.
     */
    void LimitOutputRows(const Eigen::VectorXf& State, float Limit, int32 FirstRow, int32 NumRows)
    {
        check(bInitialized);
        check(State.size() == Cfg.InputDim);
        check(Limit > 0.0f);
        check(FirstRow >= 0 && NumRows >= 0 && FirstRow + NumRows <= Cfg.OutputDim);

        const float StateEnergy = State.squaredNorm();
        if (StateEnergy < 1e-8f)
        {
            return;
        }
        for (int32 Row = FirstRow; Row < FirstRow + NumRows; ++Row)
        {
            const float Raw = W_out.row(Row).dot(State);
            const float Overshoot = Raw - FMath::Clamp(Raw, -Limit, Limit);
            if (Overshoot != 0.0f)
            {
                W_out.row(Row) -= (Cfg.OutputLimitRate * Overshoot / StateEnergy) * State.transpose();
            }
        }
    }

    /**
     * Switch outputs [FirstRow, FirstRow + NumRows) to the weights of another
     * context, storing the current ones. What is learned in one context then
     * cannot overwrite another. A context's first use starts from zero, as an
     * untrained readout does. The reward baseline is kept per context too.
     * Always pass the same rows.
     */
    void SelectContext(int32 NewContext, int32 FirstRow, int32 NumRows)
    {
        check(bInitialized);
        check(FirstRow >= 0 && NumRows >= 0 && FirstRow + NumRows <= Cfg.OutputDim);
        if (NewContext == Context)
        {
            return;
        }

        StoredContexts[Context] = {W_out.middleRows(FirstRow, NumRows), RewardBaseline};
        const auto Found = StoredContexts.find(NewContext);
        if (Found != StoredContexts.end())
        {
            W_out.middleRows(FirstRow, NumRows) = Found->second.Weights;
            RewardBaseline = Found->second.Baseline;
        }
        else
        {
            W_out.middleRows(FirstRow, NumRows).setZero();
            RewardBaseline = 0.0f;
        }
        Context = NewContext;
    }

    int32 GetContext() const { return Context; }

    /** Replace the output weights (OutputDim x InputDim) */
    void SetWeights(const Eigen::MatrixXf& Weights)
    {
        check(Weights.rows() == Cfg.OutputDim && Weights.cols() == Cfg.InputDim);
        W_out = Weights;
    }

    const Eigen::MatrixXf& GetWeights() const { return W_out; }
    const Eigen::MatrixXf& GetInverseCorrelation() const { return P; }
    float GetRewardBaseline() const { return RewardBaseline; }

    /** Get action preferences (first 16 dims of output) */
    static TArray<float> ExtractActionPreferences(const Eigen::VectorXf& Output)
    {
        TArray<float> Actions;
        Actions.SetNum(16);
        for (int i = 0; i < 16 && i < Output.size(); ++i)
            Actions[i] = Output(i);
        return Actions;
    }

    /** Get emotional update (dims 16-21 of output) */
    static TArray<float> ExtractEmotionalUpdate(const Eigen::VectorXf& Output)
    {
        TArray<float> Emotions;
        Emotions.SetNum(6);
        for (int i = 0; i < 6 && (i + 16) < Output.size(); ++i)
            Emotions[i] = Output(i + 16);
        return Emotions;
    }

    /** Get style modulation (dims 22-29 of output) */
    static TArray<float> ExtractStyleModulation(const Eigen::VectorXf& Output)
    {
        TArray<float> Style;
        Style.SetNum(8);
        for (int i = 0; i < 8 && (i + 22) < Output.size(); ++i)
            Style[i] = Output(i + 22);
        return Style;
    }

    /** Export weights for backup (L0/L3 layer) */
    TArray<float> ExportWeights() const
    {
        TArray<float> Result;
        Result.SetNum(W_out.rows() * W_out.cols());
        int Idx = 0;
        for (int r = 0; r < W_out.rows(); ++r)
            for (int c = 0; c < W_out.cols(); ++c)
                Result[Idx++] = W_out(r, c);
        return Result;
    }

    /** Import weights from backup */
    void ImportWeights(const TArray<float>& Weights)
    {
        check(Weights.Num() == W_out.rows() * W_out.cols());
        int Idx = 0;
        for (int r = 0; r < W_out.rows(); ++r)
            for (int c = 0; c < W_out.cols(); ++c)
                W_out(r, c) = Weights[Idx++];
    }

    bool IsInitialized() const { return bInitialized; }
    bool IsOnlineLearning() const { return Cfg.bOnlineLearning; }
    const FCognitiveReadoutConfig& GetConfig() const { return Cfg; }

private:
    FCognitiveReadoutConfig Cfg;
    Eigen::MatrixXf W_out;  // Output weight matrix
    Eigen::MatrixXf P;      // RLS inverse correlation matrix
    float RewardBaseline = 0.0f;  // EMA of reward, for the advantage

    struct FStoredContext
    {
        Eigen::MatrixXf Weights;
        float Baseline = 0.0f;
    };
    int32 Context = 0;                              // Context whose weights are in W_out
    std::map<int32, FStoredContext> StoredContexts;  // Weights of the others
    bool bInitialized = false;
};
