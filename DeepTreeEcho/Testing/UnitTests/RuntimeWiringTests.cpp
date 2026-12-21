// RuntimeWiringTests.cpp
// Tests the production helpers UDeepTreeEchoCore and UDeepTreeEchoReservoir
// use at runtime (not mocks):
//  - dte::EncodeRuntimeSenses: the sensory input the core feeds the
//    autonomy pipeline when game code sends none
//  - dte::FFixedReservoirWeights: the legacy reservoir's ESN update, which
//    used to redraw random weights on every call

#include <gtest/gtest.h>
#include <cmath>
#include <vector>

#include "Core/RuntimeSensing.h"
#include "Reservoir/FixedReservoirWeights.h"

using namespace dte;

namespace
{
FRuntimeSenseConfig MakeConfig()
{
    FRuntimeSenseConfig C;
    C.MaxSpeed = 600.0f;
    C.SenseRadius = 5000.0f;
    return C;
}
} // namespace

TEST(RuntimeSensingTest, OutputHasPipelineWidthAndIsZeroWhenStill)
{
    FRuntimeSenseFrame Frame;
    const std::vector<float> Out = EncodeRuntimeSenses(Frame, MakeConfig());
    ASSERT_EQ(static_cast<int>(Out.size()), RuntimeSenseWidth);
    for (float V : Out)
    {
        EXPECT_FLOAT_EQ(V, 0.0f);
    }
}

TEST(RuntimeSensingTest, VelocityIsInOwnerFrame)
{
    FRuntimeSenseFrame Frame;
    Frame.Forward = {0.0f, 1.0f, 0.0f};    // facing +Y
    Frame.Velocity = {0.0f, 300.0f, 0.0f}; // moving the way it faces
    std::vector<float> Out = EncodeRuntimeSenses(Frame, MakeConfig());
    EXPECT_NEAR(Out[0], 0.5f, 1e-5f); // forward
    EXPECT_NEAR(Out[1], 0.0f, 1e-5f); // right
    EXPECT_NEAR(Out[3], 0.5f, 1e-5f); // speed

    Frame.Velocity = {-300.0f, 0.0f, 0.0f}; // facing +Y, right is -X
    Out = EncodeRuntimeSenses(Frame, MakeConfig());
    EXPECT_NEAR(Out[0], 0.0f, 1e-5f);
    EXPECT_NEAR(Out[1], 0.5f, 1e-5f);
}

TEST(RuntimeSensingTest, VelocityIsClampedToUnitRange)
{
    FRuntimeSenseFrame Frame;
    Frame.Velocity = {6000.0f, 0.0f, -6000.0f};
    const std::vector<float> Out = EncodeRuntimeSenses(Frame, MakeConfig());
    EXPECT_FLOAT_EQ(Out[0], 1.0f);
    EXPECT_FLOAT_EQ(Out[2], -1.0f);
    EXPECT_FLOAT_EQ(Out[3], 1.0f);
}

TEST(RuntimeSensingTest, NearbyActorsAreSortedAndBearingIsRelative)
{
    FRuntimeSenseFrame Frame; // facing +X, right is +Y
    Frame.NearbyOffsets = {
        {0.0f, 2500.0f, 0.0f},  // to the right, half the radius away
        {1000.0f, 0.0f, 0.0f},  // straight ahead, nearer
    };
    const std::vector<float> Out = EncodeRuntimeSenses(Frame, MakeConfig());
    EXPECT_FLOAT_EQ(Out[4], 2.0f / RuntimeSenseSlots);

    const int A = RuntimeSenseSlotOffset; // nearest: ahead
    EXPECT_NEAR(Out[A], 0.8f, 1e-5f);
    EXPECT_NEAR(Out[A + 1], 0.0f, 1e-5f);
    EXPECT_NEAR(Out[A + 2], 1.0f, 1e-5f);

    const int B = RuntimeSenseSlotOffset + 3; // second: to the right
    EXPECT_NEAR(Out[B], 0.5f, 1e-5f);
    EXPECT_NEAR(Out[B + 1], 1.0f, 1e-5f);
    EXPECT_NEAR(Out[B + 2], 0.0f, 1e-5f);
}

TEST(RuntimeSensingTest, ActorsOutsideRadiusAndExtraActorsAreDropped)
{
    FRuntimeSenseFrame Frame;
    Frame.NearbyOffsets.push_back({6000.0f, 0.0f, 0.0f}); // out of range
    for (int i = 1; i <= 6; ++i)
    {
        Frame.NearbyOffsets.push_back({100.0f * i, 0.0f, 0.0f});
    }
    const std::vector<float> Out = EncodeRuntimeSenses(Frame, MakeConfig());
    EXPECT_FLOAT_EQ(Out[4], 1.0f); // capped at the slot count
    // the four nearest (100..400) fill the slots
    for (int s = 0; s < RuntimeSenseSlots; ++s)
    {
        EXPECT_NEAR(Out[RuntimeSenseSlotOffset + 3 * s], 1.0f - 100.0f * (s + 1) / 5000.0f, 1e-5f);
    }
    for (int i = RuntimeSenseSlotOffset + 3 * RuntimeSenseSlots; i < RuntimeSenseWidth; ++i)
    {
        EXPECT_FLOAT_EQ(Out[i], 0.0f);
    }
}

TEST(FixedReservoirWeightsTest, SameSeedGivesSameTrajectory)
{
    FFixedReservoirWeights A, B;
    A.Build(100, 32, 0.9f, 1.0f, 0.1f, 42u);
    B.Build(100, 32, 0.9f, 1.0f, 0.1f, 42u);
    std::vector<float> SA(100, 0.0f), SB(100, 0.0f);
    std::vector<float> In(32);
    for (int t = 0; t < 50; ++t)
    {
        for (int k = 0; k < 32; ++k)
        {
            In[k] = std::sin(0.3f * t + k);
        }
        A.Step(SA, In.data(), 32, 0.3f);
        B.Step(SB, In.data(), 32, 0.3f);
    }
    for (int i = 0; i < 100; ++i)
    {
        EXPECT_FLOAT_EQ(SA[i], SB[i]);
    }
}

TEST(FixedReservoirWeightsTest, UnitsRespondDifferentlyToInput)
{
    // The old update gave every unit the same input sum
    FFixedReservoirWeights W;
    W.Build(100, 32, 0.9f, 1.0f, 0.1f, 7u);
    std::vector<float> S(100, 0.0f);
    std::vector<float> In(32, 0.5f);
    W.Step(S, In.data(), 32, 1.0f);
    float MinV = S[0], MaxV = S[0];
    for (float V : S)
    {
        MinV = std::min(MinV, V);
        MaxV = std::max(MaxV, V);
    }
    EXPECT_GT(MaxV - MinV, 0.5f);
}

TEST(FixedReservoirWeightsTest, EchoStatePropertyForgetsInitialState)
{
    // Two different starting states driven by the same input converge:
    // the reservoir's state reflects its input history, not its start
    FFixedReservoirWeights W;
    W.Build(100, 32, 0.9f, 1.0f, 0.1f, 11u);
    std::vector<float> S1(100), S2(100);
    for (int i = 0; i < 100; ++i)
    {
        S1[i] = 0.9f * std::sin(1.7f * i);
        S2[i] = -0.9f * std::cos(0.9f * i);
    }
    std::vector<float> In(32);
    for (int t = 0; t < 300; ++t)
    {
        for (int k = 0; k < 32; ++k)
        {
            In[k] = 0.5f * std::sin(0.1f * t + 0.5f * k);
        }
        W.Step(S1, In.data(), 32, 0.3f);
        W.Step(S2, In.data(), 32, 0.3f);
    }
    float Diff = 0.0f;
    for (int i = 0; i < 100; ++i)
    {
        Diff = std::max(Diff, std::fabs(S1[i] - S2[i]));
    }
    EXPECT_LT(Diff, 1e-3f);
}

TEST(FixedReservoirWeightsTest, ShortOrMissingInputIsTreatedAsZero)
{
    FFixedReservoirWeights W;
    W.Build(20, 8, 0.9f, 1.0f, 0.2f, 3u);
    std::vector<float> SA(20, 0.1f), SB(20, 0.1f);
    const float Short[3] = {0.2f, -0.4f, 0.6f};
    const float Padded[8] = {0.2f, -0.4f, 0.6f, 0, 0, 0, 0, 0};
    W.Step(SA, Short, 3, 0.5f);
    W.Step(SB, Padded, 8, 0.5f);
    for (int i = 0; i < 20; ++i)
    {
        EXPECT_FLOAT_EQ(SA[i], SB[i]);
    }

    std::vector<float> Wrong(5, 0.0f); // wrong-sized state is reset
    W.Step(Wrong, nullptr, 0, 0.5f);
    EXPECT_EQ(static_cast<int>(Wrong.size()), 20);
}
