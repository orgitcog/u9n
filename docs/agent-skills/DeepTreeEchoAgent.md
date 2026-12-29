# Unreal agent skill: DeepTreeEchoAgent

Source text for a project skill asset. To install it, connect an agent to the Unreal editor, check the existing skills for overlap, then create a skill asset with:

- **Folder:** `/Game/Skills/`
- **Asset name:** `DeepTreeEchoAgent`
- **Description** and **Instructions:** the two sections below, verbatim

Edit this file first and update the asset from it, so the two don't drift. The editor's skill tools need an engine version that ships them; check that against the project's engine version before relying on this.

## Description

Guidance for working with Deep Tree Echo agents in this project: placing one in a level, giving it something to learn from, and changing its C++. Apply it whenever a task involves the Deep Tree Echo core, its reservoir, memory or body schema, or an Echo avatar's behaviour or speech.

## Instructions

**What to trust**

- Most Deep Tree Echo C++ in the repository is not compiled. Only sources inside a registered module's folder are built, and many of those are thin wrappers that include a file from the shared tree. A class that exists in the tree may not exist in the editor. If you can't find it in the editor, check whether a module pulls it in before assuming a mistake.
- Status tables in the older docs describe intentions. The capability evaluation at the repository root records what has actually been measured.

**Placing an agent**

- One core component on a pawn is enough. At begin play it adopts supporting components the actor already has and creates the rest. Add one by hand only to configure it.
- An untrained agent does nothing. Its action outputs start at zero and stay there until a reward or demonstration trains them. A motionless agent is not a bug.
- Built-in sensing covers the agent's own motion and the few nearest pawns, nothing else. Every pawn counts, including the player's and spectators, so stray pawns become distractors. Anything else the agent should notice must be fed in as sensory input.
- Body awareness needs a bound skeleton. Without one, the body schema reports a constant default pose, and the memory fed from it holds nothing about the world.

**Getting it to learn**

- Learning actions from reward needs exploration noise, which is off by default and read once at startup. Set it before play begins.
- Reward is credited to the most recent action. Give it every tick, after the action's effect is visible and before the next action is chosen; set tick prerequisites rather than relying on default order. Sparse or late reward learns poorly.
- Keep rewards roughly between -1 and 1, and base them on change (progress) rather than state (distance).
- Make movement respond almost immediately. Slow acceleration blurs which action earned the reward.
- Judge learning by reward over time against the same setup without rewards, not by watching. Expect minutes of play, not seconds, and repeat with several seeds.
- An agent that has several tasks must be told which one it is in, unless it can hear a beat that marks it. Each named task keeps its own learned actions; without that, a new task overwrites the old one.
- Feed the agent inputs whose meaning and range stay put. A skill learned on one input fails when that input drifts, even slowly.
- Start from the built-in test arena, a game mode that builds itself in an empty level, before designing a new scenario.

**Speech**

- Every word a character says, writes or thinks must come from the project's language model bridge. Never add canned, templated, random or fallback lines, not even as placeholders. If the model is unavailable, the character stays silent.

**Changing C++**

- Headers with reflected types that live outside a module folder have an identical copy inside it for the header tool. Edit the original, then run the repository's mirror sync script. Never edit the copy.
- Reflected type names must be unique across the whole project. The tree reuses similar names for different structs, so search before adding one.
- The repository ignores files without an extension. Third-party headers of that kind can be missing from a clean checkout while the build works locally.
- After changing the decision pipeline or its learning rules, run the headless tests. They execute the production pipeline without the editor and catch crashes that reading the code does not.
