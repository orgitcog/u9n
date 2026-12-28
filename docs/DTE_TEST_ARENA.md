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

1. Build the project (`UnrealEngineCog.uproject`) with Unreal Engine 5.4 or 5.5.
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

Results over 50,000 ticks of 0.1 s and 10 seeds (`./arena_bench 50000 10`), measured on the last 20% of ticks:

| Policy | Mean reward | Reaches per 1,000 ticks |
|---|---|---|
| Exploration only (no learning) | 0.001 | 0 |
| Reward learner, the 6 seeds that learn | 0.907 – 0.913 | 27.6 – 30.6 |
| Reward learner, the 4 seeds that fail | 0.000 | 0 |
| Oracle (straight at the target) | 0.968 | 31.5 |

Six of ten seeds learn to steer, reaching about 94% of the oracle's reward. The other four spend 100% of the late window pinned against an arena wall. Their readout outputs are saturated (mean magnitude about 2–4 against an action clip of ±1), so exploration noise no longer changes the action, the reward stays constant, and learning stops. Bounding the readout output or applying exploration after the clip are the obvious fixes; neither has been tried yet.

The headless run leaves out parts of the live pipeline, so results in Unreal may differ:
- identity-context mixing
- somatic feedback
- echobeat streams

The Unreal side has not been built or run yet.
