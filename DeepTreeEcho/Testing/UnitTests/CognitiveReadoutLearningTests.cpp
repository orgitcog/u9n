// CognitiveReadoutLearningTests.cpp
// Tests the production FCognitiveReadoutNode learning rules (not a mock):
// supervised RLS, partial-output RLS, P-matrix stability, and the
// reward-modulated update used by FAutonomyPipeline::ReceiveReward.
//
// Built as its own target (see root CMakeLists.txt) because the node includes
// CoreMinimal.h, resolved here by the stand-in in DeepTreeEcho/Testing/UEStubs.

#include <gtest/gtest.h>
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
