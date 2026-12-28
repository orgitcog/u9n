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
// Actions are kept within [-1, 1] by ApplyBoundedExploration and
// LimitOutputRows, as in the pipeline (FAutonomyPipelineConfig::ActionLimit).
//
// Compared against: the old rule without that limit, the same agent with learning off (exploration only), and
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
//     DeepTreeEcho/Testing/Benchmarks/ArenaApproachBenchmark.cpp -o arena_bench -pthread
//   ./arena_bench [ticks] [seeds] [first seed]

#include "Inference/DTEReservoirCore.cpp"
#include "Reservoir/NanEcho/DteNodes/CognitiveReadoutNode.h"
#include "Core/RuntimeSensing.h"
#include "Core/ApproachReward.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <thread>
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

constexpr float ActionLimit = 1.0f;  // FAutonomyPipelineConfig::ActionLimit
constexpr int EvalTicks = 5000;      // after training: no noise, no learning

// LearnerUnbounded is the rule used before ActionLimit existed
enum class EPolicy { Learner, LearnerUnbounded, NoLearning, Oracle };

struct FResult
{
    double EarlyReachesPer1k;  // first 10% of ticks
    double LateReachesPer1k;   // last 20% of ticks
    double LateMeanReward;     // last 20% of ticks
    double LateWallFrac;       // share of the last 20% of ticks spent against an arena wall
    double EvalMeanReward;     // trained policy, frozen and without noise
    double LateMeanAbsRaw;     // mean |raw readout output| of actions 0 and 1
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
    double LateWall = 0.0;
    double EvalReward = 0.0;
    double LateAbsRaw = 0.0;
    const bool bLearner = Policy == EPolicy::Learner || Policy == EPolicy::LearnerUnbounded;

    for (int t = 0; t < Ticks + EvalTicks; ++t)
    {
        const bool bEval = t >= Ticks;
        const bool bLate = t >= LateStart && !bEval;
        const float Dist = std::hypot(Tx - Ax, Ty - Ay);
        const float Reward = dte::ComputeApproachReward(PrevDist, Dist, MaxSpeed * Dt);
        if (bLearner && bHavePrev && !bEval)
        {
            Readout.UpdateFromReward(PrevState, PrevExploration, Reward, 0);
            if (Policy == EPolicy::Learner)
            {
                Readout.LimitOutputRows(PrevState, ActionLimit, 0, NumActions);
            }
        }
        if (bEval)
        {
            EvalReward += Reward;
        }
        if (bLate)
        {
            LateReward += Reward;
        }

        if (Dist < ReachRadius)
        {
            if (t < EarlyEnd) ++EarlyReaches;
            if (bLate) ++LateReaches;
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
            if (bLate) LateAbsRaw += 0.5 * (std::fabs(Out(0)) + std::fabs(Out(1)));
            if (!bEval)
            {
                for (int i = 0; i < NumActions; ++i) Exploration(i) = Noise(Rng);
            }
            if (Policy == EPolicy::LearnerUnbounded)
            {
                Out += Exploration;
            }
            else
            {
                FCognitiveReadoutNode::ApplyBoundedExploration(Out, Exploration, ActionLimit);
            }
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

        if (bLate && (std::fabs(Ax) >= ArenaHalf - 1e-3f || std::fabs(Ay) >= ArenaHalf - 1e-3f))
        {
            LateWall += 1.0;
        }

        PrevState = State;
        PrevExploration = Exploration;
        bHavePrev = true;
    }

    const double LateTicks = Ticks - LateStart;
    return {1000.0 * EarlyReaches / EarlyEnd, 1000.0 * LateReaches / LateTicks, LateReward / LateTicks, LateWall / LateTicks,
            EvalReward / EvalTicks, LateAbsRaw / LateTicks};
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
    const int NumSeeds = argc > 2 ? std::max(1, std::atoi(argv[2])) : 10;
    const int FirstSeed = argc > 3 ? std::atoi(argv[3]) : 1;
    const float ExplorationStd = 0.3f;
    const float LearningRate = 0.01f;

    std::printf("Arena approach, %d ticks of %.1fs, reach radius %.0f, arena %.0fx%.0f, seeds %d-%d\n",
                Ticks, Dt, ReachRadius, 2 * ArenaHalf, 2 * ArenaHalf, FirstSeed, FirstSeed + NumSeeds - 1);
    std::printf("Exploration std %.2f, learning rate %.3f\n\n", ExplorationStd, LearningRate);

    const struct { EPolicy P; const char* Name; } Policies[] = {
        {EPolicy::NoLearning, "exploration only"},
        {EPolicy::LearnerUnbounded, "reward learner, unbounded outputs (old rule)"},
        {EPolicy::Learner, "reward learner, bounded outputs"},
        {EPolicy::Oracle, "oracle (straight at)"},
    };
    for (const auto& P : Policies)
    {
        // Seeds are independent, so run them on all cores
        std::vector<FResult> Results(NumSeeds);
        std::atomic<int> Next{0};
        std::vector<std::thread> Workers;
        const int NumWorkers = std::max(1u, std::thread::hardware_concurrency());
        for (int w = 0; w < NumWorkers; ++w)
        {
            Workers.emplace_back([&] {
                for (int i = Next++; i < NumSeeds; i = Next++)
                {
                    Results[i] = Run(P.P, Ticks, static_cast<unsigned>(FirstSeed + i), ExplorationStd, LearningRate);
                }
            });
        }
        for (std::thread& Worker : Workers) Worker.join();

        std::vector<double> E, L, R, W, V, A;
        for (const FResult& Res : Results)
        {
            V.push_back(Res.EvalMeanReward);
            A.push_back(Res.LateMeanAbsRaw);
            E.push_back(Res.EarlyReachesPer1k);
            L.push_back(Res.LateReachesPer1k);
            R.push_back(Res.LateMeanReward);
            W.push_back(Res.LateWallFrac);
        }
        double Em, Es, Lm, Ls, Rm, Rs, Vm, Vs, Am, As;
        MeanStd(V, Vm, Vs); MeanStd(A, Am, As);
        MeanStd(E, Em, Es); MeanStd(L, Lm, Ls); MeanStd(R, Rm, Rs);
        std::printf("%s\n  reaches/1k: first 10%% %.1f +/- %.1f, last 20%% %.1f +/- %.1f\n"
                    "  mean reward, last 20%%: %.3f +/- %.3f\n  mean reward, frozen policy without noise: %.3f +/- %.3f\n"
                    "  mean |raw output|, last 20%%: %.2f\n"
                    "  per seed (reward / frozen reward / share of time at a wall):",
                    P.Name, Em, Es, Lm, Ls, Rm, Rs, Vm, Vs, Am);
        for (size_t i = 0; i < R.size(); ++i) std::printf(" %.3f/%.3f/%.2f", R[i], V[i], W[i]);
        std::printf("\n\n");
        std::fflush(stdout);
    }
    return 0;
}
