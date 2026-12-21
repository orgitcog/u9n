#pragma once

/**
 * Runtime sensing for UDeepTreeEchoCore.
 *
 * Encodes what the owning actor can observe about itself and its
 * surroundings into the 32-wide input the autonomy pipeline reads, when no
 * game code has called ProcessSensoryInput that tick.
 *
 * Layout (all values in [-1, 1]):
 *   [0..2]   own velocity in the owner's local frame (forward, right, up),
 *            divided by MaxSpeed
 *   [3]      own speed / MaxSpeed
 *   [4]      number of nearby actors seen / NumSlots
 *   [5..16]  NumSlots (4) nearest actors, nearest first, three values each:
 *            salience (1 at the owner, 0 at SenseRadius),
 *            sin and cos of the bearing in the owner's frame
 *            (0 = straight ahead, positive = to the right)
 *   [17..31] zero, left for other modalities
 *
 * Pure C++ (no engine types) so it can be unit-tested headless; the core
 * converts FVector/FRotator into the plain structs below.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dte
{

struct FSenseVec3
{
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
};

struct FRuntimeSenseFrame
{
    /** Owner velocity in world space */
    FSenseVec3 Velocity;
    /** Owner's forward unit vector in world space (only X/Y are used) */
    FSenseVec3 Forward{1.0f, 0.0f, 0.0f};
    /** Other actors' positions relative to the owner, in world space */
    std::vector<FSenseVec3> NearbyOffsets;
};

struct FRuntimeSenseConfig
{
    float MaxSpeed = 600.0f;
    float SenseRadius = 5000.0f;
};

static constexpr int32_t RuntimeSenseWidth = 32;
static constexpr int32_t RuntimeSenseSlots = 4;
static constexpr int32_t RuntimeSenseSlotOffset = 5;

inline float ClampUnit(float V)
{
    return V < -1.0f ? -1.0f : (V > 1.0f ? 1.0f : V);
}

/**
 * Encode one frame into exactly RuntimeSenseWidth floats.
 * Actors at or beyond SenseRadius are ignored.
 */
inline std::vector<float> EncodeRuntimeSenses(const FRuntimeSenseFrame& Frame,
                                              const FRuntimeSenseConfig& Config = FRuntimeSenseConfig())
{
    std::vector<float> Out(RuntimeSenseWidth, 0.0f);

    // Owner's horizontal frame. In UE's left-handed space (X forward,
    // Y right, Z up) the right vector of forward (Fx, Fy) is (-Fy, Fx).
    float Fx = Frame.Forward.X;
    float Fy = Frame.Forward.Y;
    const float FLen = std::sqrt(Fx * Fx + Fy * Fy);
    if (FLen > 1e-6f)
    {
        Fx /= FLen;
        Fy /= FLen;
    }
    else
    {
        Fx = 1.0f;
        Fy = 0.0f;
    }
    const float Rx = -Fy;
    const float Ry = Fx;

    const float MaxSpeed = Config.MaxSpeed > 0.0f ? Config.MaxSpeed : 1.0f;
    const FSenseVec3& V = Frame.Velocity;
    Out[0] = ClampUnit((V.X * Fx + V.Y * Fy) / MaxSpeed);
    Out[1] = ClampUnit((V.X * Rx + V.Y * Ry) / MaxSpeed);
    Out[2] = ClampUnit(V.Z / MaxSpeed);
    Out[3] = ClampUnit(std::sqrt(V.X * V.X + V.Y * V.Y + V.Z * V.Z) / MaxSpeed);

    struct FSeen
    {
        float Dist;
        float Forward;
        float Right;
    };
    std::vector<FSeen> Seen;
    const float Radius = Config.SenseRadius > 0.0f ? Config.SenseRadius : 1.0f;
    for (const FSenseVec3& O : Frame.NearbyOffsets)
    {
        const float Dist = std::sqrt(O.X * O.X + O.Y * O.Y + O.Z * O.Z);
        if (Dist >= Radius)
        {
            continue;
        }
        Seen.push_back({Dist, O.X * Fx + O.Y * Fy, O.X * Rx + O.Y * Ry});
    }
    std::sort(Seen.begin(), Seen.end(),
              [](const FSeen& A, const FSeen& B) { return A.Dist < B.Dist; });

    const int32_t Count = static_cast<int32_t>(Seen.size());
    Out[4] = static_cast<float>(std::min(Count, RuntimeSenseSlots)) / RuntimeSenseSlots;

    for (int32_t s = 0; s < RuntimeSenseSlots && s < Count; ++s)
    {
        const FSeen& A = Seen[s];
        const int32_t Base = RuntimeSenseSlotOffset + 3 * s;
        Out[Base] = 1.0f - A.Dist / Radius;
        const float H = std::sqrt(A.Forward * A.Forward + A.Right * A.Right);
        if (H > 1e-6f)
        {
            Out[Base + 1] = A.Right / H;   // sin(bearing)
            Out[Base + 2] = A.Forward / H; // cos(bearing)
        }
        else
        {
            Out[Base + 2] = 1.0f; // directly above/below: treat as ahead
        }
    }
    return Out;
}

} // namespace dte
