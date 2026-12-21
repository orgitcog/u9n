// RewardLearningBenchmark.cpp
// Task-level benchmark of Deep Tree Echo's learning loop: can the production
// readout (FCognitiveReadoutNode) learn a delayed-recall task from reward alone?
//
// Each trial shows one of 4 cues for one step, then D blank steps, then a "go"
// signal. At "go" the agent picks the cue it saw: argmax of readout outputs
// 0..3 plus Gaussian exploration noise. Reward is 1 if right, else 0; chance
// is 25%. Learning uses FCognitiveReadoutNode::UpdateFromReward, the update
// FAutonomyPipeline::ReceiveReward applies. As an upper bound, the same setup
// learns with supervised RLS (UpdateOnlineRows) toward the correct one-hot.
//
// The reservoir is DTEReservoirCore configured like the live pipeline
// (FAutonomyPipelineConfig::Default): 512 units, spectral radius 0.95,
// leak 0.3, 10% connectivity. Results are reported in
// DEEP_TREE_ECHO_AGI_EVALUATION.md.
//
// Standalone (no Unreal Engine):
//   g++ -std=c++20 -O2 -DNDEBUG \
//     -I DeepTreeEcho/Testing/UEStubs -I DeepTreeEcho -I DeepTreeEcho/Reservoir \
//     -I ReservoirEcho/external/taskflow-3.8.0/3rd-party/eigen-3.3.7 \
//     DeepTreeEcho/Testing/Benchmarks/RewardLearningBenchmark.cpp -o reward_bench
//   ./reward_bench [trials] [delays...]

#include "Inference/DTEReservoirCore.cpp"
#include "Reservoir/NanEcho/DteNodes/CognitiveReadoutNode.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace
{

constexpr int NumCues = 4;
constexpr int InputDim = NumCues + 1;  // one-hot cue + go signal
constexpr int ReservoirDim = 512;
constexpr int InterTrialSteps = 3;

enum class ELearner { Reward, Supervised };

struct FResult
{
    double FinalAccuracy;  // over the last 20% of trials
};

FResult RunTask(int Delay, int Trials, ELearner Learner, unsigned Seed,
                float ExplorationStd, float LearningRate)
{
    dte::DTEReservoirCore Reservoir;
    Reservoir.initialize(InputDim, ReservoirDim, 0.95, 0.3, 0.9, 1.0, Seed);

    FCognitiveReadoutConfig Cfg;
    Cfg.InputDim = ReservoirDim;
    Cfg.OutputDim = NumCues;
    Cfg.RewardLearningRate = LearningRate;
    FCognitiveReadoutNode Readout;
    Readout.Initialize(Cfg);

    std::mt19937 Rng(Seed * 7919u + 1u);
    std::uniform_int_distribution<int> CueDist(0, NumCues - 1);
    std::normal_distribution<float> Noise(0.0f, ExplorationStd);

    auto Step = [&](const Eigen::VectorXd& In) {
        return Reservoir.update(In).cast<float>().eval();
    };

    const int Tail = Trials / 5;
    int TailCorrect = 0;
    for (int Trial = 0; Trial < Trials; ++Trial)
    {
        const int Cue = CueDist(Rng);
        Eigen::VectorXd In = Eigen::VectorXd::Zero(InputDim);
        In(Cue) = 1.0;
        Step(In);

        In.setZero();
        for (int d = 0; d < Delay; ++d)
            Step(In);

        In(NumCues) = 1.0;  // go
        const Eigen::VectorXf State = Step(In);

        Eigen::VectorXf Out = Readout.Forward(State);
        Eigen::VectorXf Exploration = Eigen::VectorXf::Zero(NumCues);
        if (Learner == ELearner::Reward)
        {
            for (int i = 0; i < NumCues; ++i)
                Exploration(i) = Noise(Rng);
        }
        Eigen::Index Action;
        (Out + Exploration).maxCoeff(&Action);
        const bool Correct = (Action == Cue);

        if (Learner == ELearner::Reward)
        {
            Readout.UpdateFromReward(State, Exploration, Correct ? 1.0f : 0.0f, 0);
        }
        else
        {
            Eigen::VectorXf Target = Eigen::VectorXf::Zero(NumCues);
            Target(Cue) = 1.0f;
            Readout.UpdateOnlineRows(State, Target, 0);
        }

        if (Trial >= Trials - Tail && Correct)
            ++TailCorrect;

        In.setZero();
        for (int s = 0; s < InterTrialSteps; ++s)
            Step(In);
    }
    return {static_cast<double>(TailCorrect) / Tail};
}

void MeanStd(const std::vector<double>& V, double& M, double& S)
{
    M = 0; for (double x : V) M += x; M /= V.size();
    S = 0; for (double x : V) S += (x - M) * (x - M); S = std::sqrt(S / V.size());
}

} // namespace

int main(int argc, char** argv)
{
    const int Trials = argc > 1 ? std::atoi(argv[1]) : 4000;
    std::vector<int> Delays;
    for (int i = 2; i < argc; ++i)
        Delays.push_back(std::atoi(argv[i]));
    if (Delays.empty())
        Delays = {0, 5, 10, 20};
    const unsigned Seeds[] = {1, 2, 3};
    const float ExplorationStd = 0.3f;
    const float LearningRate = 0.01f;

    std::printf("Delayed cue recall, 4 cues (chance 25%%), %d trials, accuracy over the last 20%%, 3 seeds\n", Trials);
    std::printf("Reward learner: exploration std %.2f, learning rate %.3f\n\n", ExplorationStd, LearningRate);
    std::printf("%6s  %24s  %24s\n", "delay", "reward only", "supervised (upper bound)");
    for (int Delay : Delays)
    {
        std::vector<double> R, Sv;
        for (unsigned Seed : Seeds)
        {
            R.push_back(RunTask(Delay, Trials, ELearner::Reward, Seed, ExplorationStd, LearningRate).FinalAccuracy);
            Sv.push_back(RunTask(Delay, Trials, ELearner::Supervised, Seed, ExplorationStd, LearningRate).FinalAccuracy);
        }
        double Rm, Rs, Sm, Ss;
        MeanStd(R, Rm, Rs);
        MeanStd(Sv, Sm, Ss);
        std::printf("%6d  %15.1f%% +/- %4.1f  %15.1f%% +/- %4.1f\n", Delay, 100 * Rm, 100 * Rs, 100 * Sm, 100 * Ss);
        std::fflush(stdout);
    }
    return 0;
}
