// AutonomyPipelineHeadlessTests.cpp
// Runs the production FAutonomyPipeline without Unreal. Only its file, humour
// and maths-conversion headers are replaced (Testing/HeadlessPipeline).
// Built as its own target; see the root CMakeLists.txt.

#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <tuple>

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

TEST(TimeCrystalStructureTest, HasThreeDomainsFourLayersThreeScalesThreeComponents)
{
    using namespace TimeCrystalStructure;
    EXPECT_EQ(NumCells, 108);
    std::map<std::tuple<int32, int32, int32, int32>, int32> Counts;
    for (int32 i = 0; i < 512; ++i)
    {
        const FTimeCrystalCell Cell = CellOf(i, 512);
        ++Counts[{static_cast<int32>(Cell.Domain), Cell.Layer, Cell.ScaleSlot, Cell.Component}];
    }
    ASSERT_EQ(Counts.size(), 108u);  // every cell is populated
    for (const auto& [Cell, Count] : Counts)
    {
        EXPECT_GE(Count, 4);
        EXPECT_LE(Count, 5);
    }
    // Scales per layer, as the model generator assigns them
    const int32 Expected[12][3] = {{0, 1, 2}, {1, 2, 3}, {2, 3, 4}, {3, 4, 5}, {4, 5, 6}, {5, 6, 7},
                                   {6, 7, 8}, {7, 8, 0}, {8, 0, 1}, {0, 1, 2}, {1, 2, 3}, {2, 3, 4}};
    for (int32 Layer = 0; Layer < 12; ++Layer)
        for (int32 Slot = 0; Slot < 3; ++Slot)
            EXPECT_EQ(ScaleOf(Layer, Slot), Expected[Layer][Slot]);
}

TEST(TimeCrystalStructureTest, WiringRunsDendriteSomaAxonAndBack)
{
    FEchoReservoirConfig Cfg;
    Cfg.bDomainWiring = true;
    Cfg.bScaleLeaks = true;
    FEchoReservoirNode Reservoir;
    std::srand(1);  // spectral normalization starts from rand()
    Reservoir.Initialize(Cfg);
    auto Domain = [&](int32 Unit) { return TimeCrystalStructure::CellOf(Unit, Cfg.ReservoirSize).Domain; };

    int32 Links[3][3] = {};
    const Eigen::SparseMatrix<float>& W = Reservoir.GetRecurrentWeights();
    for (int32 k = 0; k < W.outerSize(); ++k)
        for (Eigen::SparseMatrix<float>::InnerIterator It(W, k); It; ++It)
            ++Links[static_cast<int32>(Domain(static_cast<int32>(It.col())))][static_cast<int32>(Domain(static_cast<int32>(It.row())))];
    for (int32 From = 0; From < 3; ++From)
        for (int32 To = 0; To < 3; ++To)
            EXPECT_EQ(Links[From][To] > 0, From == To || To == (From + 1) % 3) << From << "->" << To;

    float Slowest = 1.0f, Fastest = 0.0f;
    for (int32 i = 0; i < Cfg.ReservoirSize; ++i)
    {
        EXPECT_EQ(Reservoir.GetInputWeights().row(i).norm() > 0.0f, Domain(i) == ETimeCrystalDomain::Dendrite);
        Slowest = std::min(Slowest, Reservoir.GetLeakRates()(i));
        Fastest = std::max(Fastest, Reservoir.GetLeakRates()(i));
    }
    EXPECT_NEAR(Slowest, 0.123f, 0.001f);  // 48 ticks
    EXPECT_GT(Fastest, 0.99f);

    // Input reaches the soma one tick after the dendrite, the axon one later
    FEchoReservoirNode Quiet;
    std::srand(1);
    Quiet.Initialize(Cfg);
    Eigen::VectorXf Zero = Eigen::VectorXf::Zero(Cfg.InputDim), Pulse = Eigen::VectorXf::Ones(Cfg.InputDim);
    for (int32 t = 0; t < 3; ++t)
    {
        const Eigen::VectorXf Diff = Reservoir.Step(t == 0 ? Pulse : Zero) - Quiet.Step(Zero);
        float Reach[3] = {};
        for (int32 i = 0; i < Cfg.ReservoirSize; ++i)
            Reach[static_cast<int32>(Domain(i))] += std::fabs(Diff(i));
        for (int32 D = 0; D < 3; ++D)
            EXPECT_EQ(Reach[D] > 0.0f, D <= t) << "tick " << t << " domain " << D;
    }
}

TEST(TimeCrystalStructureTest, OscillatorsFollowTheStructure)
{
    FTimeCrystalConfig Cfg;
    Cfg.bEnabled = true;
    Cfg.bFullStructure = true;
    FTimeCrystalNode Node;
    Node.Initialize(Cfg, 108);  // one unit per cell
    Eigen::VectorXf In = Eigen::VectorXf::Zero(32);
    EXPECT_TRUE((Node.Step(In).array() == 1.0f).all());

    In(Cfg.BeatChannel) = 1.0f;
    const Eigen::VectorXf AtBeat = Node.Step(In);
    EXPECT_GE(AtBeat.minCoeff(), 0.0f);
    for (int32 i = 0; i < 108; ++i)
    {
        const FTimeCrystalCell Cell = TimeCrystalStructure::CellOf(i, 108);
        const bool bNextIsSlower = Cell.ScaleSlot < 2 && Cell.Scale < 8;
        const auto Follows = [](int32 Scale) { return Scale >= 3; };  // scales of at least 4 ticks
        const float Own = Follows(Cell.Scale) ? 1.0f + std::cos(6.2831853f * Cell.Component / 3.0f) : 1.0f;
        const float Outer = bNextIsSlower && Follows(Cell.Scale + 1) ? 1.5f : 1.0f;
        EXPECT_NEAR(AtBeat(i), Own * Outer, 1e-4f) << i;
    }
}

TEST(TimeCrystalStructureTest, WholePipelineRunsAndLearnsWithIt)
{
    FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
    Cfg.ActionExplorationStd = 0.3f;
    Cfg.UseTimeCrystalStructure();
    FAutonomyPipeline Pipeline;
    Pipeline.Initialize(Cfg);
    for (int32 t = 0; t < 48; ++t)
    {
        Eigen::VectorXf In = TestInput(t);
        In(Cfg.TimeCrystalConfig.BeatChannel) = t % 24 == 0 ? 1.0f : 0.0f;
        ASSERT_TRUE(Pipeline.Tick(In).allFinite());
        Pipeline.ReceiveReward(t % 2 ? 1.0f : -1.0f);
    }
    EXPECT_GT(Pipeline.GetReadout().GetWeights().topRows(FAutonomyPipeline::NumActionOutputs).norm(), 0.0f);
}

TEST(EnergyBudgetTest, RestsAtTheContractRatioAndDependsOnlyOnElapsedTime)
{
    dte::FEnergyBudgetConfig Cfg;
    Cfg.bEnabled = true;
    dte::FEnergyBudget Idle, Fine, Coarse;
    for (dte::FEnergyBudget* E : {&Idle, &Fine, &Coarse}) E->Initialize(Cfg);
    Idle.Step(0.0f, 0.0f, 1000.0f);
    EXPECT_NEAR(Idle.GetRatio(), 5.0f, 0.01f);
    EXPECT_NEAR(Idle.GetEnergyCharge(), 0.917f, 0.001f);  // contract: healthy is 0.85-0.95

    for (int32 i = 0; i < 100; ++i) Fine.Step(1.0f, 1.0f, 0.05f);
    Coarse.Step(1.0f, 1.0f, 5.0f);
    EXPECT_NEAR(Fine.GetAtp(), Coarse.GetAtp(), 1e-4f);
    EXPECT_LT(Fine.GetRatio(), 5.0f);

    const float Before = Fine.GetAtp();
    Fine.Step(1.0f, 1.0f, 0.0f);
    Fine.Step(1.0f, 1.0f, -1.0f);
    Fine.Step(1.0f, 1.0f, std::nanf(""));
    EXPECT_EQ(Fine.GetAtp(), Before);
}

TEST(EnergyBudgetTest, RegulationAvoidsTheForcedRest)
{
    for (const bool bRegulate : {false, true})
    {
        dte::FEnergyBudgetConfig Cfg;
        Cfg.bEnabled = true;
        Cfg.bRegulate = bRegulate;
        dte::FEnergyBudget Energy;
        Energy.Initialize(Cfg);
        bool bRested = false, bRecovered = false;
        for (int32 t = 0; t < 2000; ++t)
        {
            const bool bWasResting = Energy.IsResting();
            const float Vigor = Energy.GetVigor();
            Energy.Step(Vigor * Vigor, Vigor, 0.1f);
            bRested |= Energy.IsResting();
            if (bWasResting && !Energy.IsResting())
            {
                bRecovered = true;
                EXPECT_GE(Energy.GetRatio(), Cfg.AlarmRatio - 0.01f);
            }
        }
        EXPECT_EQ(bRested, !bRegulate);
        EXPECT_EQ(bRecovered, !bRegulate);
    }
}

TEST(EnergyBudgetTest, PipelineTiresOnlyWithTheBudgetOn)
{
    auto Run = [](bool bEnabled)
    {
        FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
        Cfg.ActionExplorationStd = 0.3f;
        Cfg.EnergyConfig.bEnabled = bEnabled;
        auto Pipeline = std::make_unique<FAutonomyPipeline>();
        std::srand(1);
        Pipeline->Initialize(Cfg);
        // Teach it to move at full speed, so that it uses energy
        for (int32 t = 0; t < 400; ++t)
        {
            EXPECT_TRUE(Pipeline->Tick(TestInput(t)).allFinite());
            Pipeline->TrainReadout(Eigen::VectorXf::Constant(2, 0.7f));
            Pipeline->ReceiveReward(0.0f);
        }
        return Pipeline;
    };
    const auto Free = Run(false);
    EXPECT_EQ(Free->GetTelemetry().EnergyRatio, 5.0f);
    EXPECT_EQ(Free->GetTelemetry().Vigor, 1.0f);

    const auto Tired = Run(true);
    EXPECT_LT(Tired->GetTelemetry().EnergyRatio, 2.0f);
    EXPECT_LT(Tired->GetTelemetry().Vigor, 1.0f);
    EXPECT_FALSE(Tired->GetEnergy().IsResting());
}
