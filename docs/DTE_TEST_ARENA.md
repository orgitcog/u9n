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

Results over 50,000 ticks of 0.1 s, measured on the last 20% of ticks:

| Policy | Reaches per 1,000 ticks | Mean reward | Per seed |
|---|---|---|---|
| Exploration only (no learning) | 0.0 | 0.002 | 0.005, −0.001, 0.002 |
| Reward learner | 18.6 ± 13.2 | 0.605 ± 0.428 | 0.907, **0.000**, 0.909 |
| Oracle (straight at the target) | 31.3 ± 0.9 | 0.969 | 0.968, 0.968, 0.970 |

Two of three seeds learn to steer, reaching about 94% of the oracle's reward. One seed never learns. Its reward of exactly 0 suggests the agent is pinned at the arena wall with saturated action outputs, where exploration noise no longer changes the outcome, so nothing is learned.

The headless run leaves out parts of the live pipeline, so results in Unreal may differ:
- identity-context mixing
- somatic feedback
- echobeat streams

The Unreal side has not been built or run yet.
