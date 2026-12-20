#pragma once
// CombatReward.h
// Scalar reward for a combat event, from the owning actor's point of view.
// Plain C++ (no Unreal types) so it can be unit-tested standalone.

#include <algorithm>

namespace dte
{

/**
 * Reward for one combat event: damage the owner dealt is positive, damage it
 * took is negative, scaled by RewardPerDamage and clamped to [-1, 1].
 * Events that don't involve the owner, self-damage and non-positive damage
 * give 0.
 */
inline float ComputeCombatReward(bool bOwnerIsSource, bool bOwnerIsTarget,
                                 float Damage, float RewardPerDamage)
{
    if (bOwnerIsSource == bOwnerIsTarget || !(Damage > 0.0f))
    {
        return 0.0f;
    }

    const float Signed = (bOwnerIsSource ? 1.0f : -1.0f) * Damage * RewardPerDamage;
    return std::clamp(Signed, -1.0f, 1.0f);
}

} // namespace dte
