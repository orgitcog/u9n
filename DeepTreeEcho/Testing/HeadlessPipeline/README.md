# Headless pipeline stand-ins

Put this directory first on the include path, then `Testing/UEStubs`, then `DeepTreeEcho`, and the real `Core/AutonomyPipeline.h` compiles and runs without Unreal.

Three headers are replaced, because they need engine file, JSON, HTTP or maths APIs. None of them affects the pipeline's outputs or its learning:

| Header | Stand-in |
|---|---|
| `Core/EigenToUEConverter.h` | empty (the pipeline includes it but uses nothing from it) |
| `Self/Persona/Humor/DTEHumorEngine.h` | never initialized, so the pipeline skips humour selection (telemetry only) |
| `Self/Persona/Backup/PersonaBackupRestore.h` | backups do nothing and return false |

Everything else is production code: reservoir, readout, agent-arena feedback, echobeats, somatic engine, introspection, membrane, Ion shell, self-model and identity network.
