# Deep Tree Echo AGI Capability Evaluation

**Date:** 2026-12-27
**Commit evaluated:** `f0b5459` (orgitcog/u9n `main`, after #653)
**Supersedes:**
- the 2026-12-21 evaluation of `fc2efff`; its "update" note on runtime wiring is folded in here
- the 2026-12-19 evaluation of `e5483c7`
- the 2026-03-25 evaluation, which scored the system 3.4/5 mostly from documentation and naming. That score was not supported by the code and remains withdrawn.

> **Update, 2026-12-28 (after the scores below were set).**
> - **Output saturation is fixed.** Reward learning now keeps action outputs within the action limit (`FCognitiveReadoutNode::ApplyBoundedExploration`, `LimitOutputRows`). The arena task is learned in **20 of 20 seeds**, 10 of them held out; the old rule learns in 10 of 20. Results: `docs/DTE_TEST_ARENA.md`. This clears the condition for scoring goal-directed action (component) 5; the other scores are unchanged.
> - **Correction: the Unreal module could not have compiled from a clean checkout.** `DeepTreeEcho.Build.cs` pointed at `external/eigen-3.4.0`, whose `Eigen/Dense` and other extensionless headers were never committed (`.gitignore` drops them). The static checks missed it because the probe used a fake Eigen. The path now points at the complete 3.3.7 copy. Still no Unreal build has been run.

## Method

This evaluation rests on evidence that can be checked, not on documentation:

1. **Build and test.** The standalone C++ tree (root `CMakeLists.txt`: ReservoirEcho, OpenCogEcho, DeepTreeEcho unit and E2E tests) was built with GCC 13, and every test was run.
2. **Runtime call graph.** Starting from `UDeepTreeEchoCore`'s `BeginPlay` and tick, the audit traced which subsystems are created and which of their methods run. Each claim is cited as `file:line`.
3. **Static build checks of the Unreal module.**
   - Every call from compiled code resolves to a compiled definition.
   - There are no duplicate definitions, and reflected type names are unique.
   - No translation unit includes both a header mirror and its original.
   - Every module translation unit was syntax-probed against UE stand-in headers.
4. **Capability benchmarks**, all standalone and checked in:
   - the reservoir on standard reservoir-computing tasks (`ESNCapabilityBenchmark.cpp`)
   - the learning loop on delayed recall from reward alone (`RewardLearningBenchmark.cpp`)
   - **new:** the whole sense → reservoir → act → reward loop on the test arena's approach task (`ArenaApproachBenchmark.cpp`)

**Not done:**
- No Unreal Engine build: there is no toolchain here, and CI is blocked by an account billing lock.
- No run in a game world. The repo now has a code-built test arena (`docs/DTE_TEST_ARENA.md`), but it has never been run.

## Summary

Since 2026-12-21, #653 wired the core's runtime and added a test arena:
- **The agent now has a complete loop, on paper.** Placed on an actor, `UDeepTreeEchoCore` creates its six subsystems, senses its own motion and the four nearest pawns, and publishes 16 action preferences that can move its pawn. In the test arena it is rewarded every tick for approaching a target.
- **That loop learns a goal-directed task, headless.** Rebuilt outside Unreal with the production sensing encoder, readout and reward, it learns to steer to a target from reward alone in **6 of 10 seeds**. Those six reach about 94% of an oracle's reward (0.907–0.913 against 0.968); without learning, reward is 0.
- **The other 4 seeds fail for a diagnosable reason.** They end up pinned against an arena wall 100% of the time with saturated outputs. Once the readout's output passes the ±1 action clip, exploration noise no longer changes the action, so the reward carries no learning signal.

**There is still no evidence of general intelligence, and nothing has run in Unreal.** What stands:
- **Everything at runtime is static analysis.** No Unreal build, no play session. The first real build will likely need fixes.
- **The legacy subsystems run on content-free input.** Memory and the legacy reservoir now run each cycle step, but they are fed proprioception from the body-schema binding. That binding only updates when a skeleton is bound (`DNABodySchemaBinding.cpp:54`), and the arena pawn has none. So they process a constant default pose, not the world.
- **The agent produces no language.** No compiled code calls `UDTELanguageModelBridge`.
- **Symbolic reasoning is unused.** OpenCogEcho still isn't linked into any module.
- **Most tests still test mocks.** 1,186 tests pass; 16 of 47 unit-test files exercise production code.

## Corrections

- **The 12-21 arena claim of "2 of 3 seeds" learning was a small-sample estimate.** Over 10 seeds it is 6 of 10. The failure mode is now measured (wall-pinned, saturated outputs) instead of guessed.
- **Runtime scores below are capped at 2** ("reachable, never executed") until something runs in Unreal. The 12-21 evaluation already scored on static reachability; this makes the cap explicit.

## Scoring rubric

Each capability gets two scores: one for the **component** in isolation, and one for whether it **runs** in the shipped project, meaning compiled into a module *and* reached from the running loop with real input. Until an Unreal run exists, **Runs** is capped at 2.

| Score | Meaning |
|---|---|
| 0 | Absent |
| 1 | Names, docs or log-only functions; or compiled but never reached at runtime |
| 2 | Reached at runtime on static analysis, but simplified, content-free, or never executed |
| 3 | Real implementation, but untested against production code |
| 4 | Real, and tested against production code |
| 5 | Real, tested, with measured task performance against a baseline |

## Capability scores

| Capability | Component | Runs | Change since 12-21 | Evidence |
|---|---|---|---|---|
| Learning / adaptation | **5** | 2 | runtime 1 → 2 | In the arena the agent rewards the core every tick (`Source/DeepTreeEcho/DTETestArena.cpp:113`), and exploration is on, so action learning is reachable. Headless, the loop learns the approach task in 6 of 10 seeds (below). Outside the arena, nothing produces reward. |
| Goal-directed action | 4 | 2 | new row | Pipeline actions are published and can move the pawn (`Core/DeepTreeEchoCore.cpp:786, 926`). Arena benchmark against no-learning and oracle baselines, but 4 of 10 seeds fall into the saturation trap. Component 4, not 5, until that failure mode is fixed. |
| Perception / embodiment | 3 | 2 | component 2 → 3, runtime 1 → 2 | Built-in sensing encodes self-motion and the four nearest pawns (`Core/RuntimeSensing.h`, 5 tests; read in `DeepTreeEchoCore.cpp:882`). That is minimal: no vision, sound or objects other than pawns. Body schema needs a bound skeleton to update. |
| Temporal pattern learning (ESN) | **5** | 2 | — | The pipeline reservoir now runs on real sensed input. The legacy reservoir has fixed weights (`Reservoir/FixedReservoirWeights.h`, 4 tests) but, in the arena, sees only a constant default pose. Repo default hyperparameters still lose to a linear baseline on NARMA-10. |
| Emotion / affect | 3 | 2 | runtime 1 → 2 | Reward trains the emotion outputs to anticipate the appraisal; in the arena, reward now flows. |
| Memory | 3 | 2 | runtime 1 → 2 | `UHypergraphMemorySystem` is created and its per-step work now runs once per step (`DeepTreeEchoCore.cpp:89, 670`). Its input is reservoir "patterns" from a constant pose, so it stores nothing about the world. |
| Self-model / introspection | 2 | 2 | — | `UAutognosisSystem` is fed pipeline telemetry every tick. |
| Cognitive cycle / streams | 2 | 2 | — | The 12-step cycle now drives non-null subsystems, but they do little useful work (above). |
| Symbolic reasoning (OpenCogEcho) | 4 | **0** | — | 717/717 checks pass; PLN applies 3 of 7 declared rules. Not linked into any module. |
| Active inference | 2 | 0 | — | `UAXIOMActiveInference` is compiled but nothing creates it. |
| Language | 3 | **1** | — | The HTTP bridge is real and compiled; no compiled code calls it. |
| Multi-channel communication | 1 | 1 | — | `UGatewayBridge` never opens a socket. |
| Evaluation / measurement | 4 | 0 | component 3 → 4 | Three task benchmarks with baselines, one of them agent-level (sense → act → reward). None has been run in Unreal. |

## Measured results

### Build and tests (`f0b5459`)

| Check | Result |
|---|---|
| Standalone CMake build | all targets, 0 errors |
| ctest | 1,186/1,186 passed |
| OpenCogEcho internal checks | 717/717 passed |
| Unit-test files exercising production code | 16 of 47 (12-21: 14 of 45) |
| Unreal module: unresolved calls, duplicate definitions, duplicate reflected names, mirror/original double includes | 0, 0, 0, 0 (static, after #653) |
| Unreal module: stub probe of the new sources | only engine APIs the stand-ins don't model (`RegisterComponent`, `AddInstanceComponent`, `GetVelocity`, `SpawnActor`, `GetFirstPlayerController`) |
| Unreal module: real UBT build | not run |

### Agent-level: arena approach task (new)

**Setup** (`ArenaApproachBenchmark.cpp`, headless copy of `ADTETestArenaGameMode`):
- 4,000 × 4,000 cm arena, one target, respawned at random when the agent gets within 150 cm.
- Each 0.1 s tick, the agent senses with the production `dte::EncodeRuntimeSenses`.
- A reservoir configured like the live pipeline (512 units, ρ 0.95, leak 0.3) feeds the production `FCognitiveReadoutNode`. Actions 0 and 1 are forward and right speed, with exploration noise std 0.3.
- The reward is the production `dte::ComputeApproachReward`: progress toward the target per tick, in [−1, 1]. It is applied with `UpdateFromReward`, the update the pipeline's `ReceiveReward` uses.
- 50,000 ticks; scores are over the last 20%; 10 seeds (`./arena_bench 50000 10`).

| Policy | Mean reward, last 20% | Reaches per 1,000 ticks |
|---|---|---|
| Exploration only (no learning) | 0.001 | 0 |
| **Reward learner, 6 seeds that learn** | **0.907 – 0.913** | 27.6 – 30.6 |
| Reward learner, 4 seeds that fail | 0.000 | 0 |
| Reward learner, all 10 seeds | 0.547 ± 0.446 | 17.5 ± 14.3 |
| Oracle (straight at the target) | 0.968 | 31.5 |

**Per seed** (reward / share of late ticks against a wall): seeds 1, 3, 4, 5, 8, 9 learn (≥ 0.907, wall ≤ 0.3%); seeds 2, 6, 7, 10 fail (0.000, wall 100%). Mean absolute output on actions 0–1 is 1.9–4.5 in every seed, so even the learners steer bang-bang.

**What it shows:**
- **The closed loop learns goal-directed behaviour from reward alone.** When it learns, it gets within 6% of the oracle. This is the first agent-level result for Deep Tree Echo.
- **Its main failure mode is output saturation.** The readout's outputs are unbounded but actions are clipped at ±1. Once an output passes about ±2, noise of std 0.3 can't change the action, the reward is constant, and node-perturbation learning stops. A wall makes this a trap.
  - Fixes worth testing: bound the readout output (tanh), apply exploration after clipping, or add weight decay.
- **Not modelled:** the live pipeline's identity-context mixing, somatic feedback and echobeat streams; it uses `DTEReservoirCore`, not `EchoReservoirNode`. Results in Unreal may differ.

### Learning from reward: delayed recall

Unchanged since 12-21 (the readout and reservoir haven't changed). 4 cues, chance 25%, 4,000 trials, 3 seeds:

| Delay (steps) | Reward only | Supervised | Chance |
|---|---|---|---|
| 0 | **91.3% ± 10.9** | 100% | 25% |
| 5 | 83.2% ± 8.5 | 100% | 25% |
| 10 | 83.4% ± 5.0 | 100% | 25% |
| 20 | 51.1% ± 9.9 | 100% | 25% |
| 40 | 28.5% ± 4.5 | 100% | 25% |

The reservoir still holds the cue at 40 steps (supervised is perfect), so the limit is credit assignment, not memory.

### Reservoir capability benchmark

Unchanged since 12-19. With tuned hyperparameters the reservoir is a sound ESN (NARMA-10 NRMSE 0.147 at N = 400). The repo's defaults, which the live pipeline uses, do worse than a 20-tap linear baseline (0.487 vs 0.426).

## Known issues on the runtime path

- ~~Output saturation traps 4 of 10 arena seeds~~ (fixed, see the 2026-12-28 update).
- **The legacy reservoir and memory see a constant pose.** The body-schema binding needs a bound skeleton (`DNABodySchemaBinding.cpp:54`). The core's own sensing goes only to the pipeline, not to the legacy reservoir.
- **Memory activations still decay twice:** once per step in the core, once per tick in the memory system.
- **`ProcessSensoryInput` still names an unused cognitive-core node** with a random number (`DeepTreeEchoCore.cpp:176-182`, the call itself commented out).

Fixed in #653: per-step work ran every frame; body state went through the reservoir twice; the legacy reservoir redrew random weights on every call.

## AGI readiness

Measured against the capabilities associated with general intelligence:
- **Learning from experience in the running agent:** reachable in the arena, and demonstrated headless on one task. Not yet observed in Unreal.
- **Autonomous goal pursuit with measured success:** one task (approach a target), 6 of 10 seeds, headless.
- **Grounded perception:** minimal (own motion, nearest pawns).
- **Open-ended problem solving, transfer across tasks, language use, reasoning:** not demonstrated, and in the running agent, not reachable.

This is the most capable the system has been shown to be, and it is far from general intelligence. It is a reservoir agent that can learn one simple sensorimotor skill from a dense reward, about 60% of the time. The architecture's larger names (12-step cycle, 4E cognition, active inference, autognosis, wisdom) still describe intended designs. In the running loop they are scaffolds, or they run on content-free input.

## Highest-value next steps

1. **Build with UBT and run the arena in Unreal** (`docs/DTE_TEST_ARENA.md`). Every runtime score above waits on this.
2. ~~Fix output saturation~~ (done 2026-12-28: 20 of 20 seeds learn).
3. **Feed the legacy reservoir and memory the core's sensed input** instead of an unbound body schema, or drop them from the loop.
4. **Give the agent a second task,** to test transfer rather than a single skill.
5. **Improve credit assignment** (per-state baselines, eligibility traces) for delayed reward, and re-run `RewardLearningBenchmark.cpp`.
6. **Re-tune the reservoir defaults** with `ESNCapabilityBenchmark.cpp`; the live pipeline uses settings that lose to a linear baseline.
7. **Call the language bridge from compiled code** (CLAUDE.md requires all character text to come from it), and **link OpenCogEcho** into a module.
8. **Point tests at production code.** 31 of 47 unit-test files still test their own mocks.
