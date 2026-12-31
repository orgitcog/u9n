# Deep Tree Echo AGI Capability Evaluation

**Date:** 2026-12-28
**Commit evaluated:** `a6c99b5` (orgitcog/u9n `main`, after #655), plus the crash fix in the pull request that carries this file
**Supersedes:** the evaluations of 2026-12-27 (`f0b5459`), 12-21 (`fc2efff`), 12-19 (`e5483c7`) and 03-25. The 03-25 score of 3.4/5 came mostly from documentation and naming, and remains withdrawn.

## Summary

- **The real pipeline has now been run, and it learns.** Earlier results used a stand-in reservoir and readout. This time the production `FAutonomyPipeline`, the object `UDeepTreeEchoCore` ticks, was run headless on the arena task. It learns to steer to a target from reward alone in **20 of 20 runs**.
- **Running it exposed a fatal bug, now fixed.** The pipeline recursed without end on its first reflective beat. In Unreal, the core would have crashed within its first few ticks. The bug dates from March, and every earlier evaluation missed it.
- **There is still no evidence of general intelligence.** What is shown is one simple, reactive skill, learned from a dense reward.
- **Nothing has run in Unreal.** There is no toolchain here, and CI is blocked by a billing lock.

> **Update, 2026-12-31: a prototype energy budget was added, off by default.** With limited energy the agent still learns the approach task and aims almost as well, but moves more slowly. A built-in rule that saves energy beats running to exhaustion when effort is expensive, and is too cautious when it is cheap. The agent does not learn to pace itself (`docs/DTE_TEST_ARENA.md`). No scores change.
>
> **Update, 2026-12-29: the full [3,4,3,3] time crystal structure was built and does not help.** On the rhythm task it learns more slowly than the simple oscillators and ended stuck in 3 of 18 runs, against 0 of 18. It is available but off (`docs/DTE_TEST_ARENA.md`). No scores change.
>
> **Update, 2026-12-29: forgetting is fixed, for tasks the agent is told apart.** Taught three tasks in a row, 8 of 8 held-out agents keep all three (0.61 or better with learning off). With shared weights the first falls to 0.00–0.06.
> - It took separate action weights per context, and removing two drifting inputs from action learning: the self-model's identity context and emotion feedback. Both are still computed, but no longer influence actions by default.
> - That also cleared up results reported below. The original task now reaches 0.86–0.88 in 12 of 12 runs, with much faster training, and frozen agents no longer get stuck (0.83–0.89).
> - The agent does not recognise by itself which task it faces. A beat or the game must tell it.
> - The next note was written before this fix. Its forgetting, freezing and "cannot learn it" results no longer hold.
>
> **Update, 2026-12-29: a second task (after the scores below were set).** Details in `docs/DTE_TEST_ARENA.md`.
> - **The agent as evaluated below cannot learn it.** The rhythm task (approach, then retreat, on one beat per cycle) scores 0.00 in 12 of 12 runs, at two learning rates.
> - **With nested oscillators it can.** `FTimeCrystalNode`, off by default, reaches 0.71–0.85 in 8 of 8 held-out seeds.
> - **Learning the first task first gives no clear benefit,** and **learning the second erases the first.** Approach reward falls from 0.71–0.82 to between −0.01 and 0.25. This is catastrophic forgetting: the agent holds one skill at a time.
> - **A trained agent can get stuck once learning is switched off.** After 30,000 ticks of approach training, 4 of 12 frozen agents scored near 0. The "20 of 20" below is reward while still learning, and 12 of those runs were also tested frozen (0.60–0.88).
> - The scores are unchanged. The added skill is measured but off by default, and transfer and retention were tested and not shown.

## Corrections to earlier evaluations

- **"Runs" claims were wrong before this fix.** The 12-19 to 12-27 evaluations scored the pipeline and everything after it in the core's tick as reachable at runtime. It would have overflowed the stack: `Shell.Reflect()` dispatches slot 21, whose handler called `Shell.Reflect()`. Static call tracing cannot see that kind of failure.
- **The Unreal module could not have compiled from a clean checkout** until #655. Its Eigen path pointed at a copy whose main headers were never committed.
- **The 12-27 arena result was for a stand-in,** not the pipeline. The pipeline is slower to learn and somewhat weaker (below).

## Method

1. **Build and test.** The standalone C++ tree was built with GCC 13 and every test was run.
2. **Execution of the production pipeline, new.** `FAutonomyPipeline` compiles and runs without Unreal. Only three engine-bound headers are replaced: file backup, humour selection and maths conversion (`DeepTreeEcho/Testing/HeadlessPipeline/README.md`). The rest is production code, including reservoir, readout, agent-arena feedback, echobeats, somatic engine, introspection and self-model.
3. **Static checks of the Unreal module, redone.** All 41 module sources were probed from a clean `git archive`, against the real Eigen. Earlier probes used a fake Eigen that hid the path problem.
4. **Capability benchmarks,** all checked in under `DeepTreeEcho/Testing/Benchmarks/`.

## Scoring rubric

Each capability gets two scores: the **component** in isolation, and whether it **runs** in the shipped project, meaning compiled into a module and reached from the running loop with real input. **Runs** is capped at 2 until something runs in Unreal.

| Score | Meaning |
|---|---|
| 0 | Absent |
| 1 | Names, docs or log-only functions; or compiled but never reached at runtime |
| 2 | Reached from the running loop, but simplified, content-free, or never executed in Unreal |
| 3 | Real implementation, but untested against production code |
| 4 | Real, and tested against production code |
| 5 | Real, tested, with measured task performance against a baseline |

## Capability scores

| Capability | Component | Runs | Change since 12-27 | Evidence |
|---|---|---|---|---|
| Learning / adaptation | **5** | 2 | — | The full pipeline learns from reward in 20 of 20 runs. Outside the test arena, only combat damage produces reward. |
| Goal-directed action | **5** | 2 | component 4 → 5 | Final reward 0.68–0.88 on the full pipeline, against 0.00 without learning and 0.97 for going straight. The saturation trap is fixed (#655). |
| Perception / embodiment | 3 | 2 | — | Own motion and the four nearest pawns (`Core/RuntimeSensing.h`). No vision, sound or objects. |
| Temporal pattern learning (ESN) | **5** | 2 | — | Benchmarks below. Default hyperparameters still lose to a linear baseline on NARMA-10. |
| Emotion / affect | 3 | 2 | — | Reward trains the emotion outputs, but whether they predict anything useful has not been measured. |
| Memory | 3 | 2 | — | Runs, but on a constant default pose: the body schema needs a bound skeleton. It stores nothing about the world. |
| Self-model / introspection | 2 | 2 | — | Runs headless. Nothing measures whether the self-model is accurate or useful. |
| Cognitive cycle / streams | 2 | 2 | — | Whole 12-step cycles now run without crashing (tested). Their output does not feed the actions. |
| Symbolic reasoning (OpenCogEcho) | 4 | **0** | — | 717/717 checks pass; not linked into any module. |
| Active inference | 2 | 0 | — | Compiled, never created. |
| Language | 3 | **1** | — | The model bridge is real, but no compiled code calls it. |
| Multi-channel communication | 1 | 1 | — | `UGatewayBridge` never opens a socket. |
| Evaluation / measurement | **5** | 1 | component 4 → 5, runs 0 → 1 | The production pipeline is measured against baselines and covered by regression tests. The Unreal arena is compiled but has never been run. |

## Measured results

### Build and tests

| Check | Result |
|---|---|
| ctest | 1,193/1,193 passed, including 4 new tests of the production pipeline |
| OpenCogEcho internal checks | 717/717 passed |
| Unit-test files exercising production code | 17 of 48 (12-27: 16 of 47) |
| Unreal module, clean checkout, real Eigen, stand-in engine headers | no missing project files; the remaining diagnostics are engine APIs and types the stand-ins lack |
| Unreal module: real UBT build | not run |

### Arena approach task on the production pipeline (new)

**Setup** (`ArenaPipelineBenchmark.cpp`): the arena of `docs/DTE_TEST_ARENA.md`, with the production sensing, reward and `FAutonomyPipeline`. Exploration noise is 0.3. Rewards are means over the last fifth of training, with noise on. The two test phases last 300 s each, with rewards off.

| Condition | Runs that learn | Reward, end of training | Test: same task | Test: moving target |
|---|---|---|---|---|
| No learning, 10 ticks/s | 0 of 4 | 0.00 | – | – |
| **Pipeline, 10 ticks/s,** 50,000 ticks | **16 of 16** | 0.68 – 0.84 | 0.78 – 0.87 (8 seeds) | 0.79 – 0.89 (8 seeds) |
| **Pipeline, 60 ticks/s,** 100,000 ticks | **4 of 4** | 0.84 – 0.88 | 0.60 – 0.88 | 0.62 – 0.88 |
| Stand-in reservoir and readout (#655) | 20 of 20 | 0.85 – 0.86 | – | – |
| Straight at the target | – | 0.97 | – | – |

- **At 60 ticks/s,** the arena's real rate at 60 fps, reward averages 0.5–0.65 within the first 5.5 minutes of simulated time.
- **The moving target** (200 cm/s, never trained on) is followed as well as the static one. This is mild generalization, not transfer to a new task: the learned rule, "move towards the bearing", still applies.
- **The pipeline is slower and weaker than the stand-in** at 10 ticks/s. It also mixes identity context, somatic feedback and its own output into its input; which of these costs the performance has not been tested.

### Learning from reward: delayed recall

Not re-run: #655 changed the readout, but not the update rule this benchmark uses. 4 cues, chance 25%, 4,000 trials, 3 seeds:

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

- **The legacy reservoir and memory see a constant pose.** The body-schema binding needs a bound skeleton. The core's own sensing goes only to the pipeline.
- **Memory activations decay twice:** once per step in the core, once per tick in the memory system.
- **Echobeat output is unused.** The three streams run every tick, but `Tick` never uses their result for actions.

## AGI readiness

- **Learning from experience:** shown on the production pipeline, for one task, headless.
- **Autonomous goal pursuit with measured success:** one reactive task, 20 of 20 runs. The goal is supplied by the reward, not chosen by the agent.
- **Generalization:** mild (static to moving target). Transfer to a different task was tested on 2026-12-29 and not shown.
- **Grounded perception:** minimal.
- **Open-ended problem solving, language use, reasoning, planning:** not demonstrated, and not reachable in the running agent.

Deep Tree Echo is a reservoir agent that reliably learns one simple sensorimotor skill. That is real and now properly evidenced, and it is far from general intelligence. The larger ideas in the architecture (4E cognition, active inference, autognosis, wisdom, symbolic reasoning) are not yet doing measurable work in the loop.

## Highest-value next steps

1. **Build with UBT and run the arena in Unreal.** Two fatal problems turned up in two days once real inputs were used; expect more.
2. ~~Add a second, different task~~ (done 2026-12-29). **Next: stop the second task erasing the first,** for example with separate weights per context.
3. **Ablate the pipeline** (identity mixing, feedback, somatic input, echobeats) on the arena task, and keep what helps.
4. **Feed memory and the legacy reservoir the core's sensed input,** or drop them from the loop.
5. **Call the language bridge from compiled code,** and link OpenCogEcho into a module.
6. **Improve credit assignment for delayed reward,** and re-tune the reservoir defaults.
7. **Point tests at production code.** 31 of 48 unit-test files still test their own mocks.
