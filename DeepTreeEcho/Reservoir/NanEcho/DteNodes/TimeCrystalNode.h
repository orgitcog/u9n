#pragma once

/**
 * TimeCrystalNode — nested oscillators that give the readout a sense of phase.
 *
 * "Approach on the first half of the beat, retreat on the second" needs the
 * product of phase and direction. After a single beat the reservoir carries
 * that product only faintly: enough for supervised learning, but not for the
 * much noisier learning from reward (ArenaRhythmBenchmark.cpp). This node
 * makes it strong, by multiplying each unit by the gain of an oscillator:
 *
 *     gain_i(t) = 1 + cos(2 pi t / Period_i - Phase_i)
 *
 * so different units are loud at different moments, and the same linear
 * readout can learn a different policy for each moment. It needs a lower
 * reward learning rate than the default (0.001 works, 0.01 is unstable).
 *
 * The periods keep the ratios of the nine nested scales of the time crystal
 * neuron model (Nanobrain, fig. 6.14: 8 ms to 1 s), stretched so the slowest
 * lasts SlowestPeriod ticks. Scales too fast for the tick rate are dropped.
 *
 * Oscillators start at a beat and stop if none arrives for SlowestPeriod
 * ticks. Without a beat every gain is 1, which leaves the pipeline unchanged.
 */

#include "CoreMinimal.h"
#include <Eigen/Dense>
#include <cmath>
#include <vector>

struct FTimeCrystalConfig
{
    /** Off by default: the pipeline then behaves exactly as without the node */
    bool bEnabled = false;

    /** Period of the slowest oscillator, in ticks. Beats must be closer than this. */
    float SlowestPeriod = 48.0f;

    /** Scales with a shorter period than this many ticks are dropped */
    float MinPeriod = 4.0f;

    /** Oscillation depth: gains range over 1 +/- Depth */
    float Depth = 1.0f;

    /** Input channel that carries the beat; a beat is a rise above 0.5 */
    int32 BeatChannel = 17;
};

class FTimeCrystalNode
{
public:
    /** Periods of the model's nested scales, relative to the slowest (1 s) */
    static constexpr float ScaleRatios[9] = {0.008f, 0.026f, 0.052f, 0.11f, 0.16f, 0.25f, 0.33f, 0.5f, 1.0f};

    void Initialize(const FTimeCrystalConfig& Config, int32 NumUnits)
    {
        Cfg = Config;
        Periods.clear();
        for (const float Ratio : ScaleRatios)
        {
            if (Ratio * Cfg.SlowestPeriod >= Cfg.MinPeriod)
            {
                Periods.push_back(Ratio * Cfg.SlowestPeriod);
            }
        }
        Gain = Eigen::VectorXf::Ones(NumUnits);
        TicksSinceBeat = -1;
        bBeatHigh = false;
    }

    /** Advance one tick, given the external input; returns the unit gains */
    const Eigen::VectorXf& Step(const Eigen::VectorXf& ExternalInput)
    {
        const bool bHigh = Cfg.BeatChannel >= 0 && Cfg.BeatChannel < ExternalInput.size() &&
            ExternalInput(Cfg.BeatChannel) > 0.5f;
        if (bHigh && !bBeatHigh)
        {
            TicksSinceBeat = 0;
        }
        else if (TicksSinceBeat >= 0 && ++TicksSinceBeat > Cfg.SlowestPeriod)
        {
            TicksSinceBeat = -1;
        }
        bBeatHigh = bHigh;

        if (!IsEntrained())
        {
            Gain.setOnes();
            return Gain;
        }

        // Units take scales in turn; within a scale, phases spread evenly
        constexpr float TwoPi = 6.28318530718f;
        const int32 NumScales = static_cast<int32>(Periods.size());
        const int32 PerScale = (static_cast<int32>(Gain.size()) + NumScales - 1) / NumScales;
        for (int32 i = 0; i < Gain.size(); ++i)
        {
            const float Turns = TicksSinceBeat / Periods[i % NumScales] -
                static_cast<float>(i / NumScales) / PerScale;
            Gain(i) = 1.0f + Cfg.Depth * std::cos(TwoPi * Turns);
        }
        return Gain;
    }

    /** Is a beat being followed? */
    bool IsEntrained() const { return Cfg.bEnabled && TicksSinceBeat >= 0 && !Periods.empty(); }

    const std::vector<float>& GetPeriods() const { return Periods; }

private:
    FTimeCrystalConfig Cfg;
    std::vector<float> Periods;
    Eigen::VectorXf Gain;
    int32 TicksSinceBeat = -1;
    bool bBeatHigh = false;
};
