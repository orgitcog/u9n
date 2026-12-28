#pragma once

/**
 * Rhythm task for the DTE test arena: approach the target for HalfCycle
 * ticks, retreat from it for the next HalfCycle, and repeat. The agent gets
 * one beat, on the first tick of each cycle, and must keep time itself.
 *
 * "Always approach" scores 0 here, so the first arena task's rule does not
 * carry over. Pure C++, shared by ADTETestArenaAgent and the headless
 * benchmark.
 */

#include <cstdint>

namespace dte
{

/** Input channel of the beat; must match FTimeCrystalConfig::BeatChannel */
static constexpr int32_t RhythmBeatChannel = 17;

class FRhythmTask
{
public:
    /** HalfCycle <= 0 turns the rhythm off: always approach, no beat */
    explicit FRhythmTask(int32_t InHalfCycle = 0) : HalfCycle(InHalfCycle > 0 ? InHalfCycle : 0) {}

    /** Is this tick the start of a cycle? */
    bool IsBeat() const { return HalfCycle > 0 && Tick == 0; }

    /** +1 while approaching is right, -1 while retreating is. Multiplies the approach reward. */
    float Direction() const { return HalfCycle > 0 && Tick >= HalfCycle ? -1.0f : 1.0f; }

    /** Move on to the next tick */
    void Advance()
    {
        if (HalfCycle > 0)
        {
            Tick = (Tick + 1) % (2 * HalfCycle);
        }
    }

private:
    int32_t HalfCycle = 0;
    int32_t Tick = 0;
};

} // namespace dte
