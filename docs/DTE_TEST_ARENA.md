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

This benchmark uses a stand-in reservoir and readout. `ArenaPipelineBenchmark.cpp` runs the same task on the production `FAutonomyPipeline`:

| Condition | Runs that learn | Reward, end of training | Reward, learning off |
|---|---|---|---|
| 10 ticks/s, 50,000 ticks | 8 of 8 | 0.86 – 0.87 | 0.86 – 0.88 |
| 60 ticks/s, 100,000 ticks (about 28 minutes) | 4 of 4 | 0.87 – 0.88 | 0.83 – 0.89 |

At 60 ticks/s, expect the reward to average about 0.86 over the first 5.5 minutes.

The Unreal side has not been built or run yet.

## Second task: rhythm

Approach the target for half a cycle, then retreat from it for the other half. The agent gets one beat at the start of each cycle and must keep time itself (`Core/RhythmTask.h`). Always approaching scores 0, so the first task's rule doesn't carry over.

**In Unreal:** set `RhythmHalfCycle` on a Blueprint subclass of `ADTETestArenaAgent`, and choose that class in the game mode. 12 ticks is what most of the tests used. This also turns on the oscillators (`bFollowBeat`) and lowers the learning rate.

**The oscillators.** `FTimeCrystalNode` multiplies each reservoir unit by a slow or fast oscillator that restarts on the beat. The periods keep the ratios of the nested scales in the time crystal neuron model. Without a beat it has no effect.

Results (`ArenaRhythmBenchmark.cpp`, real pipeline, 10 ticks/s, 50,000 ticks, learning from reward only, final fifth, one shared set of weights, held-out seeds 41–44):

| Agent | Learning rate | From scratch | After learning approach |
|---|---|---|---|
| Plain | 0.01 (default) | 0.02 – 0.03 | 0.00 – 0.04 |
| Plain | 0.001 | 0.00 | 0.50 – 0.59 in 3 seeds, 0.01 in 1 |
| **Oscillators** | 0.001 | **0.83 – 0.90** | 0.83 – 0.90 |

Learning approach first helps the plain agent and makes no difference to the one with oscillators.

## Keeping several skills

`./arena_rhythm contexts` and `shared` teach three tasks in a row: approach, rhythm, and circling the target. Circling looks exactly like approaching to the agent, so game code has to name it (`SetTaskContext` on the core). Rewards below are with learning off, on held-out seeds 41–48:

| Action weights | Approach: just learned → at the end | Rhythm | Circle |
|---|---|---|---|
| Shared by all tasks | 0.85–0.86 → **0.00–0.06** | 0.78–0.89 → 0.08–0.44 | 0.69–0.79 → 0.72–0.81 |
| **One set per context (default)** | 0.85–0.86 → **0.85–0.87** | 0.76–0.92 → 0.61–0.83 | 0.68–0.81 → 0.68–0.80 |

All 8 agents keep all three skills. It took two changes:
- **Separate action weights per context.** Following a beat is a context of its own, and `SetTaskContext` names others. Until either happens there is a single context and nothing changes.
- **Steady inputs.** Stored weights only help if the agent still senses the world the same way. Two inputs drifted, and are now off by default:
  - **The self-model's identity context** (`IdentityMix`) was overwriting half of the channels for the agent's own speed and the target's direction. Moving it to unused channels was not enough.
  - **Emotion feedback** (`bSomaticFeedback`). Reward drives emotion, so the agent learned to act on being rewarded, and failed or got stuck when rewards stopped.

  Both are still computed, and can be turned back on in the pipeline configuration.

**Limits**
- The agent does not work out for itself which task it is in: that needs a beat or a `SetTaskContext` call.
- Contexts share nothing, so each new one is learned from scratch.
- Rhythm slips a little by the end (by up to 0.14).

## The full [3,4,3,3] time crystal structure (experimental, off)

The oscillators above use only the model's nine time scales, over one mixed pool of units. The full structure (`TimeCrystalStructure.h`) follows the time crystal neuron model: 3 domains (dendrite, soma, axon) x 4 layers x 3 nested scales x 3 components, or 108 groups of 4 or 5 units. It has three parts, each with its own switch:

| Part | What it does |
|---|---|
| Oscillators (`o`) | Each group has its own rhythm. Components run a third of a cycle apart, and the next slower rhythm in a layer modulates the faster one. |
| Wiring (`w`) | Input enters the dendrite, flows to the soma and the axon, and feeds back to the dendrite |
| Leaks (`l`) | Each unit's memory length follows its time scale |

`UseTimeCrystalStructure()` turns on all three, as does `bUseTimeCrystalStructure` on the core. For one part at a time, pass its letter as the last argument of `arena_rhythm`.

**It does not beat the simple oscillators.** Rhythm task, learning rate 0.001, 35,000 ticks, held-out seeds 51–56, mean reward:

| Structure | Half cycle | Early (ticks 3,000–6,000) | Final | Stuck at 0 at the end |
|---|---|---|---|---|
| Simple | 5 | 0.79 | 0.85 | 0 of 6 |
| Full | 5 | 0.73 | 0.82 | 0 of 6 |
| Simple | 12 | 0.78 | 0.86 | 0 of 6 |
| Full | 12 | 0.56 | 0.67 | 1 of 6 |
| Simple | 23 | 0.74 | 0.85 | 0 of 6 |
| Full | 23 | 0.17 | 0.56 | 2 of 6 |
| Oscillators only | 23 | 0.58 | 0.84 | 0 of 6 |
| Wiring only | 23 | 0.46 | 0.80 | 0 of 6 |
| Leaks only | 23 | 0.79 | 0.86 | 0 of 6 |

- **The parts hurt in combination.** Alone, each ends close to the simple version, though oscillators and wiring learn more slowly.
- **A likely reason, not tested:** at this tick rate, 42% of the units have a time scale too fast to oscillate, so fewer units carry the beat.
- **Leaks look useful on their own.** They also learned the approach task slightly faster in all six seeds (0.85–0.87 against 0.81–0.83 in ticks 1,000–3,000). That is a small effect on one task, so it is off by default too.

## Energy budget (prototype, off)

With `bUseEnergyBudget` on the core, the agent has limited energy (`EnergyBudget.h`, feature F4.4.1). It follows the ATP supply and demand protocol of the [EukaryoticML contract](eml/README.md):

- **Costs:** staying alive, moving (speed squared) and learning turn ATP into ADP. Recovery speeds up as ADP builds up.
- **Saving energy:** below an ATP/ADP ratio of 2, the agent moves and learns less, down to nothing at 1.
- **Forced rest:** at 1 it stops until it is back at 2. Saving energy keeps it from getting there.

The ratios (5 rested, 2 alarm, 1 crisis) are the contract's. The costs and the recovery rate are not: they were chosen so that full speed lasts about ten seconds. The contract's slow adaptation, growing more mitochondria under repeated load, is not modelled.

**Approach task**, `arena_pipeline 20000 8 61 10 <mode>`, held-out seeds 61–68, mean of the last fifth of training. "Ignores it" runs at full effort until forced to rest. Accuracy is progress divided by distance moved, so it measures skill whatever the speed.

| Agent | Reward | Speed | Accuracy | Time in forced rest |
|---|---|---|---|---|
| No budget | 0.86 | 0.92 | 0.94 | – |
| Budget, ignores it | 0.32 | 0.35 | 0.92 | 61% |
| Budget, saves energy | 0.50 | 0.55 | 0.92 | 0% |

- **The skill survives.** The agent is slower, but aims almost as well as without a budget.
- **Saving energy pays when effort is expensive.** Speed costs energy by its square, so a steady pace covers more ground than sprinting and resting. At twice the movement cost the gap widens (0.38 against 0.16, 4 seeds).
- **It is too cautious when effort is cheap.** At half the cost the two are nearly even while learning (0.65 against 0.62, 4 seeds). With learning off, full effort is sustainable, and the agent that ignores its budget does better (0.84 against 0.71).
- **The agent does not learn to pace itself.** Saving energy is a built-in rule. The agent does not sense its energy, and it learns from immediate reward only, so it cannot see that sprinting now costs speed later.

Only the approach task was tested. The size of the gaps depends on the chosen rates and on the forced-rest rule.
