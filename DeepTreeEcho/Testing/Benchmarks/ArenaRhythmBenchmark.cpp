// ArenaRhythmBenchmark.cpp
// The test arena's second task (Core/RhythmTask.h), on the real
// FAutonomyPipeline: approach the target, then retreat, on a beat given once
// per cycle. Measures three things per seed:
//   scratch   reward on the rhythm task, learned from nothing
//   transfer  the same, after first learning the approach task
//   retained  reward on the approach task (learning off) before and after
//             learning the rhythm task
//
// Agents: "plain" is the pipeline as shipped; "crystal" adds
// FTimeCrystalNode, nested oscillators started by the beat.
//
// Build as ArenaPipelineBenchmark.cpp describes, with this file instead, then
//   ./arena_rhythm plain|crystal [learning rate] [first seed] [seeds] [half cycle]

#include "Core/AutonomyPipeline.h"
#include "Core/ApproachReward.h"
#include "Core/RhythmTask.h"
#include "Core/RuntimeSensing.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

namespace
{

constexpr float Dt = 0.1f;
constexpr float MaxSpeed = 600.0f;
constexpr float ArenaHalf = 2000.0f;
constexpr float ReachRadius = 150.0f;
constexpr int ApproachTicks = 30000;
constexpr int RhythmTicks = 50000;
constexpr int TestTicks = 3000;

class FArena
{
public:
    FArena(unsigned Seed, bool bCrystal, float LearningRate) : Rng(Seed * 7919u + 3u)
    {
        // The pipeline draws its feedback weights from rand()
        static std::mutex InitMutex;
        std::lock_guard<std::mutex> Lock(InitMutex);
        std::srand(Seed);
        FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
        Cfg.ReservoirConfig.Seed = Seed;
        Cfg.ExplorationSeed = Seed * 31u + 7u;
        Cfg.ActionExplorationStd = 0.3f;
        Cfg.BackupInterval = 0;
        Cfg.ReadoutConfig.RewardLearningRate = LearningRate;
        Cfg.TimeCrystalConfig.bEnabled = bCrystal;
        Pipeline.Initialize(Cfg);
        MoveTarget();
    }

    /** Run a task (HalfCycle 0 = approach); returns mean reward over the last LastTicks */
    double Run(int HalfCycle, int Ticks, bool bLearn, int LastTicks)
    {
        dte::FRhythmTask Rhythm(HalfCycle);
        PrevDist = -1.0f;
        float PrevDirection = 1.0f;
        double Sum = 0.0;
        for (int t = 0; t < Ticks; ++t)
        {
            const float Dist = std::hypot(Tx - Ax, Ty - Ay);
            if (PrevDist >= 0.0f)
            {
                const float Reward = PrevDirection * dte::ComputeApproachReward(PrevDist, Dist, MaxSpeed * Dt);
                if (bLearn) Pipeline.ReceiveReward(Reward);
                if (t >= Ticks - LastTicks) Sum += Reward;
            }
            PrevDist = Dist;
            if (Dist < ReachRadius)
            {
                MoveTarget();
                PrevDist = -1.0f;
            }

            dte::FRuntimeSenseFrame Frame;
            Frame.Velocity = {Vx, Vy, 0.0f};
            Frame.NearbyOffsets.push_back({Tx - Ax, Ty - Ay, 0.0f});
            dte::FRuntimeSenseConfig SenseCfg;
            SenseCfg.MaxSpeed = MaxSpeed;
            SenseCfg.SenseRadius = 10000.0f;
            std::vector<float> Sensed = dte::EncodeRuntimeSenses(Frame, SenseCfg);
            Sensed[dte::RhythmBeatChannel] = Rhythm.IsBeat() ? 1.0f : 0.0f;
            PrevDirection = Rhythm.Direction();
            Rhythm.Advance();

            const Eigen::VectorXf Action =
                Pipeline.Tick(Eigen::Map<const Eigen::VectorXf>(Sensed.data(), Sensed.size()));
            Vx = std::clamp(Action(0), -1.0f, 1.0f) * MaxSpeed;
            Vy = std::clamp(Action(1), -1.0f, 1.0f) * MaxSpeed;
            const float Speed = std::hypot(Vx, Vy);
            if (Speed > MaxSpeed) { Vx *= MaxSpeed / Speed; Vy *= MaxSpeed / Speed; }
            Ax = std::clamp(Ax + Vx * Dt, -ArenaHalf, ArenaHalf);
            Ay = std::clamp(Ay + Vy * Dt, -ArenaHalf, ArenaHalf);
        }
        return Sum / LastTicks;
    }

private:
    void MoveTarget()
    {
        std::uniform_real_distribution<float> Pos(-ArenaHalf, ArenaHalf);
        Tx = Pos(Rng);
        Ty = Pos(Rng);
    }

    FAutonomyPipeline Pipeline;
    std::mt19937 Rng;
    float Ax = 0, Ay = 0, Vx = 0, Vy = 0, Tx = 0, Ty = 0, PrevDist = -1.0f;
};

struct FResult
{
    double Scratch[2], Transfer[2], Before, After;  // [0] early, [1] final
};

FResult RunSeed(unsigned Seed, bool bCrystal, float LearningRate, int HalfCycle)
{
    constexpr int Fifth = RhythmTicks / 5;
    FResult R;
    {
        FArena Fresh(Seed, bCrystal, LearningRate);
        R.Scratch[0] = Fresh.Run(HalfCycle, Fifth, true, Fifth);
        R.Scratch[1] = Fresh.Run(HalfCycle, RhythmTicks - Fifth, true, Fifth);
    }
    FArena Trained(Seed, bCrystal, LearningRate);
    Trained.Run(0, ApproachTicks, true, 1);
    R.Before = Trained.Run(0, TestTicks, false, TestTicks);
    R.Transfer[0] = Trained.Run(HalfCycle, Fifth, true, Fifth);
    R.Transfer[1] = Trained.Run(HalfCycle, RhythmTicks - Fifth, true, Fifth);
    R.After = Trained.Run(0, TestTicks, false, TestTicks);
    return R;
}

} // namespace

int main(int argc, char** argv)
{
    const bool bCrystal = argc > 1 && std::strcmp(argv[1], "crystal") == 0;
    const float LearningRate = argc > 2 ? static_cast<float>(std::atof(argv[2])) : 0.01f;
    const int FirstSeed = argc > 3 ? std::atoi(argv[3]) : 1;
    const int NumSeeds = argc > 4 ? std::max(1, std::atoi(argv[4])) : 4;
    const int HalfCycle = argc > 5 ? std::max(1, std::atoi(argv[5])) : 12;

    std::vector<FResult> Results(NumSeeds);
    std::atomic<int> Next{0};
    std::vector<std::thread> Workers;
    for (unsigned w = 0; w < std::max(1u, std::thread::hardware_concurrency()); ++w)
    {
        Workers.emplace_back([&] {
            for (int i = Next++; i < NumSeeds; i = Next++)
                Results[i] = RunSeed(static_cast<unsigned>(FirstSeed + i), bCrystal, LearningRate, HalfCycle);
        });
    }
    for (std::thread& Worker : Workers) Worker.join();

    std::printf("%s, learning rate %g, half cycle %d ticks\n", bCrystal ? "crystal" : "plain", LearningRate, HalfCycle);
    std::printf("seed  rhythm scratch: early final  after approach: early final  approach: before after\n");
    for (int i = 0; i < NumSeeds; ++i)
    {
        const FResult& R = Results[i];
        std::printf("%4d  %20.3f %6.3f  %20.3f %6.3f  %16.3f %6.3f\n", FirstSeed + i, R.Scratch[0], R.Scratch[1],
                    R.Transfer[0], R.Transfer[1], R.Before, R.After);
    }
    return 0;
}
