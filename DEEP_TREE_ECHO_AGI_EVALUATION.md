# Deep Tree Echo AGI Capability Evaluation

**Date:** 2026-12-21
**Commit evaluated:** `fc2efff` (orgitcog/u9n `main`)
**Supersedes:**
- the 2026-12-19 evaluation of `e5483c7`, which this revises: two of its runtime scores were too generous (see "Corrections")
- the 2026-03-25 evaluation, which scored the system 3.4/5 mostly from documentation and naming. That score was not supported by the code and remains withdrawn.

## Method

This evaluation rests on evidence that can be checked, not on documentation:

1. **Build and test.** The standalone C++ tree (root `CMakeLists.txt`: ReservoirEcho, OpenCogEcho, DeepTreeEcho unit and E2E tests) was built with GCC 13, and every test was run.
2. **Runtime call graph.** Starting from `UDeepTreeEchoCore`'s constructor, `InitializeSystem` and tick, the audit traced which subsystems are created and which of their methods run. Each claim is cited as `file:line` and spot-checked.
3. **Static build checks of the Unreal module.**
   - Every call from compiled code resolves to a compiled definition.
   - There are no duplicate definitions, and reflected type names are unique.
   - No translation unit includes both a header mirror and its original.
   - Every module translation unit was syntax-probed against UE stand-in headers.
4. **Capability benchmarks**, both standalone and both checked in:
   - the reservoir on standard reservoir-computing tasks (`ESNCapabilityBenchmark.cpp`)
   - the learning loop on a delayed-recall task learned from reward alone (`RewardLearningBenchmark.cpp`)

**Not done:**
- No Unreal Engine build: there is no toolchain here, and CI was blocked by an account billing lock.
- No run of the agent in a game world: the repo has no maps, pawns or Blueprints.

## Summary

Deep Tree Echo is a large cognitive-architecture codebase: about 270K lines under `DeepTreeEcho/`, 23K in `Source/`, 56K in `UnrealEcho/` and 39K in `OpenCogEcho/`. Since 2026-12-19:
- **The learning loop is real, and it learns a task.** The production readout learns delayed recall from a 0/1 reward alone: 91% at no delay and 83% at a 10-step delay, against 25% chance. It doesn't scale to long delays, falling to chance at 40 steps.
- **The Unreal module should now link,** on static checks; no Unreal toolchain has confirmed it. The core's subsystems are compiled, the stand-in engine headers that would have shadowed real ones are gone, and 17 name collisions are resolved.

> **Update (runtime wiring, after the scores below were set).** The core now creates any missing subsystem on its actor, feeds the pipeline the owner's own motion and the nearest pawns when game code sends no input, and broadcasts the pipeline's 16 action preferences (`OnActionIntent`, optional pawn movement). The three runtime-path bugs below are fixed. This is unverified in Unreal, and the readout starts at zero, so until a reward or demonstration trains it the broadcast actions are zeros. The scores below have not been re-run.

**There is still no evidence of general intelligence, and the shipped agent still does almost nothing.** Compiled is not the same as running (the first two points below are addressed by the update above, unverified in Unreal):
- **The subsystems are compiled but dormant.** `UDeepTreeEchoCore` only *finds* the reservoir, memory, cycle manager, body schema, cognitive core and awareness system (`Core/DeepTreeEchoCore.cpp:533-538`). Nothing compiled creates them, and the repo has no content that places them on an actor, so at runtime they are null.
- **The live loop runs on zeros.** `FAutonomyPipeline` ticks every frame (`DeepTreeEchoCore.cpp:747`). But its sensory input is all zeros: every caller of `ProcessSensoryInput` is uncompiled. Its output is discarded (same line).
- **Nothing triggers learning.** Learning is event-driven: combat damage → `ReceiveReward`. No content produces combat events, and action learning is off by default (`ActionExplorationStd = 0`).
- **The agent produces no language.** `UDTELanguageModelBridge` is compiled, but every file that creates or calls it is not.
- **Most tests still test mocks.** 1,171 tests pass, but 31 of the 45 unit-test files include no production code.

## Corrections to the 2026-12-19 scores

Two runtime scores were too generous. Both credited code that no module compiles:
- **Language (runtime 3 → 1).** The 12-19 score counted the HTTP bridge. The bridge is compiled, but nothing compiled calls it.
- **Perception / embodiment (runtime 2 → 1).** The 12-19 score credited `UnrealEcho/DeepTreeEchoAvatar/Private/DeepTreeEchoAIController.cpp`. That file isn't compiled: the DeepTreeEchoAvatar and UnrealEcho modules each compile only their module file.

## Scoring rubric

Each capability gets two scores: one for the **component** in isolation, and one for whether it **runs** in the shipped project, meaning compiled into a module *and* called from the running loop with real input.

| Score | Meaning |
|---|---|
| 0 | Absent |
| 1 | Names, docs or log-only functions; or compiled but never reached at runtime |
| 2 | Scaffold: code runs but the core logic is simplified or placeholder |
| 3 | Real implementation, but untested against production code |
| 4 | Real, and tested against production code |
| 5 | Real, tested, with measured task performance against a baseline |

## Capability scores

| Capability | Component | Runs | Change since 12-19 | Evidence |
|---|---|---|---|---|
| Learning / adaptation | **5** | 1 | component 3 → 5 | `FCognitiveReadoutNode` RLS and reward-modulated updates are tested against production code (`CognitiveReadoutLearningTests.cpp`, 7 tests). It learns delayed recall from reward (benchmark below). At runtime, nothing produces reward or demonstrations. |
| Temporal pattern learning (ESN) | **5** | 2 | — | Reservoir benchmark below. The live pipeline's reservoir runs every tick (`AutonomyPipeline.h:292-417`), but on zero external input. The legacy `UDeepTreeEchoReservoir` draws fresh random weights each call (`Reservoir/DeepTreeEchoReservoir.cpp:110-131`) and is never created. |
| Symbolic reasoning (OpenCogEcho) | 4 | **0** | — | AtomSpace, pattern matcher and URE are real; 717 checks pass. PLN applies 3 of its 7 declared rules (`src/pln/inference.cpp:170-180`). Nothing outside `OpenCogEcho/` uses it. |
| Emotion / affect | 3 | 1 | component 2 → 3 | A reward now trains the emotion outputs to anticipate the appraisal (`AutonomyPipeline.h` `ReceiveReward`). With no reward at runtime, the emotion update stays at the zero readout's output. |
| Memory | 3 | 1 | compiled; runtime 2 → 1 | `UHypergraphMemorySystem` is compiled but never created. Its per-step work in the core would run on every tick instead (`DeepTreeEchoCore.cpp:657-692`): see bugs below. Only the EchoSelf adapters store anything at runtime. |
| Self-model / introspection | 2 | 2 | — | `UAutognosisSystem` is created and fed pipeline telemetry every tick (`DeepTreeEchoCore.cpp:763`). Its Wisdom getters, which never existed, were fixed in #651. |
| Cognitive cycle / streams | 2 | 2 | — | The pipeline runs every tick. The core's 12-step cycle only drives reservoir calls, which are null at runtime (`DeepTreeEchoCore.cpp:420-449`). |
| Active inference | 2 | 0 | — | `UAXIOMActiveInference` is now compiled, but nothing creates it. `ActiveInferenceEngine` is still not compiled. |
| Language | 3 | **1** | runtime 3 → 1 (correction) | The HTTP bridge is real and compiled (`Core/DTELanguageModelBridge.cpp:342-401`), but no compiled code calls it. |
| Perception / embodiment | 2 | **1** | runtime 2 → 1 (correction) | The only compiled event source is the owner's `OnTakeAnyDamage` (`Source/DeepTreeEcho/UnrealGamingMasteryIntegration.cpp`). No sensory data reaches the core. |
| Multi-channel communication | 1 | 1 | — | `UGatewayBridge` never opens a socket (`Source/AngelClaw/Gateway/GatewayBridge.cpp:66-69`). |
| Evaluation / measurement | 3 | 0 | 1 → 3 | There are now two task-level component benchmarks with baselines. There is no agent-level evaluation. |

## Measured results

### Build and tests (`fc2efff`)

| Check | Result |
|---|---|
| Standalone CMake build | all targets, 0 errors |
| ctest | 1,171/1,171 passed |
| OpenCogEcho internal checks | 717/717 passed |
| Unit-test files exercising production code | 14 of 45 (12-19: 12 of 43) |
| Unreal module: unresolved calls, duplicate definitions, duplicate reflected names, mirror/original double includes | 0, 0, 0, 0 (static) |
| Unreal module: real UBT build | not run |

### Learning from reward: delayed recall

**Setup:** Each trial shows one of 4 cues, then D blank steps, then a "go" signal. The agent picks a cue: argmax of readout outputs 0..3 plus exploration noise (std 0.3).

**Learners:**
- **Reward:** the production `FCognitiveReadoutNode::UpdateFromReward`, learning rate 0.01, from a 0/1 reward only.
- **Supervised (upper bound):** RLS toward the correct cue.

**Reservoir:** `DTEReservoirCore` with the live pipeline's settings: 512 units, spectral radius 0.95, leak 0.3, 10% connectivity.

**Measurement:** 4,000 trials; accuracy is over the last 800; 3 seeds.

| Delay (steps) | Reward only | Supervised | Chance |
|---|---|---|---|
| 0 | **91.3% ± 10.9** | 100% | 25% |
| 5 | 83.2% ± 8.5 | 100% | 25% |
| 10 | 83.4% ± 5.0 | 100% | 25% |
| 20 | 51.1% ± 9.9 | 100% | 25% |
| 40 | 28.5% ± 4.5 | 100% | 25% |

**What the benchmark shows:**
- **The learning loop learns a task with memory from reward alone.** It goes well above chance up to a 10-step delay.
- **The limit is credit assignment, not memory.** Supervised learning still decodes the cue perfectly at 40 steps, so the reservoir holds it. Reward-only learning degrades with delay and reaches chance at 40. Node-perturbation learning gets a weak signal per trial.
  - Lower-variance credit assignment (per-cue baselines, eligibility traces) or far more trials would be needed for longer delays.

### Reservoir capability benchmark

Unchanged since 12-19: the reservoir sources haven't changed.

**Setup:** `DTEReservoirCore` with a ridge readout, 5 seeds, on 5,000 steps: 200 washout, train up to step 4,000, test on the last 1,000. **Tuned** hyperparameters come from a 27-point grid, picked on a validation slice inside the training data. **Defaults** are the repo's.

| Task | N | ESN, tuned | ESN, repo defaults | Linear delay line (20 taps) |
|---|---|---|---|---|
| NARMA-10, NRMSE (lower is better) | 100 | 0.307 ± 0.016 | 0.504 ± 0.022 | 0.426 ± 0.015 |
| NARMA-10, NRMSE (lower is better) | 400 | **0.147 ± 0.017** | 0.487 ± 0.019 | 0.426 ± 0.015 |
| Mackey-Glass one-step, NRMSE | 100 / 400 | 0.001 / <0.001 | 0.004 / 0.001 | 0.001 / 0.001 |
| Linear memory capacity | 100 / 400 | 33.0 ± 1.3 / 61.3 ± 1.5 (max 100 / 400) | — | — |

**What the benchmark shows:**
- **The reservoir is a sound ESN.** It is in line with published random-ESN results on NARMA-10.
- **The repo's default hyperparameters do worse than a linear baseline,** and the live pipeline uses them.
- **One-step Mackey-Glass doesn't discriminate:** the linear baseline solves it too.

## Bugs found on the runtime path (fixed in the runtime-wiring update)

These mattered as soon as the subsystems were placed on an actor. The core now runs per-step work once per step change, feeds raw proprioception through the reservoir once, and `UDeepTreeEchoReservoir` uses fixed seeded weights (`Reservoir/FixedReservoirWeights.h`, tested for determinism and the echo state property). Activations still decay in both the core and the memory system's own tick, now once per step in the core.
- **Per-step work runs every tick.** The core gates memory and body-schema work on `CurrentCycleStep` every tick, not on a step change (`DeepTreeEchoCore.cpp:657-692, 704-719`). At 60 Hz and one step per second, that work repeats about 60 times per step:
  - level-4 steps create new memory schema nodes every tick
  - activations decay twice, once here and once in the memory system's own tick
- **The body state is processed by the reservoir twice.** `EncodeBodyState` already runs the reservoir, then the core feeds its output into `ProcessInput` again (`DeepTreeEchoCore.cpp:714-717`).
- **The legacy reservoir has no fixed weights.** `UDeepTreeEchoReservoir::ProcessInput` draws fresh random recurrent values on every call and gives every unit the same input sum (`Reservoir/DeepTreeEchoReservoir.cpp:110-131`). Its `UEchoStateNetwork` pointer is never assigned.

## AGI readiness

No capability associated with general intelligence has been demonstrated:
- open-ended problem solving
- transfer across tasks
- learning from experience in the running agent
- grounded perception
- autonomous goal pursuit with measured success

What has changed is that one learning mechanism is now shown to learn a simple task, and the Unreal module is likely buildable. The architecture's names (12-step cycle, 4E cognition, active inference, autognosis, wisdom) still describe intended designs; most of them are scaffolds, or are compiled but never run. In the shipped project, the running agent is a reservoir ticking on zero input, with nothing reading its output.

## Highest-value next steps

1. **Verify the Unreal build with UBT** and add it to CI. Everything above about the module is static analysis.
2. **Run the code-built test arena in Unreal** (`docs/DTE_TEST_ARENA.md`). Its headless version (`ArenaApproachBenchmark.cpp`) learns to steer toward a target from reward alone in 2 of 3 seeds, at about 94% of an oracle's reward; the third seed gets stuck at the arena wall.
3. **Richer perception.** The built-in sensing is self-motion plus the four nearest pawns; port the AI controller's salience code for more.
4. **Re-run this evaluation** once the map runs in Unreal.
5. **Improve reward learning for longer delays.** Add per-cue or state-dependent baselines and eligibility traces, then re-run `RewardLearningBenchmark.cpp`.
6. **Point tests at production code.** 31 of 45 unit-test files still test their own mocks.
7. **Wire OpenCogEcho into a module,** and re-tune the reservoir defaults using `ESNCapabilityBenchmark.cpp`.
