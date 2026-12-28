import atexit

import unreal

from deep_tree_echo_toolset.toolset import DeepTreeEchoToolset

unreal.ToolsetRegistry.register_toolset_class(DeepTreeEchoToolset)
atexit.register(unreal.ToolsetRegistry.unregister_toolset_class, DeepTreeEchoToolset)
