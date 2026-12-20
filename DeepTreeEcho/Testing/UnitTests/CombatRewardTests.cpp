// CombatRewardTests.cpp
// Tests the production combat reward used by
// UUnrealGamingMasteryIntegration::ProcessCombatEvent to reward
// UDeepTreeEchoCore (not a mock).

#include <gtest/gtest.h>
#include <cmath>
#include <limits>

#include "Core/CombatReward.h"

using dte::ComputeCombatReward;

TEST(CombatRewardTest, DamageDealtIsPositive)
{
    EXPECT_FLOAT_EQ(ComputeCombatReward(true, false, 25.0f, 0.01f), 0.25f);
}

TEST(CombatRewardTest, DamageTakenIsNegative)
{
    EXPECT_FLOAT_EQ(ComputeCombatReward(false, true, 25.0f, 0.01f), -0.25f);
}

TEST(CombatRewardTest, ClampedToUnitRange)
{
    EXPECT_FLOAT_EQ(ComputeCombatReward(true, false, 1000.0f, 0.01f), 1.0f);
    EXPECT_FLOAT_EQ(ComputeCombatReward(false, true, 1000.0f, 0.01f), -1.0f);
}

TEST(CombatRewardTest, EventsNotInvolvingOwnerGiveNothing)
{
    EXPECT_FLOAT_EQ(ComputeCombatReward(false, false, 50.0f, 0.01f), 0.0f);
}

TEST(CombatRewardTest, SelfDamageGivesNothing)
{
    EXPECT_FLOAT_EQ(ComputeCombatReward(true, true, 50.0f, 0.01f), 0.0f);
}

TEST(CombatRewardTest, NonPositiveOrNaNDamageGivesNothing)
{
    EXPECT_FLOAT_EQ(ComputeCombatReward(true, false, 0.0f, 0.01f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeCombatReward(true, false, -10.0f, 0.01f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeCombatReward(true, false,
        std::numeric_limits<float>::quiet_NaN(), 0.01f), 0.0f);
}
