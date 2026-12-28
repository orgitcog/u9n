# DTE test arena

A test map for `UDeepTreeEchoCore` that needs no level asset. The arena is built in code by `ADTETestArenaGameMode` (`Source/DeepTreeEcho/DTETestArena.h`), so it works in any level, including an empty one.

## What it does

When play starts, the game mode spawns:
- **`ADTETestArenaAgent`:** a floating pawn carrying `UDeepTreeEchoCore`.
  - The core senses the target through its built-in sensing: its own motion plus the nearest pawns (`Core/RuntimeSensing.h`).
  - The core moves the pawn from action preferences 0 (forward) and 1 (right), via `bDriveOwnerMovement`.
  - Exploration noise is on (`ExplorationStd`, default 0.3), so actions can be learned from reward alone.
- **`ADTETestArenaTarget`:** a cube the agent should reach. It respawns at a random spot in the arena when the agent gets within `ReachRadius` (150 cm).

Each tick the agent rewards the core with `dte::ComputeApproachReward` (`Core/ApproachReward.h`): the drop in distance to the target, divided by the most it could have moved. Full speed straight at the target is +1; straight away is -1.

Ticks are ordered so that each reward credits the action just taken: the agent's tick, then the core's, then the movement component's.

The player gets no pawn, because it would be another pawn for the agent to sense. The camera views from the agent instead.

## Running it

1. Build the project (`UnrealEngineCog.uproject`) with Unreal Engine 5.3, the version the project file and build targets are set to.
2. Open any level. A new empty level is fine: File → New Level → Empty Level.
3. In World Settings, set **GameMode Override** to `DTETestArenaGameMode`.
4. Press Play. Every `LogInterval` seconds (default 10) the output log shows a line like:
   ```
   DTE Arena: 12 reaches in the last 10s (40 total), recent mean reward 0.612, 6000 rewarded ticks
   ```

From the command line, `?game=` picks the game mode for any map, for example:
```
UnrealEditor UnrealEngineCog.uproject /Engine/Maps/Entry?game=/Script/DeepTreeEcho.DTETestArenaGameMode -game -log
```

The game mode's `ArenaHalfSize`, `Seed` and `LogInterval`, and the agent's `ReachRadius` and `ExplorationStd`, can be changed in a Blueprint subclass.

## Expected learning

`DeepTreeEcho/Testing/Benchmarks/ArenaApproachBenchmark.cpp` runs the same task headless. It uses:
- the same sensing encoder and reward
- the production readout and its reward update
- a reservoir configured like the live pipeline

Results over 50,000 training ticks of 0.1 s, for seeds 1–10 (`./arena_bench 50000 10 1`) and held-out seeds 11–20 (`./arena_bench 50000 10 11`), which were not used when choosing the learning rule. "While exploring" is the last 20% of training, with noise on. "Frozen" is a further 5,000 ticks with learning and noise off.

| Policy | Seeds that learn | Reward while exploring | Reward, frozen |
|---|---|---|---|
| Exploration only (no learning) | 0 of 20 | 0.00 | 0.00 |
| Old rule, unbounded outputs | 10 of 20 | 0.90 – 0.92 (0 in the rest) | 0.91 – 0.95 (0 in the rest) |
| **Bounded outputs (current)** | **20 of 20** | 0.85 – 0.86 | 0.80 – 0.96, mean 0.93 |
| Oracle (straight at the target) | – | 0.97 | 0.97 |

**Why the bound is needed.** Actions are clipped to ±1, but the readout's raw outputs were not. Reward learning pushed them well past the limit, where exploration noise no longer changes the executed action. An agent in that state against a wall gets a constant reward of 0 and never learns again. The old rule leaves half the seeds there; which half depends on the seed and even on compiler flags.

While exploring, two things now keep the outputs in range (`FAutonomyPipelineConfig::ActionLimit`, default 1):
- `ApplyBoundedExploration` clips before and after adding noise, and credits the reward only to the noise that was actually executed.
- `LimitOutputRows` pulls raw outputs that overshoot back towards the limit after each reward.

**The cost:** noise now always affects the action, so reward while exploring is lower (0.85 against 0.91 for the old rule's successful seeds). With exploration off, the policy scores about the same as those seeds.

This benchmark uses a stand-in reservoir and readout. `ArenaPipelineBenchmark.cpp` runs the same task on the production `FAutonomyPipeline`, which also mixes in identity context, somatic feedback and its own output:

| Condition | Runs that learn | Reward at the end of training |
|---|---|---|
| 10 ticks/s, 50,000 ticks | 16 of 16 | 0.68 – 0.84 |
| 60 ticks/s, 100,000 ticks (about 28 minutes) | 4 of 4 | 0.84 – 0.88 |
| No learning | 0 of 4 | 0.00 |

At 60 ticks/s, expect the reward to average 0.5–0.65 over the first 5.5 minutes.

The Unreal side has not been built or run yet.
