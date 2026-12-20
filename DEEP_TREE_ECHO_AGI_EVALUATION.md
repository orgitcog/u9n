# Deep Tree Echo AGI Capability Evaluation

**Date:** 2026-12-19
**Commit evaluated:** `e5483c7` (orgitcog/u9n `main`)
**Supersedes:** the 2026-03-25 evaluation, which scored the system 3.4/5 mostly from documentation and naming. That score was not supported by the code and is withdrawn.

## Method

This evaluation rests on evidence that can be checked, not on documentation:

1. **Build and test.** The standalone C++ tree (root `CMakeLists.txt`: ReservoirEcho, OpenCogEcho, DeepTreeEcho unit and E2E tests) was built with GCC 13 and every test was run.
2. **Code audit.** For each subsystem the audit asked whether the code does what its name says, and whether it is compiled into an Unreal module and called from the live loop. Claims are traced to `file:line` below.
3. **Capability benchmark.** The production reservoir (`DTEReservoirCore` + `DTERidgeReadout`) was run on three standard reservoir-computing tasks, 5 seeds each, against a linear baseline. The source is `DeepTreeEcho/Testing/Benchmarks/ESNCapabilityBenchmark.cpp`.

**Not done:** no Unreal Engine build (no toolchain here, and CI was blocked by an account billing lock), and no end-to-end run of the agent in a game world.

## Summary

Deep Tree Echo is a large cognitive-architecture codebase: about 270K lines under `DeepTreeEcho/`, 23K in `Source/`, 56K in `UnrealEcho/` and 39K in `OpenCogEcho/`. Some of its components are real and sound when tested in isolation:

- an echo state network that is competitive with published results on NARMA-10
- an OpenCog-style AtomSpace with a pattern matcher and a rule engine
- an HTTP bridge to an OpenAI-compatible language model

**There is no evidence of general intelligence, and little evidence of an integrated working agent.**

- **Most subsystems are not compiled.** Only 7 wrapper files pull `DeepTreeEcho/` sources into the Unreal module. Memory, Active Inference, Wisdom, Language, Echobeats streams and `UDeepTreeEchoReservoir` are not compiled into any module.
- **The Unreal build likely fails to link.** `DeepTreeEchoCore.cpp`, which is compiled, calls `UDeepTreeEchoReservoir` methods (`Core/DeepTreeEchoCore.cpp:429-449`). Those are defined only in the uncompiled `Reservoir/DeepTreeEchoReservoir.cpp`. A real Unreal build should fail at link time; this was not confirmed with UBT.
- **Nothing learns in the live loop.**
  - `FAutonomyPipeline` (`Core/AutonomyPipeline.h`) runs a real 512-neuron reservoir.
  - Its readout starts at zero (`CognitiveReadoutNode.h:59`), and nothing calls `TrainBatch` or `UpdateOnline`.
  - So the readout output, and the emotion and feedback updates it drives, stay at zero.
- **Language ability is borrowed.** All character text comes from an external LLM through `DTELanguageModelBridge`, so the agent's linguistic and reasoning ability is that model's, not Deep Tree Echo's.
- **The tests mostly test mocks.**
  - 1,158 tests pass.
  - But 31 of the 43 `DeepTreeEcho/Testing/UnitTests` files include no production code: they define their own classes or include only a `*Mock.h`.
  - The E2E pipeline tests use mock perception, memory, reasoning and action classes.

## Update: learning loop fix (same PR)

The scores below describe `e5483c7`. The PR that adds this evaluation also closes the readout's learning loop:

- **The readout can now learn while running.** `FCognitiveReadoutNode` gained:
  - partial-output RLS updates (`UpdateOnlineRows`)
  - a reward-modulated update (`UpdateFromReward`, node perturbation)
  - a cap on the RLS matrix P. Without it, P grew from 10³ to 4.9×10¹¹ in 20,000 steps on an unexciting input, and would overflow in a long session.
- **The pipeline credits its own outputs.** `FAutonomyPipeline` remembers the state behind each output and exposes `TrainReadout` (supervised) and `ReceiveReward`:
  - Rewards train the emotion outputs to anticipate the appraisal that follows a state (a learned somatic marker).
  - Rewards also train the action outputs, but only when `ActionExplorationStd > 0`. It is off by default.
- **Three callers now train it:**
  - `UDeepTreeEchoCore::ReceiveReward`, a new Blueprint-callable entry point
  - `DTEAvatarAgent::ReceiveReward`, whose learning block was empty
  - `FEmbodiedAutonomyPipeline::RecordDemonstration`, which now also trains the live readout
- **Tests:** 7 new tests run against the production readout header, not a mock (`CognitiveReadoutLearningTests.cpp`).
  - RLS learns a linear target to under 0.1% of the initial error.
  - Reward-only learning reaches under 5% of the initial policy error.
  - P stays bounded.

**Combat events now reward the core.**
- **Event path:** `UUnrealGamingMasteryIntegration::ProcessCombatEvent` computes `dte::ComputeCombatReward` (`Core/CombatReward.h`) and sends it to the `UDeepTreeEchoCore` on the same actor.
  - Damage the owner deals is rewarded.
  - Damage it takes is punished.
  - Each event is clamped to ±1 and scaled by `CombatRewardPerDamage`.
- **Automatic damage-taken reward:** the component binds the owner's `OnTakeAnyDamage`, so any damage applied to the owner is reported without game code.
  - Damage dealt still has to be reported by the game through `ProcessCombatEvent`.
- **Tests:** 6 new tests cover the reward function (`CombatRewardTests.cpp`). The binding itself is not tested; it uses the standard UE delegate API and was not compiled against real UE.
- **In the core, the reward trains only the emotion outputs.** `UDeepTreeEchoCore::TickAutonomyPipeline` discards the pipeline's output, so the core's action outputs drive nothing yet.

**What this does not change:**
- The repo has no game content (`Content/` holds only placeholders), so no pawn, map or Blueprint produces combat events yet.
- Auto-RL's weights are still not applied. As wired, it could not learn anyway: it receives the action before exploration noise is added.
- The pipeline itself still cannot be compiled outside Unreal, so only the readout's learning rules are tested directly. The pipeline wiring was checked only by compiling it against stub headers.

## Scoring rubric

Each capability gets two scores: one for the **component** in isolation and one for its use **in the live system**, meaning compiled into an Unreal module and called from the running loop.

| Score | Meaning |
|---|---|
| 0 | Absent |
| 1 | Names, docs or log-only functions |
| 2 | Scaffold: code runs but the core logic is simplified or placeholder |
| 3 | Real implementation, but untested against production code |
| 4 | Real, and tested against production code |
| 5 | Real, tested, with measured task performance against a baseline |

## Capability scores

| Capability | Component | Live system | Evidence |
|---|---|---|---|
| Temporal pattern learning (ESN) | **5** | 2 | Benchmark below. Live reservoir: `EchoReservoirNode.h:81-132`. Live readout never trained: `CognitiveReadoutNode.h:59`. `DTEReservoirCore` is used only by tests. |
| Language | 3 | 3 | Real `FHttpModule` calls to `/chat/completions` (`Core/DTELanguageModelBridge.cpp:342-401`). The capability belongs to the external model. `Language/LanguageSystem.cpp` is not compiled. |
| Symbolic reasoning (OpenCogEcho) | 4 | **0** | AtomSpace, pattern matcher (`src/pattern/matcher.cpp`) and URE (`src/ure/engine.cpp`) are real; 717 checks pass. PLN applies 3 of 7 declared rules, and `apply_rule` is a placeholder (`src/pln/inference.cpp:170-180, 320-331`). Nothing outside `OpenCogEcho/` uses it. |
| Cognitive cycle / streams | 2 | 2 | The live `FAutonomyPipeline::Tick` does real math (`AutonomyPipeline.h:273-377`), but its Echobeat output goes unused (`:309`). `UpdateCognitiveLoop` is a step counter plus uncompiled calls. |
| Memory | 3 | 2 | `HypergraphMemorySystem`: brute-force cosine retrieval and decay-based consolidation, but not compiled. Compiled `EchoSpaceMemoryBridge`: in-memory only, no persistence. |
| Learning / adaptation | 3 | **1** | Ridge and RLS exist (`CognitiveReadoutNode.h:91-131`) but are never called. `NanEchoSelfTrainer` only writes JSONL samples (`NanEchoSelfTrainer.h:226-273`). |
| Self-model / introspection | 2 | 2 | "Self-model accuracy" is a moving-average prediction error (`IntrospectionNode.h:282-292`). Self-modification scales one gain by 0.95 or 1.05, and only at autonomy level L3 (default target L2). |
| Active inference | 2 | 0 | Bayesian posterior update is real (`ActiveInferenceEngine.cpp:270-299`). The KL term is left out of the VFE total (`:372`), and the "gradient" covers entropy only (`:441-480`). Not compiled. |
| Emotion / affect | 2 | 1 | The live emotion update is driven by the zero readout (`AutonomyPipeline.h:321`). |
| Perception / embodiment | 2 | 2 | Vision input is distance-based salience of perceived actors (`UnrealEcho/DeepTreeEchoAvatar/Private/DeepTreeEchoAIController.cpp:243-293`). Output is NavMesh movement plus gaze (`:305-359`). There is no camera, audio or ASR input, the ML-adapter observation is zeroed (`MLAdapterBridge.h:365-373`), and MetaHuman DNA is simulated (`PythonDNACalibWrapper.cpp:10-12`). |
| Multi-channel communication | 1 | 1 | `UGatewayBridge` never opens a socket (`Source/AngelClaw/Gateway/GatewayBridge.cpp:66-69, 105`). |
| Evaluation / measurement | 1 | — | Only throughput and latency benchmarks existed before this evaluation; there were no task evals and no recorded results. |

## Measured results

### Build and tests

| Suite | Result |
|---|---|
| Standalone CMake build | 142/142 targets, 0 errors |
| ctest | 1,158/1,158 passed (10 s) |
| OpenCogEcho internal checks | 717/717 passed |

### Reservoir capability benchmark

The benchmark runs `DTEReservoirCore` with a ridge readout, 5 seeds each, on 5,000 steps: 200 washout, train up to step 4,000, test on the last 1,000.

**Tuned** hyperparameters were picked from a 27-point grid (spectral radius × leak rate × input scaling) using a validation slice inside the training data. **Defaults** are the repo's (spectral radius 0.9, leak rate 0.3, input scaling 1.0).

| Task | N | ESN, tuned | ESN, repo defaults | Linear delay line (20 taps) |
|---|---|---|---|---|
| NARMA-10, NRMSE (lower is better) | 100 | 0.307 ± 0.016 | 0.504 ± 0.022 | 0.426 ± 0.015 |
| NARMA-10, NRMSE (lower is better) | 400 | **0.147 ± 0.017** | 0.487 ± 0.019 | 0.426 ± 0.015 |
| Mackey-Glass one-step, NRMSE | 100 / 400 | 0.001 / <0.001 | 0.004 / 0.001 | 0.001 / 0.001 |
| Linear memory capacity | 100 / 400 | 33.0 ± 1.3 / 61.3 ± 1.5 (max 100 / 400) | — | — |

**What the benchmark shows:**

- **The reservoir is a sound ESN.** Tuned at N=400, its NARMA-10 error is 0.147, in line with published random-ESN results of roughly 0.1 to 0.2 at this size, and well ahead of the linear baseline.
- **The repo's default hyperparameters are poor for this task.** At N=400 they do worse than the linear baseline (0.487 vs 0.426), and they are the settings the live pipeline uses.
- **One-step Mackey-Glass is too easy to tell systems apart.** The linear baseline solves it too; a free-running multi-step prediction task would be a better test.
- **Memory capacity is ordinary for a random tanh reservoir.** It reaches 15–33% of the theoretical maximum, with no structured or orthogonal reservoir design.

This is a well-understood 2002-era technique working correctly. It is a component, not evidence of general intelligence.

## AGI readiness

No capability associated with general intelligence has been demonstrated:

- open-ended problem solving
- transfer across tasks
- learning from experience in the running agent
- grounded perception
- autonomous goal pursuit with measured success

The architecture's names (12-step cycle, 4E cognition, active inference, autognosis, wisdom) describe intended designs. In the current code, most of them are scaffolds or are not compiled into the running agent. The most capable part of the live system is the external language model it calls.

## Highest-value next steps

1. **Verify the Unreal build with UBT,** and add a UBT build to CI. The module now compiles every subsystem `DeepTreeEchoCore` calls (20 sources plus the Ion device), with header mirrors kept in sync by `tools/sync_uht_mirrors.py`.
   - Static checks pass: every call resolves to a compiled definition, there are no duplicate definitions, and no translation unit includes both a mirror and its original.
   - None of it has been compiled by a real Unreal toolchain.
2. **Feed the learning loop.** The readout can now learn, and damage taken rewards it automatically (see the update above). Next:
   - Build a test map with a pawn that carries the core and the gaming integration.
   - Report damage dealt through `ProcessCombatEvent`.
   - Make `TickAutonomyPipeline` act on the pipeline's action output. Only then enable `ActionExplorationStd`.
3. **Point tests at production code.** Replace test-local mock classes with the real headers, as `CognitiveActionArbiterTests.cpp` already does.
4. **Wire OpenCogEcho into a module.** Use it for at least one real decision in the loop; today it is standalone.
5. **Add task-level evaluations of the agent,** not just its components: a fixed game scenario with a score, measured over repeated runs and compared with a scripted baseline. Re-run this rubric afterwards.
6. **Re-tune the reservoir defaults** using the benchmark here (`DeepTreeEcho/Testing/Benchmarks/ESNCapabilityBenchmark.cpp`).
