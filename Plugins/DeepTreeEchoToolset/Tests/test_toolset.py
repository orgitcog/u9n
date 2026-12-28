"""Tests the toolset's logic against a fake `unreal` module, without an editor.

    python3 Plugins/DeepTreeEchoToolset/Tests/test_toolset.py

They do not prove that the tools work in Unreal. In an editor with
ToolsetRegistry, add ToolCallTestCase tests that call the real tools.
"""
import contextlib
import os
import re
import sys
import types
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'Content', 'Python'))


class FakeObject:
    def __init__(self, name='', components=(), **properties):
        self.name, self.components, self.properties = name, list(components), properties

    def get_name(self):
        return self.name

    def get_editor_property(self, name):
        return self.properties[name]

    def set_editor_property(self, name, value):
        self.properties[name] = value

    def get_component_by_class(self, cls):
        return next((c for c in self.components if isinstance(c, cls)), None)

    def get_distance_to(self, other):
        return abs(self.properties.get('x', 0) - other.properties.get('x', 0))

    @classmethod
    def static_class(cls):
        return cls


class Actor(FakeObject): pass
class Pawn(Actor): pass
class DTETestArenaAgent(Pawn): pass
class DTETestArenaGameMode(Actor): pass
class SkeletalMeshComponent(FakeObject): pass


class DeepTreeEchoCore(FakeObject):
    def __init__(self, running=False, **properties):
        super().__init__(**{**dict(
            action_exploration_std=0.3, enable_autonomy_pipeline=True, drive_owner_movement=True,
            sense_environment=True, sense_radius=1000.0, last_action_preferences=[]), **properties})
        self.running, self.calls = running, []

    def is_system_initialized(self):
        return self.running

    def receive_reward(self, reward):
        self.calls.append(('reward', reward))

    def process_sensory_input(self, values, modality):
        self.calls.append(('input', values, modality))


class World:
    def __init__(self, actors=()):
        self.actors = list(actors)
        self.settings = FakeObject(default_game_mode=None)

    def get_world_settings(self):
        return self.settings


state = types.SimpleNamespace(editor=World(), game=None)
unreal = types.ModuleType('unreal')
unreal.uclass = lambda: (lambda cls: cls)
unreal.ToolsetDefinition = object
unreal.UnrealEditorSubsystem = object
unreal.World = World
unreal.get_editor_subsystem = lambda _: types.SimpleNamespace(
    get_editor_world=lambda: state.editor, get_game_world=lambda: state.game)
unreal.GameplayStatics = types.SimpleNamespace(
    get_all_actors_of_class=lambda world, cls: [a for a in world.actors if isinstance(a, cls)])
unreal.ScopedEditorTransaction = lambda _: contextlib.nullcontext()
for fake in (Actor, Pawn, DTETestArenaAgent, DTETestArenaGameMode, SkeletalMeshComponent, DeepTreeEchoCore):
    setattr(unreal, fake.__name__, fake)
registry = types.ModuleType('toolset_registry')
registry.tool_call = lambda function: function
sys.modules.update(unreal=unreal, toolset_registry=registry)

from deep_tree_echo_toolset.toolset import DeepTreeEchoToolset as Tools  # noqa: E402


def healthy_scene(**core_properties):
    core = DeepTreeEchoCore(**core_properties)
    echo = Pawn('Echo', [core, SkeletalMeshComponent()], x=0)
    return echo, core, [echo, Pawn('Target', x=500)]


class ToolsetTests(unittest.TestCase):
    def setUp(self):
        self.echo, self.core, actors = healthy_scene()
        state.editor, state.game = World(actors), None

    def test_lists_only_actors_with_a_core(self):
        self.assertEqual(Tools.list_agents(), ['Echo'])

    def test_prefers_the_running_game(self):
        state.game = World([Pawn('Runner', [DeepTreeEchoCore()])])
        self.assertEqual(Tools.list_agents(), ['Runner'])

    def test_healthy_agent_has_no_problems(self):
        self.assertEqual(Tools.find_learning_problems('Echo'), [])

    def test_reports_each_setup_problem(self):
        def distractor(): state.editor.actors.append(Pawn('Stray', x=10))
        def alone(): state.editor.actors.pop()
        def far(): self.core.properties.update(sense_radius=100.0)
        def boneless(): self.echo.components.pop()
        cases = {
            'Exploration noise': lambda: self.core.properties.update(action_exploration_std=0.0),
            'pipeline is off': lambda: self.core.properties.update(enable_autonomy_pipeline=False),
            'does not move the actor': lambda: self.core.properties.update(drive_owner_movement=False),
            'Stray, Target': distractor,
            'No other pawn': alone,
            'only its own motion': far,
            'skeletal mesh': boneless,
        }
        for expected, break_it in cases.items():
            with self.subTest(expected):
                self.setUp()
                break_it()
                problems = Tools.find_learning_problems('Echo')
                self.assertEqual(len(problems), 1)
                self.assertIn(expected, problems[0])

    def test_reports_actor_that_is_not_a_pawn(self):
        state.editor.actors[0] = Actor('Echo', [self.core, SkeletalMeshComponent()], x=0)
        self.assertIn('not a pawn', Tools.find_learning_problems('Echo')[0])

    def test_unknown_and_coreless_actors_raise(self):
        for name in ('Nobody', 'Target'):
            with self.subTest(name), self.assertRaisesRegex(ValueError, name):
                Tools.get_action_preferences(name)

    def test_action_preferences(self):
        self.core.properties['last_action_preferences'] = [1, 0.5]
        self.assertEqual(Tools.get_action_preferences('Echo'), [1.0, 0.5])

    def test_reward_and_input_reach_a_running_core(self):
        self.core.running = True
        Tools.send_reward('Echo', 1.0)
        Tools.send_sensory_input('Echo', [0.5], 'Visual')
        self.assertEqual(self.core.calls, [('reward', 1.0), ('input', [0.5], 'Visual')])

    def test_reward_and_input_need_a_running_core(self):
        with self.assertRaisesRegex(RuntimeError, 'Start play'):
            Tools.send_reward('Echo', 1.0)
        with self.assertRaisesRegex(RuntimeError, 'Start play'):
            Tools.send_sensory_input('Echo', [0.5], 'Visual')

    def test_bad_reward_and_input_are_rejected(self):
        self.core.running = True
        for reward in (1.5, -2.0, float('nan'), float('inf')):
            with self.subTest(reward), self.assertRaises(ValueError):
                Tools.send_reward('Echo', reward)
        for values in ([], [0.0] * 33, [float('nan')]):
            with self.subTest(values), self.assertRaises(ValueError):
                Tools.send_sensory_input('Echo', values, 'Visual')
        self.assertEqual(self.core.calls, [])

    def test_arena_toggles_and_keeps_other_game_modes(self):
        settings = state.editor.settings
        Tools.enable_test_arena()
        self.assertIs(settings.get_editor_property('default_game_mode'), DTETestArenaGameMode)
        Tools.disable_test_arena()
        self.assertIsNone(settings.get_editor_property('default_game_mode'))
        settings.set_editor_property('default_game_mode', Actor)
        with self.assertRaises(ValueError):
            Tools.disable_test_arena()
        self.assertIs(settings.get_editor_property('default_game_mode'), Actor)

    def test_arena_progress(self):
        with self.assertRaisesRegex(RuntimeError, 'No game'):
            Tools.get_arena_progress()
        state.game = World()
        with self.assertRaisesRegex(RuntimeError, 'no arena agent'):
            Tools.get_arena_progress()
        state.game.actors.append(DTETestArenaAgent('A', recent_mean_reward=0.8, reaches=3, rewarded_ticks=10))
        self.assertEqual(Tools.get_arena_progress(),
                         {'recent_mean_reward': 0.8, 'reaches': 3.0, 'rewarded_ticks': 10.0})


class HeaderAgreementTests(unittest.TestCase):
    """The names the tools use must exist, exposed to scripts, in the C++."""

    @staticmethod
    def exposed(header):
        with open(os.path.join(REPO, 'Source', 'DeepTreeEcho', header), encoding='utf-8') as file:
            text = file.read()
        found = re.findall(r'UPROPERTY\([^\n]*Blueprint(?:ReadWrite|ReadOnly)[^\n]*\n\s*[\w<>:*]+\s+(\w+)', text)
        found += re.findall(r'UFUNCTION\(BlueprintCallable[^\n]*\n\s*[\w<>]+\s+(\w+)\(', text)
        bare = (re.sub(r'^b(?=[A-Z])', '', name) for name in found)
        return {re.sub(r'(?<=[a-z0-9])(?=[A-Z])', '_', name).lower() for name in bare}

    def test_core_names(self):
        self.assertLessEqual({
            'action_exploration_std', 'enable_autonomy_pipeline', 'drive_owner_movement', 'sense_environment',
            'sense_radius', 'last_action_preferences', 'receive_reward', 'process_sensory_input',
            'is_system_initialized'}, self.exposed('DeepTreeEchoCore.h'))

    def test_arena_names(self):
        self.assertLessEqual({'recent_mean_reward', 'reaches', 'rewarded_ticks'}, self.exposed('DTETestArena.h'))


if __name__ == '__main__':
    unittest.main()
