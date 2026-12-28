# Deep Tree Echo toolset

AI-callable Unreal editor tools for Echo agents: find them, diagnose why one isn't learning, send it rewards or input, and run the test arena. For setting ordinary properties, use the engine's own tools.

**Status: never run in an editor.** The logic is tested against a fake `unreal` module, and the project names it uses are checked against the C++ headers:

```
python3 Plugins/DeepTreeEchoToolset/Tests/test_toolset.py
```

The plugin is off by default, because it needs the engine's experimental `ToolsetRegistry` plugin. On an engine that has it, enable `DeepTreeEchoToolset` and the MCP plugins in the project file. Then confirm that the toolset is listed, and add editor tests with the registry's `ToolCallTestCase`.
