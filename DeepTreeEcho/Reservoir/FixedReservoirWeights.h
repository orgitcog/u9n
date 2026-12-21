#pragma once

/**
 * Fixed reservoir weights for UDeepTreeEchoReservoir.
 *
 * The component's ProcessInput used to draw a fresh random recurrent matrix
 * on every call and gave every unit the same input sum, so the "reservoir"
 * had no stable dynamics and no per-unit input projection. This helper holds
 * one sparse recurrent matrix and one input matrix, generated once from a
 * seed, and runs the leaky ESN update
 *
 *     x(t+1) = (1 - a) x(t) + a tanh(Win u(t) + W x(t))
 *
 * Pure C++ (no engine types) so the update can be unit-tested headless.
 */

#include <cmath>
#include <cstdint>
#include <vector>

namespace dte
{

class FFixedReservoirWeights
{
public:
    /**
     * Build the weights. The recurrent matrix is sparse with uniform(-1, 1)
     * entries; it is scaled by 1 / sqrt(Density * Units / 3), which puts its
     * spectral radius near 1 for a large random matrix (circular law), and
     * then by SpectralRadius.
     */
    void Build(int32_t InUnits, int32_t InInputDim, float SpectralRadius,
               float InputScaling, float Density, uint32_t Seed)
    {
        Units = InUnits > 0 ? InUnits : 0;
        InputDim = InInputDim > 0 ? InInputDim : 0;
        Recurrent.assign(static_cast<size_t>(Units) * Units, 0.0f);
        Input.assign(static_cast<size_t>(Units) * InputDim, 0.0f);

        uint32_t State = Seed ? Seed : 0x9e3779b9u;
        const float D = (Density > 0.0f && Density <= 1.0f) ? Density : 0.1f;
        const float Norm = Units > 0 ? std::sqrt(D * static_cast<float>(Units) / 3.0f) : 1.0f;
        const float Scale = Norm > 0.0f ? SpectralRadius / Norm : 0.0f;

        for (int32_t i = 0; i < Units; ++i)
        {
            for (int32_t j = 0; j < Units; ++j)
            {
                if (Uniform01(State) < D)
                {
                    Recurrent[Index(i, j, Units)] = (2.0f * Uniform01(State) - 1.0f) * Scale;
                }
            }
            for (int32_t k = 0; k < InputDim; ++k)
            {
                Input[Index(i, k, InputDim)] = (2.0f * Uniform01(State) - 1.0f) * InputScaling;
            }
        }
    }

    bool IsBuilt() const { return Units > 0; }
    int32_t GetUnits() const { return Units; }
    int32_t GetInputDim() const { return InputDim; }

    /**
     * One leaky ESN step. State is resized to Units if needed; input beyond
     * InputDim is ignored and missing input counts as zero.
     */
    void Step(std::vector<float>& State, const float* In, int32_t InCount, float LeakRate) const
    {
        if (static_cast<int32_t>(State.size()) != Units)
        {
            State.assign(Units, 0.0f);
        }
        const int32_t N = InCount < InputDim ? (InCount > 0 ? InCount : 0) : InputDim;
        std::vector<float> Next(Units);
        for (int32_t i = 0; i < Units; ++i)
        {
            float Pre = 0.0f;
            for (int32_t k = 0; k < N; ++k)
            {
                Pre += Input[Index(i, k, InputDim)] * In[k];
            }
            for (int32_t j = 0; j < Units; ++j)
            {
                Pre += Recurrent[Index(i, j, Units)] * State[j];
            }
            Next[i] = (1.0f - LeakRate) * State[i] + LeakRate * std::tanh(Pre);
        }
        State.swap(Next);
    }

private:
    static size_t Index(int32_t Row, int32_t Col, int32_t Cols)
    {
        return static_cast<size_t>(Row) * Cols + Col;
    }

    // xorshift32: deterministic across platforms, unlike std distributions
    static float Uniform01(uint32_t& S)
    {
        S ^= S << 13;
        S ^= S >> 17;
        S ^= S << 5;
        return static_cast<float>(S >> 8) * (1.0f / 16777216.0f);
    }

    int32_t Units = 0;
    int32_t InputDim = 0;
    std::vector<float> Recurrent;
    std::vector<float> Input;
};

} // namespace dte
