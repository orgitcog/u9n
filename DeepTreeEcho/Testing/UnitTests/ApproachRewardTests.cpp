// ApproachRewardTests.cpp
// Tests the production approach reward ADTETestArenaAgent gives
// UDeepTreeEchoCore each tick (not a mock).

#include <gtest/gtest.h>
#include <cmath>
#include <limits>

#include "Core/ApproachReward.h"

using dte::ComputeApproachReward;

TEST(ApproachRewardTest, FullSpeedTowardIsPlusOne)
{
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 940.0f, 60.0f), 1.0f);
}

TEST(ApproachRewardTest, FullSpeedAwayIsMinusOne)
{
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 1060.0f, 60.0f), -1.0f);
}

TEST(ApproachRewardTest, PartialProgressIsProportional)
{
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 985.0f, 60.0f), 0.25f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 1000.0f, 60.0f), 0.0f);
}

TEST(ApproachRewardTest, ClampedToUnitRange)
{
    // e.g. the target moved toward the agent faster than it could move
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 500.0f, 60.0f), 1.0f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(500.0f, 1000.0f, 60.0f), -1.0f);
}

TEST(ApproachRewardTest, NoPreviousDistanceGivesNothing)
{
    EXPECT_FLOAT_EQ(ComputeApproachReward(-1.0f, 900.0f, 60.0f), 0.0f);
}

TEST(ApproachRewardTest, InvalidInputsGiveNothing)
{
    const float NaN = std::numeric_limits<float>::quiet_NaN();
    const float Inf = std::numeric_limits<float>::infinity();
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 900.0f, 0.0f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, 900.0f, -5.0f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(NaN, 900.0f, 60.0f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, NaN, 60.0f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(Inf, 900.0f, 60.0f), 0.0f);
    EXPECT_FLOAT_EQ(ComputeApproachReward(1000.0f, -3.0f, 60.0f), 0.0f);
}
