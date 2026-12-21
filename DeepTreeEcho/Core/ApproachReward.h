#pragma once

/**
 * Approach reward for the DTE test arena.
 *
 * Rewards progress toward a target: the drop in distance since the last
 * tick, divided by the most the agent could have moved in that time, so a
 * full-speed step straight at the target is +1 and straight away is -1.
 *
 * Pure C++ so it is unit-tested headless and shared by ADTETestArenaAgent and
 * the headless arena benchmark.
 */

#include <cmath>

namespace dte
{

/**
 * @param PrevDistance distance to the target on the previous tick; negative
 *                     means there was none (first tick, or the target changed)
 * @param Distance     distance to the same target now
 * @param MaxStep      max speed times the tick's delta time
 * @return reward in [-1, 1]; 0 when there is no previous distance or the
 *         inputs are invalid
 */
inline float ComputeApproachReward(float PrevDistance, float Distance, float MaxStep)
{
    if (!(PrevDistance >= 0.0f) || !(Distance >= 0.0f) || !(MaxStep > 0.0f) ||
        !std::isfinite(PrevDistance) || !std::isfinite(Distance) || !std::isfinite(MaxStep))
    {
        return 0.0f;
    }
    const float R = (PrevDistance - Distance) / MaxStep;
    return R < -1.0f ? -1.0f : (R > 1.0f ? 1.0f : R);
}

} // namespace dte
