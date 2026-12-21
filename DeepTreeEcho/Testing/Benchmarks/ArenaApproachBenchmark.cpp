// ArenaApproachBenchmark.cpp
// Headless version of the DTE test arena (ADTETestArenaGameMode): can the
// production readout learn to steer toward a target from the approach reward
// alone?
//
// Each tick the agent senses itself and the target with dte::EncodeRuntimeSenses
// (what UDeepTreeEchoCore feeds the pipeline), a reservoir configured like the
// live pipeline turns that into a state, and FCognitiveReadoutNode outputs 16
// action preferences plus Gaussian exploration (as with ActionExplorationStd).
// Actions 0 and 1 are forward and right speed, as with bDriveOwnerMovement.
// The next tick's dte::ComputeApproachReward is applied with
// UpdateFromReward, the update FAutonomyPipeline::ReceiveReward uses. When the
// agent gets within ReachRadius the target respawns elsewhere.
//
// Compared against: the same agent with learning off (exploration only), and
// an oracle that moves straight at the target.
//
// Not modelled: the live pipeline's identity-context mixing, somatic
// feedback and echobeat streams; the reservoir is DTEReservoirCore, as in
// RewardLearningBenchmark.cpp, not EchoReservoirNode.
//
// Standalone (no Unreal Engine):
//   g++ -std=c++20 -O2 -DNDEBUG \
//     -I DeepTreeEcho/Testing/UEStubs -I DeepTreeEcho -I DeepTreeEcho/Reservoir \
//     -I ReservoirEcho/external/taskflow-3.8.0/3rd-party/eigen-3.3.7 \
//     DeepTreeEcho/Testing/Benchmarks/ArenaApproachBenchmark.cpp -o arena_bench
//   ./arena_bench [ticks]

#include "Inference/DTEReservoirCore.cpp"
#include "Reservoir/NanEcho/DteNodes/CognitiveReadoutNode.h"
#include "Core/RuntimeSensing.h"
#include "Core/ApproachReward.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace
{

constexpr int SenseDim = 17;      // the populated part of the 32-wide input
constexpr int ReservoirDim = 512;
constexpr int NumActions = 16;
constexpr float Dt = 0.1f;        // seconds per pipeline tick
constexpr float MaxSpeed = 600.0f;
constexpr float ArenaHalf = 2000.0f;
constexpr float ReachRadius = 150.0f;

enum class EPolicy { Learner, NoLearning, Oracle };

struct FResult
{
    double EarlyReachesPer1k;  // first 10% of ticks
    double LateReachesPer1k;   // last 20% of ticks
    double LateMeanReward;     // last 20% of ticks
};

FResult Run(EPolicy Policy, int Ticks, unsigned Seed, float ExplorationStd, float LearningRate)
{
    dte::DTEReservoirCore Reservoir;
    Reservoir.initialize(SenseDim, ReservoirDim, 0.95, 0.3, 0.9, 1.0, Seed);

    FCognitiveReadoutConfig Cfg;
    Cfg.InputDim = ReservoirDim;
    Cfg.OutputDim = NumActions;
    Cfg.RewardLearningRate = LearningRate;
    FCognitiveReadoutNode Readout;
    Readout.Initialize(Cfg);

    std::mt19937 Rng(Seed * 7919u + 3u);
    std::uniform_real_distribution<float> Pos(-ArenaHalf, ArenaHalf);
    std::normal_distribution<float> Noise(0.0f, ExplorationStd);

    float Ax = 0, Ay = 0, Vx = 0, Vy = 0;
    float Tx = Pos(Rng), Ty = Pos(Rng);
    float PrevDist = -1.0f;

    Eigen::VectorXf PrevState;
    Eigen::VectorXf PrevExploration = Eigen::VectorXf::Zero(NumActions);
    bool bHavePrev = false;

    const int EarlyEnd = Ticks / 10;
    const int LateStart = Ticks - Ticks / 5;
    int EarlyReaches = 0, LateReaches = 0;
    double LateReward = 0.0;

    for (int t = 0; t < Ticks; ++t)
    {
        const float Dist = std::hypot(Tx - Ax, Ty - Ay);
        const float Reward = dte::ComputeApproachReward(PrevDist, Dist, MaxSpeed * Dt);
        if (Policy == EPolicy::Learner && bHavePrev)
        {
            Readout.UpdateFromReward(PrevState, PrevExploration, Reward, 0);
        }
        if (t >= LateStart)
        {
            LateReward += Reward;
        }

        if (Dist < ReachRadius)
        {
            if (t < EarlyEnd) ++EarlyReaches;
            if (t >= LateStart) ++LateReaches;
            Tx = Pos(Rng);
            Ty = Pos(Rng);
            PrevDist = -1.0f; // new target: no progress to credit next tick
        }
        else
        {
            PrevDist = Dist;
        }

        // Sense (owner faces +X; the pawn's rotation is fixed in the arena)
        dte::FRuntimeSenseFrame Frame;
        Frame.Velocity = {Vx, Vy, 0.0f};
        Frame.NearbyOffsets.push_back({Tx - Ax, Ty - Ay, 0.0f});
        dte::FRuntimeSenseConfig SenseCfg;
        SenseCfg.MaxSpeed = MaxSpeed;
        SenseCfg.SenseRadius = 4.0f * ArenaHalf;
        const std::vector<float> Sensed = dte::EncodeRuntimeSenses(Frame, SenseCfg);
        Eigen::VectorXd In(SenseDim);
        for (int i = 0; i < SenseDim; ++i) In(i) = Sensed[i];

        const Eigen::VectorXf State = Reservoir.update(In).cast<float>().eval();

        float Fwd = 0, Right = 0;
        Eigen::VectorXf Exploration = Eigen::VectorXf::Zero(NumActions);
        if (Policy == EPolicy::Oracle)
        {
            const float D = std::max(1e-3f, std::hypot(Tx - Ax, Ty - Ay));
            Fwd = (Tx - Ax) / D;
            Right = (Ty - Ay) / D;
        }
        else
        {
            Eigen::VectorXf Out = Readout.Forward(State);
            for (int i = 0; i < NumActions; ++i) Exploration(i) = Noise(Rng);
            Out += Exploration;
            Fwd = std::max(-1.0f, std::min(1.0f, Out(0)));
            Right = std::max(-1.0f, std::min(1.0f, Out(1)));
        }

        // Move (forward = +X, right = +Y, as in UE's frame); cap total speed
        Vx = Fwd * MaxSpeed;
        Vy = Right * MaxSpeed;
        const float Speed = std::hypot(Vx, Vy);
        if (Speed > MaxSpeed) { Vx *= MaxSpeed / Speed; Vy *= MaxSpeed / Speed; }
        Ax = std::max(-ArenaHalf, std::min(ArenaHalf, Ax + Vx * Dt));
        Ay = std::max(-ArenaHalf, std::min(ArenaHalf, Ay + Vy * Dt));

        PrevState = State;
        PrevExploration = Exploration;
        bHavePrev = true;
    }

    const double LateTicks = Ticks - LateStart;
    return {1000.0 * EarlyReaches / EarlyEnd, 1000.0 * LateReaches / LateTicks, LateReward / LateTicks};
}

void MeanStd(const std::vector<double>& V, double& M, double& S)
{
    M = 0; for (double x : V) M += x; M /= V.size();
    S = 0; for (double x : V) S += (x - M) * (x - M); S = std::sqrt(S / V.size());
}

} // namespace

int main(int argc, char** argv)
{
    const int Ticks = argc > 1 ? std::atoi(argv[1]) : 50000;
    const unsigned Seeds[] = {1, 2, 3};
    const float ExplorationStd = 0.3f;
    const float LearningRate = 0.01f;

    std::printf("Arena approach, %d ticks of %.1fs, reach radius %.0f, arena %.0fx%.0f, 3 seeds\n",
                Ticks, Dt, ReachRadius, 2 * ArenaHalf, 2 * ArenaHalf);
    std::printf("Exploration std %.2f, learning rate %.3f\n\n", ExplorationStd, LearningRate);
    std::printf("%-22s %22s %22s %22s\n", "policy", "reaches/1k (first 10%)", "reaches/1k (last 20%)", "mean reward (last 20%)");

    const struct { EPolicy P; const char* Name; } Policies[] = {
        {EPolicy::NoLearning, "exploration only"},
        {EPolicy::Learner, "reward learner"},
        {EPolicy::Oracle, "oracle (straight at)"},
    };
    for (const auto& P : Policies)
    {
        std::vector<double> E, L, R;
        for (unsigned Seed : Seeds)
        {
            const FResult Res = Run(P.P, Ticks, Seed, ExplorationStd, LearningRate);
            E.push_back(Res.EarlyReachesPer1k);
            L.push_back(Res.LateReachesPer1k);
            R.push_back(Res.LateMeanReward);
        }
        double Em, Es, Lm, Ls, Rm, Rs;
        MeanStd(E, Em, Es); MeanStd(L, Lm, Ls); MeanStd(R, Rm, Rs);
        std::printf("%-22s %14.1f +/- %4.1f %14.1f +/- %4.1f %14.3f +/- %.3f   per seed:",
                    P.Name, Em, Es, Lm, Ls, Rm, Rs);
        for (double r : R) std::printf(" %.3f", r);
        std::printf("\n");
        std::fflush(stdout);
    }
    return 0;
}
