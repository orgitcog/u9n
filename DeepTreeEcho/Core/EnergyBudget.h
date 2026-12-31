#pragma once

/**
 * Energy budget for the autonomy pipeline (feature F4.4.1, prototype).
 *
 * One pool of energy carriers, split into charged (ATP) and spent (ADP), with
 * the set-points and the "atp_demand_supply_feedback" protocol of the
 * EukaryoticML contract (docs/eml/eml-spec-1.0.1.json):
 *
 *  - Staying alive, acting and learning turn ATP into ADP.
 *  - Recovery is proportional to ADP, so it speeds up as the pool runs down.
 *  - Below the alarm ratio (2) the agent saves energy: it learns and acts
 *    less, down to nothing at the crisis ratio (1). This is AMPK's role.
 *  - At the crisis ratio it has to rest until it is back at the alarm ratio.
 *
 * The ratios are the contract's. The rates are not: the contract has none that
 * apply to an agent, so they are chosen to let it move at full speed for about
 * ten seconds. The contract's slow adaptation (more mitochondria under
 * repeated load) is not modelled.
 *
 * Pure C++ so it is unit-tested headless.
 */

#include <algorithm>
#include <cmath>

namespace dte
{

struct FEnergyBudgetConfig
{
    bool bEnabled = false;

    /** Save energy below AlarmRatio. Off: full effort until the crisis. */
    bool bRegulate = true;

    /** ATP/ADP ratios from the contract's cellular_atp_adp_ratio */
    float RestingRatio = 5.0f;
    float AlarmRatio = 2.0f;
    float CrisisRatio = 1.0f;

    /** Share of the ADP recharged per second */
    float RecoveryRate = 0.06f;

    /** Share of the pool spent per second at full effort */
    float ActionCost = 0.04f;

    /** Share of the pool spent per second while learning at full rate */
    float LearningCost = 0.004f;
};

class FEnergyBudget
{
public:
    void Initialize(const FEnergyBudgetConfig& InConfig)
    {
        Cfg = InConfig;
        Atp = ChargeAt(Cfg.RestingRatio);
        bResting = false;
    }

    /**
     * Advance the pool.
     * @param Effort   0 to 1: how hard the agent acted
     * @param Learning 0 to 1: how much it learned
     */
    void Step(float Effort, float Learning, float Seconds)
    {
        if (!Cfg.bEnabled || !(Seconds > 0.0f))
        {
            return;
        }
        // Upkeep balances recovery exactly at the resting ratio. The pool obeys
        // dAtp/dt = Recovery * (1 - Atp) - Spend, solved exactly so that long
        // or uneven frames stay stable.
        const float Upkeep = Cfg.RecoveryRate * (1.0f - ChargeAt(Cfg.RestingRatio));
        const float Spend = Upkeep + Cfg.ActionCost * Unit(Effort) + Cfg.LearningCost * Unit(Learning);
        const float Target = Cfg.RecoveryRate > 0.0f ? 1.0f - Spend / Cfg.RecoveryRate : 0.0f;
        Atp = Unit(Target + (Atp - Target) * std::exp(-Cfg.RecoveryRate * Seconds));

        if (Atp <= ChargeAt(Cfg.CrisisRatio))
        {
            bResting = true;
        }
        else if (Atp >= ChargeAt(Cfg.AlarmRatio))
        {
            bResting = false;
        }
    }

    /** Multiplier on actions and learning: 1 with energy to spare, 0 at rest */
    float GetVigor() const
    {
        if (!Cfg.bEnabled)
        {
            return 1.0f;
        }
        if (bResting)
        {
            return 0.0f;
        }
        if (!Cfg.bRegulate)
        {
            return 1.0f;
        }
        const float Crisis = ChargeAt(Cfg.CrisisRatio);
        const float Alarm = ChargeAt(Cfg.AlarmRatio);
        return Alarm > Crisis ? Unit((Atp - Crisis) / (Alarm - Crisis)) : 1.0f;
    }

    /** ATP/ADP, capped at 100 */
    float GetRatio() const { return Atp / std::max(1.0f - Atp, 0.01f * Atp); }

    /** Adenylate energy charge as the contract defines it, without AMP */
    float GetEnergyCharge() const { return Atp + 0.5f * (1.0f - Atp); }

    /** ATP share of the pool, 0 to 1 */
    float GetAtp() const { return Atp; }

    bool IsResting() const { return bResting; }

private:
    static float Unit(float V) { return V > 0.0f ? std::min(V, 1.0f) : 0.0f; }
    static float ChargeAt(float Ratio) { return Ratio > 0.0f ? Ratio / (1.0f + Ratio) : 0.0f; }

    FEnergyBudgetConfig Cfg;
    float Atp = 5.0f / 6.0f;
    bool bResting = false;
};

} // namespace dte
