// ArenaPipelineBenchmark.cpp
// The DTE test arena's approach task, run on the real FAutonomyPipeline (the
// object UDeepTreeEchoCore ticks), not on a reservoir + readout stand-in as
// in ArenaApproachBenchmark.cpp. It includes the pipeline's identity mixing,
// somatic feedback, agent-arena feedback loop, emotion learning and echobeats.
//
// Per tick, in the order ADTETestArenaAgent uses: ReceiveReward for the last
// action, sense, Tick, move from actions 0 and 1 as with bDriveOwnerMovement.
// Only the engine-bound file, humour and maths headers are replaced; see
// DeepTreeEcho/Testing/HeadlessPipeline/README.md.
//
// Build (no Unreal Engine):
//   g++ -std=c++20 -O3 -DNDEBUG -march=native -w -pthread \
//     -I DeepTreeEcho/Testing/HeadlessPipeline -I DeepTreeEcho/Testing/UEStubs \
//     -I DeepTreeEcho -I DeepTreeEcho/Reservoir -I ThirdParty/npu/npu/fhp \
//     -I ReservoirEcho/external/taskflow-3.8.0/3rd-party/eigen-3.3.7 \
//     DeepTreeEcho/Testing/Benchmarks/ArenaPipelineBenchmark.cpp \
//     DeepTreeEcho/Streams/IonDevice/ion-device-unit.cpp \
//     ThirdParty/npu/npu/fhp/virtual-device.cpp -o arena_pipeline
//   ./arena_pipeline [ticks] [seeds] [first seed] [ticks per second] [off]
//
// After training, two test phases run without rewards (noise stays on): the
// same task, then a target moving at 200 cm/s, which was never trained on.
// "off" runs without rewards, as a no-learning baseline.

#include "Core/AutonomyPipeline.h"
#include "Core/RuntimeSensing.h"
#include "Core/ApproachReward.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

namespace
{

constexpr float MaxSpeed = 600.0f;
constexpr float ArenaHalf = 2000.0f;
constexpr float ReachRadius = 150.0f;
constexpr float TestTargetSpeed = 200.0f;
constexpr float TestSeconds = 300.0f;
constexpr float SenseRadius = 10000.0f;  // ADTETestArenaAgent's Core->SenseRadius

struct FResult
{
    double Reward[5] = {};  // mean reward in each fifth of the run
    double Test[2] = {};    // mean reward without learning: static, moving target
    int LateReaches = 0;
    double LateWall = 0.0;
    double LateSeconds = 0.0;
};

FResult Run(int Ticks, unsigned Seed, float Dt, bool bLearn)
{
    // Eigen's Random() draws the feedback weights from rand(), so seed it and
    // build one pipeline at a time to keep runs reproducible
    static std::mutex InitMutex;
    FAutonomyPipeline Pipeline;
    {
        std::lock_guard<std::mutex> Lock(InitMutex);
        std::srand(Seed);
        FAutonomyPipelineConfig Cfg = FAutonomyPipelineConfig::Default();
        Cfg.ReservoirConfig.Seed = Seed;
        Cfg.ExplorationSeed = Seed * 31u + 7u;
        Cfg.ActionExplorationStd = 0.3f;  // ADTETestArenaAgent::ExplorationStd
        Cfg.BackupInterval = 0;
        Pipeline.Initialize(Cfg);
    }

    std::mt19937 Rng(Seed * 7919u + 3u);
    std::uniform_real_distribution<float> Pos(-ArenaHalf, ArenaHalf);
    float Ax = 0, Ay = 0, Vx = 0, Vy = 0;
    float Tx = Pos(Rng), Ty = Pos(Rng);
    float PrevDist = -1.0f;

    FResult Out;
    const int LateStart = Ticks - Ticks / 5;
    const int TestTicks = static_cast<int>(TestSeconds / Dt);
    float Heading = 0.0f;
    for (int t = 0; t < Ticks + 2 * TestTicks; ++t)
    {
        const int Phase = t < Ticks ? 0 : (t < Ticks + TestTicks ? 1 : 2);
        const float Dist = std::hypot(Tx - Ax, Ty - Ay);
        if (PrevDist >= 0.0f)
        {
            const float Reward = dte::ComputeApproachReward(PrevDist, Dist, MaxSpeed * Dt);
            if (bLearn && Phase == 0)
            {
                Pipeline.ReceiveReward(Reward);
            }
            if (Phase > 0)
            {
                Out.Test[Phase - 1] += Reward / TestTicks;
            }
            else Out.Reward[std::min(4, static_cast<int>(5LL * t / Ticks))] += Reward / (Ticks / 5.0);
        }
        if (Dist < ReachRadius)
        {
            Out.LateReaches += t >= LateStart && Phase == 0;
            Heading = Pos(Rng) / ArenaHalf * 3.14159265f;
            Tx = Pos(Rng);
            Ty = Pos(Rng);
            PrevDist = -1.0f;
        }
        else
        {
            PrevDist = Dist;
        }
        if (Phase == 2)
        {
            const float Nx = Tx + TestTargetSpeed * Dt * std::cos(Heading);
            const float Ny = Ty + TestTargetSpeed * Dt * std::sin(Heading);
            if (std::fabs(Nx) > ArenaHalf || std::fabs(Ny) > ArenaHalf)
            {
                Heading += 2.0f;  // turn at the wall
            }
            else
            {
                Tx = Nx;
                Ty = Ny;
            }
            // Credit only the agent's own movement, not the target's
            PrevDist = std::hypot(Tx - Ax, Ty - Ay);
        }

        dte::FRuntimeSenseFrame Frame;
        Frame.Velocity = {Vx, Vy, 0.0f};
        Frame.NearbyOffsets.push_back({Tx - Ax, Ty - Ay, 0.0f});
        dte::FRuntimeSenseConfig SenseCfg;
        SenseCfg.MaxSpeed = MaxSpeed;
        SenseCfg.SenseRadius = SenseRadius;
        const std::vector<float> Sensed = dte::EncodeRuntimeSenses(Frame, SenseCfg);
        const Eigen::VectorXf Action =
            Pipeline.Tick(Eigen::Map<const Eigen::VectorXf>(Sensed.data(), Sensed.size()));

        Vx = std::clamp(Action(0), -1.0f, 1.0f) * MaxSpeed;
        Vy = std::clamp(Action(1), -1.0f, 1.0f) * MaxSpeed;
        const float Speed = std::hypot(Vx, Vy);
        if (Speed > MaxSpeed) { Vx *= MaxSpeed / Speed; Vy *= MaxSpeed / Speed; }
        Ax = std::clamp(Ax + Vx * Dt, -ArenaHalf, ArenaHalf);
        Ay = std::clamp(Ay + Vy * Dt, -ArenaHalf, ArenaHalf);
        if (t >= LateStart && Phase == 0 && (std::fabs(Ax) >= ArenaHalf - 1e-3f || std::fabs(Ay) >= ArenaHalf - 1e-3f))
        {
            Out.LateWall += 1.0 / (Ticks - LateStart);
        }
    }
    Out.LateSeconds = (Ticks - LateStart) * Dt;
    return Out;
}

} // namespace

int main(int argc, char** argv)
{
    const int Ticks = argc > 1 ? std::atoi(argv[1]) : 50000;
    const int NumSeeds = argc > 2 ? std::max(1, std::atoi(argv[2])) : 10;
    const int FirstSeed = argc > 3 ? std::atoi(argv[3]) : 1;
    const float Rate = argc > 4 ? std::max(1.0, std::atof(argv[4])) : 10.0f;
    const bool bLearn = argc <= 5;

    std::vector<FResult> Results(NumSeeds);
    std::atomic<int> Next{0};
    std::vector<std::thread> Workers;
    const int NumWorkers = std::max(1u, std::thread::hardware_concurrency());
    for (int w = 0; w < NumWorkers; ++w)
    {
        Workers.emplace_back([&] {
            for (int i = Next++; i < NumSeeds; i = Next++)
                Results[i] = Run(Ticks, static_cast<unsigned>(FirstSeed + i), 1.0f / Rate, bLearn);
        });
    }
    for (std::thread& Worker : Workers) Worker.join();

    std::printf("FAutonomyPipeline arena approach: %d ticks at %.0f/s, %s\n", Ticks, Rate, bLearn ? "learning" : "no learning");
    std::printf("seed  reward by fifth of the run          reaches/min (last)  wall share (last)  test static  test moving\n");
    for (int i = 0; i < NumSeeds; ++i)
    {
        const FResult& R = Results[i];
        std::printf("%4d  %6.3f %6.3f %6.3f %6.3f %6.3f  %18.1f  %17.2f  %11.3f  %11.3f\n", FirstSeed + i, R.Reward[0], R.Reward[1],
                    R.Reward[2], R.Reward[3], R.Reward[4], 60.0 * R.LateReaches / R.LateSeconds, R.LateWall, R.Test[0], R.Test[1]);
    }
    return 0;
}
