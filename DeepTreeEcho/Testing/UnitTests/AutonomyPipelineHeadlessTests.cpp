// AutonomyPipelineHeadlessTests.cpp
// Runs the production FAutonomyPipeline without Unreal. Only its file, humour
// and maths-conversion headers are replaced (Testing/HeadlessPipeline).
// Built as its own target; see the root CMakeLists.txt.

#include <gtest/gtest.h>
#include <cmath>
#include <memory>

#include "Core/AutonomyPipeline.h"
#include "Core/RhythmTask.h"

namespace
{

std::unique_ptr<FAutonomyPipeline> MakePipeline(float ExplorationStd)
{
    FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
    Cfg.ActionExplorationStd = ExplorationStd;
    auto Pipeline = std::make_unique<FAutonomyPipeline>();
    Pipeline->Initialize(Cfg);
    return Pipeline;
}

Eigen::VectorXf TestInput(int32 Step)
{
    Eigen::VectorXf Input(32);
    for (int32 i = 0; i < 32; ++i)
        Input(i) = std::sin(0.2f * Step + i);
    return Input;
}

} // namespace

// Reflective beats used to recurse without end (Shell.Reflect -> slot 21 ->
// Shell.Reflect) and overflow the stack within the first few ticks.
TEST(AutonomyPipelineHeadlessTest, RunsThroughWholeEchobeatCycles)
{
    auto Pipeline = MakePipeline(0.0f);
    for (int32 t = 0; t < 36; ++t)
    {
        const Eigen::VectorXf Out = Pipeline->Tick(TestInput(t));
        ASSERT_EQ(Out.size(), 30);
        ASSERT_TRUE(Out.allFinite());
    }
    EXPECT_EQ(Pipeline->GetTelemetry().TotalCycles, 36);
    EXPECT_EQ(Pipeline->GetTelemetry().ShellState, EIonShellState::RUNNING);
}

TEST(AutonomyPipelineHeadlessTest, ShellReflectDoesNotReenterOrReviveHaltedShell)
{
    FIonCognitiveShell Shell;
    Shell.Boot();
    int32 Calls = 0;
    Shell.RegisterDispatchHandler(20, TEXT("Reenter"), [&]() { ++Calls; Shell.Reflect(); });
    Shell.Reflect();
    EXPECT_EQ(Calls, 1);
    EXPECT_EQ(Shell.GetState(), EIonShellState::RUNNING);

    Shell.Shutdown();
    Shell.Reflect();
    Shell.Evolve();
    EXPECT_EQ(Calls, 1);
    EXPECT_EQ(Shell.GetState(), EIonShellState::HALTED);
}

TEST(AutonomyPipelineHeadlessTest, RewardTrainsActionsOnlyWhileExploring)
{
    for (const float Std : {0.0f, 0.3f})
    {
        auto Pipeline = MakePipeline(Std);
        for (int32 t = 0; t < 20; ++t)
        {
            Pipeline->Tick(TestInput(t));
            Pipeline->ReceiveReward(t % 2 ? 1.0f : -1.0f);
        }
        const float ActionWeights =
            Pipeline->GetReadout().GetWeights().topRows(FAutonomyPipeline::NumActionOutputs).norm();
        if (Std > 0.0f)
            EXPECT_GT(ActionWeights, 0.0f);
        else
            EXPECT_EQ(ActionWeights, 0.0f);
    }
}

TEST(AutonomyPipelineHeadlessTest, ExploredActionsStayWithinActionLimit)
{
    auto Pipeline = MakePipeline(0.3f);
    // Saturate the policy: huge action weights
    Eigen::MatrixXf W = Pipeline->GetReadout().GetWeights();
    W.topRows(FAutonomyPipeline::NumActionOutputs).setConstant(5.0f);
    Pipeline->GetReadout().SetWeights(W);
    float Moved = 0.0f;
    for (int32 t = 0; t < 30; ++t)
    {
        const Eigen::VectorXf Out = Pipeline->Tick(TestInput(t));
        const auto Actions = Out.head(FAutonomyPipeline::NumActionOutputs);
        EXPECT_LE(Actions.cwiseAbs().maxCoeff(), 1.0f + 1e-6f);
        Moved += Pipeline->GetLastExploration().cwiseAbs().sum();
    }
    EXPECT_GT(Moved, 0.0f);  // noise still acts at the limit
}

TEST(TimeCrystalNodeTest, GainsFollowTheBeatAndStopWithoutOne)
{
    FTimeCrystalConfig Cfg;
    Cfg.bEnabled = true;
    FTimeCrystalNode Node;
    Node.Initialize(Cfg, 512);
    ASSERT_EQ(Node.GetPeriods().size(), 6u);  // 5.3 to 48 ticks
    EXPECT_FLOAT_EQ(Node.GetPeriods().back(), 48.0f);

    Eigen::VectorXf Quiet = Eigen::VectorXf::Zero(32), Beat = Quiet;
    Beat(Cfg.BeatChannel) = 1.0f;

    EXPECT_TRUE((Node.Step(Quiet).array() == 1.0f).all());
    const Eigen::VectorXf AtBeat = Node.Step(Beat);
    EXPECT_TRUE(Node.IsEntrained());
    EXPECT_NEAR(AtBeat.mean(), 1.0f, 0.02f);
    EXPECT_GE(AtBeat.minCoeff(), 0.0f);
    EXPECT_LE(AtBeat.maxCoeff(), 2.0f);

    const Eigen::VectorXf Later = Node.Step(Quiet);
    EXPECT_GT((Later - AtBeat).norm(), 1.0f);
    EXPECT_TRUE(Node.Step(Beat) == AtBeat);  // a new beat restarts the phase

    for (int32 t = 0; t < 49; ++t) Node.Step(Quiet);
    EXPECT_FALSE(Node.IsEntrained());
    EXPECT_TRUE((Node.Step(Quiet).array() == 1.0f).all());
}

TEST(TimeCrystalNodeTest, PipelineIsUnchangedUntilABeatArrives)
{
    auto Run = [](bool bEnabled, int32 BeatAt) {
        FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
        Cfg.TimeCrystalConfig.bEnabled = bEnabled;
        Cfg.bContextWeights = false;  // test the gains alone
        FAutonomyPipeline Pipeline;
        std::srand(3);
        Pipeline.Initialize(Cfg);
        Pipeline.GetReadout().SetWeights(Eigen::MatrixXf::Constant(30, 512, 0.01f));
        Eigen::VectorXf Out;
        for (int32 t = 0; t < 10; ++t)
        {
            Eigen::VectorXf In = 0.3f * TestInput(t);
            In(Cfg.TimeCrystalConfig.BeatChannel) = t == BeatAt ? 1.0f : 0.0f;
            Out = Pipeline.Tick(In);
        }
        return Out;
    };
    EXPECT_TRUE(Run(true, -1) == Run(false, -1));
    EXPECT_FALSE(Run(true, 5) == Run(false, 5));
}

TEST(RhythmTaskTest, AlternatesDirectionWithOneBeatPerCycle)
{
    EXPECT_EQ(dte::RhythmBeatChannel, FTimeCrystalConfig().BeatChannel);
    dte::FRhythmTask Rhythm(3);
    for (int32 t = 0; t < 18; ++t)
    {
        EXPECT_EQ(Rhythm.IsBeat(), t % 6 == 0) << t;
        EXPECT_EQ(Rhythm.Direction(), t % 6 < 3 ? 1.0f : -1.0f) << t;
        Rhythm.Advance();
    }
    dte::FRhythmTask Off;
    Off.Advance();
    EXPECT_FALSE(Off.IsBeat());
    EXPECT_EQ(Off.Direction(), 1.0f);
}

// Learning in one context must leave another's action weights untouched
TEST(ContextWeightsTest, LearningInOneContextDoesNotChangeAnother)
{
    auto Pipeline = MakePipeline(0.3f);
    auto Train = [&](int32 Context) {
        EXPECT_TRUE(Pipeline->SetContext(Context));
        for (int32 t = 0; t < 10; ++t)
        {
            Pipeline->Tick(TestInput(t));
            Pipeline->ReceiveReward(t % 2 ? 1.0f : -1.0f);
        }
        return Eigen::MatrixXf(
            Pipeline->GetReadout().GetWeights().topRows(FAutonomyPipeline::NumActionOutputs));
    };
    const Eigen::MatrixXf First = Train(0);
    const float FirstBaseline = Pipeline->GetReadout().GetRewardBaseline();
    const Eigen::MatrixXf Second = Train(1);
    EXPECT_GT(First.norm(), 0.0f);
    EXPECT_GT((First - Second).norm(), 0.0f);

    Pipeline->SetContext(0);
    Pipeline->Tick(TestInput(0));
    EXPECT_TRUE(Pipeline->GetReadout().GetWeights().topRows(FAutonomyPipeline::NumActionOutputs) == First);
    EXPECT_EQ(Pipeline->GetReadout().GetRewardBaseline(), FirstBaseline);
}

TEST(ContextWeightsTest, NewContextStartsUntrainedAndKeepsOtherOutputs)
{
    auto Pipeline = MakePipeline(0.0f);
    Pipeline->GetReadout().SetWeights(Eigen::MatrixXf::Constant(30, 512, 0.01f));
    Pipeline->SetContext(3);
    Pipeline->Tick(TestInput(0));
    const Eigen::MatrixXf& W = Pipeline->GetReadout().GetWeights();
    EXPECT_EQ(W.topRows(FAutonomyPipeline::NumActionOutputs).norm(), 0.0f);
    EXPECT_GT(W.bottomRows(14).norm(), 0.0f);  // emotion and style are shared
}

TEST(ContextWeightsTest, RejectsContextsOutOfRange)
{
    auto Pipeline = MakePipeline(0.0f);
    EXPECT_FALSE(Pipeline->SetContext(-1));
    EXPECT_FALSE(Pipeline->SetContext(FAutonomyPipeline::MaxContexts));
    EXPECT_TRUE(Pipeline->SetContext(FAutonomyPipeline::MaxContexts - 1));
}

TEST(ContextWeightsTest, FollowingABeatIsItsOwnContext)
{
    FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
    Cfg.TimeCrystalConfig.bEnabled = true;
    FAutonomyPipeline Pipeline;
    Pipeline.Initialize(Cfg);
    Pipeline.Tick(Eigen::VectorXf::Zero(32));
    EXPECT_EQ(Pipeline.GetReadout().GetContext(), 0);
    Eigen::VectorXf Beat = Eigen::VectorXf::Zero(32);
    Beat(Cfg.TimeCrystalConfig.BeatChannel) = 1.0f;
    Pipeline.Tick(Beat);
    EXPECT_EQ(Pipeline.GetReadout().GetContext(), 1);
    for (int32 t = 0; t < 50; ++t) Pipeline.Tick(Eigen::VectorXf::Zero(32));
    EXPECT_EQ(Pipeline.GetReadout().GetContext(), 0);
}
