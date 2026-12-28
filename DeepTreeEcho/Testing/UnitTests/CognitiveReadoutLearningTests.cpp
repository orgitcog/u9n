// CognitiveReadoutLearningTests.cpp
// Tests the production FCognitiveReadoutNode learning rules (not a mock):
// supervised RLS, partial-output RLS, P-matrix stability, and the
// reward-modulated update used by FAutonomyPipeline::ReceiveReward.
//
// Built as its own target (see root CMakeLists.txt) because the node includes
// CoreMinimal.h, resolved here by the stand-in in DeepTreeEcho/Testing/UEStubs.

#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <random>

#include "Reservoir/NanEcho/DteNodes/CognitiveReadoutNode.h"

namespace
{

Eigen::VectorXf RandomState(std::mt19937& Rng, int32 Dim)
{
    std::normal_distribution<float> Normal(0.0f, 1.0f);
    Eigen::VectorXf State(Dim);
    for (int32 i = 0; i < Dim; ++i)
        State(i) = std::tanh(Normal(Rng));  // reservoir-like values in (-1, 1)
    return State;
}

Eigen::MatrixXf RandomMatrix(std::mt19937& Rng, int32 Rows, int32 Cols, float Scale)
{
    std::normal_distribution<float> Normal(0.0f, Scale);
    Eigen::MatrixXf M(Rows, Cols);
    for (int32 i = 0; i < M.size(); ++i)
        M(i) = Normal(Rng);
    return M;
}

// Mean squared error of outputs [FirstRow, FirstRow + Target.rows()) against Target * state
float PolicyError(const FCognitiveReadoutNode& Readout, const Eigen::MatrixXf& Target, int32 FirstRow)
{
    std::mt19937 Rng(12345);
    float Sum = 0.0f;
    const int32 Samples = 500;
    for (int32 k = 0; k < Samples; ++k)
    {
        Eigen::VectorXf State = RandomState(Rng, static_cast<int32>(Target.cols()));
        Eigen::VectorXf Out = Readout.Forward(State).segment(FirstRow, Target.rows());
        Sum += (Out - Target * State).squaredNorm();
    }
    return Sum / Samples;
}

FCognitiveReadoutConfig SmallConfig()
{
    FCognitiveReadoutConfig Cfg;
    Cfg.InputDim = 32;
    Cfg.OutputDim = 12;
    return Cfg;
}

} // namespace

TEST(CognitiveReadoutLearningTest, StartsUntrainedWithZeroOutput)
{
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    std::mt19937 Rng(1);
    EXPECT_FLOAT_EQ(Readout.Forward(RandomState(Rng, 32)).norm(), 0.0f);
    EXPECT_TRUE(Readout.IsOnlineLearning());
}

TEST(CognitiveReadoutLearningTest, RLSLearnsLinearTarget)
{
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    std::mt19937 Rng(2);
    const Eigen::MatrixXf Target = RandomMatrix(Rng, 12, 32, 0.3f);

    const float Before = PolicyError(Readout, Target, 0);
    for (int32 t = 0; t < 400; ++t)
    {
        Eigen::VectorXf State = RandomState(Rng, 32);
        Readout.UpdateOnline(State, Target * State);
    }
    const float After = PolicyError(Readout, Target, 0);

    EXPECT_GT(Before, 1.0f);
    EXPECT_LT(After, 1e-3f * Before);
}

TEST(CognitiveReadoutLearningTest, UpdateOnlineReturnsErrorBeforeUpdate)
{
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    std::mt19937 Rng(3);
    Eigen::VectorXf State = RandomState(Rng, 32);
    Eigen::VectorXf Target = Eigen::VectorXf::Constant(12, 2.0f);

    // Untrained output is zero, so the first error is the target's squared norm
    EXPECT_NEAR(Readout.UpdateOnline(State, Target), Target.squaredNorm(), 1e-4f);
    // Repeating the same sample after a large-P RLS step leaves almost no error
    EXPECT_LT(Readout.UpdateOnline(State, Target), 1e-2f);
}

TEST(CognitiveReadoutLearningTest, RowBlockUpdateLeavesOtherOutputsUnchanged)
{
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    std::mt19937 Rng(4);
    const Eigen::MatrixXf Target = RandomMatrix(Rng, 6, 32, 0.3f);

    for (int32 t = 0; t < 300; ++t)
    {
        Eigen::VectorXf State = RandomState(Rng, 32);
        Readout.UpdateOnlineRows(State, Target * State, 4);  // outputs 4..9 only
    }

    const Eigen::MatrixXf& W = Readout.GetWeights();
    EXPECT_FLOAT_EQ(W.topRows(4).norm(), 0.0f);
    EXPECT_FLOAT_EQ(W.bottomRows(2).norm(), 0.0f);
    EXPECT_LT(PolicyError(Readout, Target, 4), 1e-3f);
}

TEST(CognitiveReadoutLearningTest, InverseCorrelationStaysBoundedWithoutExcitation)
{
    // A constant state leaves most directions unexcited. With forgetting 0.999,
    // P grows by 1/0.999 per step in those directions: about 5e8x over 20k steps
    // without the cap.
    FCognitiveReadoutNode Readout;
    FCognitiveReadoutConfig Cfg = SmallConfig();
    Readout.Initialize(Cfg);
    std::mt19937 Rng(5);
    const Eigen::VectorXf State = RandomState(Rng, 32);
    const Eigen::VectorXf Target = Eigen::VectorXf::Ones(12);

    for (int32 t = 0; t < 20000; ++t)
        Readout.UpdateOnline(State, Target);

    const Eigen::MatrixXf& P = Readout.GetInverseCorrelation();
    EXPECT_TRUE(P.allFinite());
    EXPECT_TRUE(Readout.GetWeights().allFinite());
    EXPECT_LE(P.diagonal().maxCoeff(), Cfg.RLSMaxPDiagonal * 1.0001f);
    EXPECT_NEAR((Readout.Forward(State) - Target).norm(), 0.0f, 1e-3f);
}

TEST(CognitiveReadoutLearningTest, RewardModulatedUpdateLearnsPolicyFromRewardAlone)
{
    // The learner never sees the target policy, only a scalar reward for the
    // noisy action it took: reward = -|action - Target * state|^2.
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    std::mt19937 Rng(6);
    std::normal_distribution<float> Noise(0.0f, 0.1f);
    const int32 ActionDims = 4;
    const Eigen::MatrixXf Target = RandomMatrix(Rng, ActionDims, 32, 0.3f);

    const float Before = PolicyError(Readout, Target, 0);
    for (int32 t = 0; t < 40000; ++t)
    {
        Eigen::VectorXf State = RandomState(Rng, 32);
        Eigen::VectorXf Exploration(ActionDims);
        for (int32 i = 0; i < ActionDims; ++i)
            Exploration(i) = Noise(Rng);

        Eigen::VectorXf Action = Readout.Forward(State).head(ActionDims) + Exploration;
        float Reward = -(Action - Target * State).squaredNorm();
        Readout.UpdateFromReward(State, Exploration, Reward, 0);
    }
    const float After = PolicyError(Readout, Target, 0);

    EXPECT_LT(After, 0.05f * Before);
    // Only the perturbed outputs learn
    EXPECT_FLOAT_EQ(Readout.GetWeights().bottomRows(12 - ActionDims).norm(), 0.0f);
}

TEST(CognitiveReadoutLearningTest, RewardWithoutExplorationOnlyMovesBaseline)
{
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    std::mt19937 Rng(7);
    const Eigen::VectorXf State = RandomState(Rng, 32);

    const float Advantage = Readout.UpdateFromReward(State, Eigen::VectorXf::Zero(4), 1.0f, 0);

    EXPECT_FLOAT_EQ(Advantage, 1.0f);  // baseline starts at zero
    EXPECT_GT(Readout.GetRewardBaseline(), 0.0f);
    EXPECT_FLOAT_EQ(Readout.GetWeights().norm(), 0.0f);
}

TEST(CognitiveReadoutLearningTest, BoundedExplorationReportsOnlyNoiseThatWasExecuted)
{
    Eigen::VectorXf Out(5), Noise(4);
    Out << 9.0f, 0.2f, 0.9f, 5.0f, -4.0f;  // first output is outside the block
    Noise << 0.3f, 0.3f, -0.4f, 0.5f;
    FCognitiveReadoutNode::ApplyBoundedExploration(Out, Noise, 1.0f, 1);

    EXPECT_FLOAT_EQ(Out(0), 9.0f);
    EXPECT_NEAR(Out(1), 0.5f, 1e-6f);   EXPECT_NEAR(Noise(0), 0.3f, 1e-6f);  // unclipped
    EXPECT_NEAR(Out(2), 1.0f, 1e-6f);   EXPECT_NEAR(Noise(1), 0.1f, 1e-6f);  // partly clipped
    EXPECT_NEAR(Out(3), 0.6f, 1e-6f);   EXPECT_NEAR(Noise(2), -0.4f, 1e-6f); // noise still acts when saturated
    EXPECT_NEAR(Out(4), -0.5f, 1e-6f);  EXPECT_NEAR(Noise(3), 0.5f, 1e-6f);
}

TEST(CognitiveReadoutLearningTest, LimitOutputRowsOnlyPullsBackOvershoot)
{
    std::mt19937 Rng(21);
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    const Eigen::VectorXf State = RandomState(Rng, 32);

    Eigen::VectorXf Wanted = Eigen::VectorXf::Zero(12);
    Wanted(0) = 5.0f; Wanted(1) = -3.0f; Wanted(2) = 0.5f; Wanted(3) = 7.0f;
    Readout.SetWeights(Wanted * State.transpose() / State.squaredNorm());
    const Eigen::MatrixXf Before = Readout.GetWeights();

    Readout.LimitOutputRows(State, 1.0f, 0, 3);
    EXPECT_NEAR(Readout.Forward(State)(0), 4.6f, 1e-4f);  // one step: 10% of the overshoot
    for (int k = 0; k < 200; ++k)
        Readout.LimitOutputRows(State, 1.0f, 0, 3);

    const Eigen::VectorXf Out = Readout.Forward(State);
    EXPECT_NEAR(Out(0), 1.0f, 1e-3f);
    EXPECT_NEAR(Out(1), -1.0f, 1e-3f);
    EXPECT_TRUE(Readout.GetWeights().row(2) == Before.row(2));  // within the limit
    EXPECT_TRUE(Readout.GetWeights().row(3) == Before.row(3));  // outside the block
}

// One action clipped to [-1, 1]. Reward favours +1 until the policy has wound
// up, then favours -1. The policy must be able to change its mind.
TEST(CognitiveReadoutLearningTest, BoundedPolicyRecoversFromSaturation)
{
    std::mt19937 Rng(5);
    std::normal_distribution<float> Normal(0.0f, 0.3f);
    FCognitiveReadoutNode Readout;
    Readout.Initialize(SmallConfig());
    const Eigen::VectorXf State = RandomState(Rng, 32);

    float MaxRaw = 0.0f;
    for (int Phase = 0; Phase < 2; ++Phase)
    {
        const float Direction = Phase == 0 ? 1.0f : -1.0f;
        for (int k = 0; k < 5000; ++k)
        {
            Eigen::VectorXf Out = Readout.Forward(State).head(1);
            MaxRaw = std::max(MaxRaw, std::fabs(Out(0)));
            Eigen::VectorXf Noise(1);
            Noise(0) = Normal(Rng);
            FCognitiveReadoutNode::ApplyBoundedExploration(Out, Noise, 1.0f);
            Readout.UpdateFromReward(State, Noise, Direction * Out(0), 0);
            Readout.LimitOutputRows(State, 1.0f, 0, 1);
        }
        EXPECT_GT(Direction * Readout.Forward(State)(0), 0.8f) << "phase " << Phase;
    }
    EXPECT_LT(MaxRaw, 2.0f);
}
