#pragma once

/**
 * The time crystal neuron's [3,4,3,3] structure (Nanobrain, fig. 6.14):
 * 3 domains x 4 layers x 3 nested time scales x 3 components = 108 cells.
 *
 * Reservoir units are split evenly over the cells, in order, so a domain, a
 * layer or a cell is a contiguous block of units. Which scales a layer uses
 * follows the model generator: layer n (counted across domains) starts at
 * scale n mod 9 and takes the next two, wrapping round.
 */

#include "CoreMinimal.h"
#include <cmath>

enum class ETimeCrystalDomain : uint8 { Dendrite = 0, Soma = 1, Axon = 2 };

struct FTimeCrystalCell
{
    ETimeCrystalDomain Domain = ETimeCrystalDomain::Dendrite;
    int32 Layer = 0;      // 0..3 within the domain
    int32 ScaleSlot = 0;  // 0..2 within the layer
    int32 Component = 0;  // 0..2 within the scale
    int32 Scale = 0;      // 0..8, index into TimeCrystalScales
};

namespace TimeCrystalStructure
{
    constexpr int32 Domains = 3;
    constexpr int32 LayersPerDomain = 4;
    constexpr int32 ScalesPerLayer = 3;
    constexpr int32 ComponentsPerScale = 3;
    constexpr int32 NumCells = Domains * LayersPerDomain * ScalesPerLayer * ComponentsPerScale;

    /** Periods of the nine nested scales in seconds; the slowest is 1 s */
    constexpr int32 NumScales = 9;
    constexpr float Scales[NumScales] = {0.008f, 0.026f, 0.052f, 0.11f, 0.16f, 0.25f, 0.33f, 0.5f, 1.0f};

    inline int32 ScaleOf(int32 LayerAcrossDomains, int32 ScaleSlot)
    {
        return (LayerAcrossDomains + ScaleSlot) % NumScales;
    }

    /** The cell that unit Unit of NumUnits belongs to */
    inline FTimeCrystalCell CellOf(int32 Unit, int32 NumUnits)
    {
        check(Unit >= 0 && Unit < NumUnits);
        int32 Index = static_cast<int32>(static_cast<int64>(Unit) * NumCells / NumUnits);
        FTimeCrystalCell Cell;
        Cell.Component = Index % ComponentsPerScale;
        Index /= ComponentsPerScale;
        Cell.ScaleSlot = Index % ScalesPerLayer;
        Index /= ScalesPerLayer;
        Cell.Scale = ScaleOf(Index, Cell.ScaleSlot);
        Cell.Layer = Index % LayersPerDomain;
        Cell.Domain = static_cast<ETimeCrystalDomain>(Index / LayersPerDomain);
        return Cell;
    }

    /**
     * May From drive To? Signals stay within a domain or pass dendrite ->
     * soma -> axon, and the axon feeds back to the dendrite.
     */
    inline bool Connects(ETimeCrystalDomain From, ETimeCrystalDomain To)
    {
        return From == To || (static_cast<int32>(From) + 1) % Domains == static_cast<int32>(To);
    }

    /** Leak rate that gives a unit the time constant of an oscillation of this many ticks */
    inline float LeakForPeriod(float PeriodTicks)
    {
        return 1.0f - std::exp(-6.28318530718f / PeriodTicks);
    }
}
