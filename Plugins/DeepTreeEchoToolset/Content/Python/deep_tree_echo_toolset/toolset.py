import math

import toolset_registry
import unreal


@unreal.uclass()
class DeepTreeEchoToolset(unreal.ToolsetDefinition):
    """Finds, diagnoses and trains Deep Tree Echo agents: actors carrying the
    Deep Tree Echo core component. Also switches the current level to the
    self-building test arena, where an agent learns to approach a target."""

    @toolset_registry.tool_call
    @staticmethod
    def list_agents() -> list[str]:
        """Lists the Echo agents in the running game, or in the open level
        when no game is running.

        Returns:
            Actor names, as the other tools expect them.
        """
        return sorted(
            actor.get_name()
            for actor in DeepTreeEchoToolset._actors(unreal.Actor)
            if DeepTreeEchoToolset._core_of(actor)
        )

    @toolset_registry.tool_call
    @staticmethod
    def find_learning_problems(agent_name: str) -> list[str]:
        """Checks an agent for setup problems that stop it moving or learning.

        Returns:
            One sentence per problem. Empty means none of the known problems
            were found, not that the agent is learning.
        """
        actor, core = DeepTreeEchoToolset._require_agent(agent_name)
        problems = []
        if core.get_editor_property('action_exploration_std') <= 0.0:
            problems.append(
                'Exploration noise is 0, so reward cannot train actions. '
                'It is read when play starts, so set it before then.'
            )
        if not core.get_editor_property('enable_autonomy_pipeline'):
            problems.append('The autonomy pipeline is off, so the agent neither acts nor learns.')
        if not core.get_editor_property('drive_owner_movement'):
            problems.append(
                'The core does not move the actor itself. That is fine only if '
                'game code acts on its action intents.'
            )
        elif not isinstance(actor, unreal.Pawn):
            problems.append('The actor is not a pawn, so the core cannot move it.')
        if core.get_editor_property('sense_environment'):
            radius = core.get_editor_property('sense_radius')
            nearby = [
                pawn for pawn in DeepTreeEchoToolset._actors(unreal.Pawn)
                if pawn != actor and actor.get_distance_to(pawn) < radius
            ]
            if not nearby:
                problems.append('No other pawn is in sensing range, so the agent senses only its own motion.')
            elif len(nearby) > 1:
                names = ', '.join(sorted(pawn.get_name() for pawn in nearby))
                problems.append(f'It senses several pawns, which may distract it: {names}.')
        if not actor.get_component_by_class(unreal.SkeletalMeshComponent):
            problems.append('There is no skeletal mesh, so body schema and memory see a constant default pose.')
        return problems

    @toolset_registry.tool_call
    @staticmethod
    def get_action_preferences(agent_name: str) -> list[float]:
        """Gets the agent's most recent actions.

        Returns:
            16 values; the first two are forward and right movement, where 1
            is full speed. All zeros means untrained. Empty means it has not
            acted since play started.
        """
        _, core = DeepTreeEchoToolset._require_agent(agent_name)
        return [float(value) for value in core.get_editor_property('last_action_preferences')]

    @toolset_registry.tool_call
    @staticmethod
    def send_reward(agent_name: str, reward: float) -> None:
        """Rewards a running agent for its most recent action. Useful for
        checking the wiring; training needs a reward every tick from game code.

        Args:
            reward: -1 (bad) to 1 (good).
        """
        if not math.isfinite(reward) or abs(reward) > 1.0:
            raise ValueError('reward must be between -1 and 1.')
        DeepTreeEchoToolset._require_running_agent(agent_name).receive_reward(reward)

    @toolset_registry.tool_call
    @staticmethod
    def send_sensory_input(agent_name: str, values: list[float], modality: str) -> None:
        """Replaces a running agent's built-in sensing for one tick.

        Args:
            values: Up to 32 numbers, ideally between -1 and 1. Trained
                agents expect the meaning of each position to stay the same.
            modality: Free text, except that "Motor" or "Action" and
                "Internal" or "Reflective" also route to those streams.
        """
        if not values or len(values) > 32:
            raise ValueError('values must hold 1 to 32 numbers.')
        if not all(math.isfinite(value) for value in values):
            raise ValueError('values must be finite numbers.')
        DeepTreeEchoToolset._require_running_agent(agent_name).process_sensory_input(values, modality)

    @toolset_registry.tool_call
    @staticmethod
    def enable_test_arena() -> None:
        """Makes the open level run the test arena on the next play. Works in
        an empty level. Replaces the level's game mode override; does not save."""
        DeepTreeEchoToolset._set_level_game_mode(unreal.DTETestArenaGameMode.static_class())

    @toolset_registry.tool_call
    @staticmethod
    def disable_test_arena() -> None:
        """Clears the open level's game mode override if it is the test arena,
        returning it to the project default. Does not save."""
        settings = DeepTreeEchoToolset._editor_world().get_world_settings()
        current = settings.get_editor_property('default_game_mode')
        if current != unreal.DTETestArenaGameMode.static_class():
            raise ValueError('The open level does not use the test arena.')
        DeepTreeEchoToolset._set_level_game_mode(None)

    @toolset_registry.tool_call
    @staticmethod
    def get_arena_progress() -> dict[str, float]:
        """Gets how well the arena agent is learning in the running game.

        Returns:
            recent_mean_reward: average over about 1000 ticks; near 0 is
                untrained, and going straight at the target scores about 0.97.
            reaches: targets reached since play started.
            rewarded_ticks: learning steps so far; expect tens of thousands
                before performance settles.
        """
        if not DeepTreeEchoToolset._game_world():
            raise RuntimeError('No game is running.')
        agents = DeepTreeEchoToolset._actors(unreal.DTETestArenaAgent)
        if not agents:
            raise RuntimeError('The running level has no arena agent.')
        return {
            name: float(agents[0].get_editor_property(name))
            for name in ('recent_mean_reward', 'reaches', 'rewarded_ticks')
        }

    @staticmethod
    def _editor_world() -> unreal.World:
        return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

    @staticmethod
    def _game_world() -> unreal.World:
        return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()

    @staticmethod
    def _actors(actor_class) -> list:
        world = DeepTreeEchoToolset._game_world() or DeepTreeEchoToolset._editor_world()
        return list(unreal.GameplayStatics.get_all_actors_of_class(world, actor_class))

    @staticmethod
    def _core_of(actor):
        return actor.get_component_by_class(unreal.DeepTreeEchoCore)

    @staticmethod
    def _require_agent(agent_name: str) -> tuple:
        for actor in DeepTreeEchoToolset._actors(unreal.Actor):
            if actor.get_name() == agent_name:
                core = DeepTreeEchoToolset._core_of(actor)
                if not core:
                    raise ValueError(f'{agent_name} has no Deep Tree Echo core.')
                return actor, core
        raise ValueError(f'No actor is named {agent_name}.')

    @staticmethod
    def _require_running_agent(agent_name: str):
        _, core = DeepTreeEchoToolset._require_agent(agent_name)
        if not core.is_system_initialized():
            raise RuntimeError(f'{agent_name} is not running. Start play first.')
        return core

    @staticmethod
    def _set_level_game_mode(game_mode_class) -> None:
        settings = DeepTreeEchoToolset._editor_world().get_world_settings()
        with unreal.ScopedEditorTransaction('Set Deep Tree Echo test arena'):
            settings.set_editor_property('default_game_mode', game_mode_class)
