#!/usr/bin/env python3
"""Keep the DeepTreeEcho module's header mirrors identical to their originals.

Unreal's header tool (UHT) only scans headers inside the module folder
(Source/DeepTreeEcho), but most DeepTreeEcho classes live in the DeepTreeEcho/
and UnrealEcho/ trees. Each reflected header (UCLASS/USTRUCT/UENUM) that the
module compiles therefore has a byte-identical copy in Source/DeepTreeEcho.
The copies must stay identical: the class body is compiled from the original,
but GENERATED_BODY() expands macros UHT keyed to the mirror's line numbers.

Usage:
    python3 tools/sync_uht_mirrors.py          # copy originals over mirrors
    python3 tools/sync_uht_mirrors.py --check  # exit 1 if any mirror differs
"""
import filecmp
import os
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (original, mirror) pairs, relative to the repository root
MIRRORS = [
    ("DeepTreeEcho/Cognition4E/4ECognition/DNABodySchemaBinding.h",
     "Source/DeepTreeEcho/DNABodySchemaBinding.h"),
    ("DeepTreeEcho/Cognition4E/4ECognition/EmbodiedCognitionComponent.h",
     "Source/DeepTreeEcho/EmbodiedCognitionComponent.h"),
    ("DeepTreeEcho/Cognition4E/Embodied4ECognition.h",
     "Source/DeepTreeEcho/Embodied4ECognition.h"),
    ("DeepTreeEcho/Cognition4E/Sensorimotor/SensorimotorIntegration.h",
     "Source/DeepTreeEcho/SensorimotorIntegration.h"),
    ("DeepTreeEcho/Core/CognitiveCycleManager.h",
     "Source/DeepTreeEcho/CognitiveCycleManager.h"),
    ("DeepTreeEcho/Core/DTELanguageModelBridge.h",
     "Source/DeepTreeEcho/DTELanguageModelBridge.h"),
    ("DeepTreeEcho/Core/DeepTreeEchoCore.h",
     "Source/DeepTreeEcho/DeepTreeEchoCore.h"),
    ("DeepTreeEcho/Core/Sys6OperadEngine.h",
     "Source/DeepTreeEcho/Sys6OperadEngine.h"),
    ("DeepTreeEcho/Core/System5/System5CognitiveIntegration.h",
     "Source/DeepTreeEcho/System5CognitiveIntegration.h"),
    ("DeepTreeEcho/Core/Taskflow/TaskflowCognitiveScheduler.h",
     "Source/DeepTreeEcho/TaskflowCognitiveScheduler.h"),
    ("DeepTreeEcho/Enaction/ActiveInference/AXIOMActiveInference.h",
     "Source/DeepTreeEcho/AXIOMActiveInference.h"),
    ("DeepTreeEcho/Memory/EpisodicMemorySystem.h",
     "Source/DeepTreeEcho/EpisodicMemorySystem.h"),
    ("DeepTreeEcho/Memory/HypergraphMemorySystem.h",
     "Source/DeepTreeEcho/HypergraphMemorySystem.h"),
    ("DeepTreeEcho/Reservoir/DeepCognitiveBridge.h",
     "Source/DeepTreeEcho/DeepCognitiveBridge.h"),
    ("DeepTreeEcho/Reservoir/DeepTreeEchoReservoir.h",
     "Source/DeepTreeEcho/DeepTreeEchoReservoir.h"),
    ("DeepTreeEcho/Reservoir/EchoStateNetwork.h",
     "Source/DeepTreeEcho/EchoStateNetwork.h"),
    ("DeepTreeEcho/Reservoir/ReservoirCognitiveIntegration.h",
     "Source/DeepTreeEcho/ReservoirCognitiveIntegration.h"),
    ("DeepTreeEcho/Reservoir/TetradicReservoirIntegration.h",
     "Source/DeepTreeEcho/TetradicReservoirIntegration.h"),
    ("DeepTreeEcho/Self/EchoSelf/EchoSelfIntegration.h",
     "Source/DeepTreeEcho/EchoSelfIntegration.h"),
    ("DeepTreeEcho/Self/EchoSelf/EchoSpaceMemoryBridge.h",
     "Source/DeepTreeEcho/EchoSpaceMemoryBridge.h"),
    ("DeepTreeEcho/Self/EchoSelf/HypergraphBridgeAdapter.h",
     "Source/DeepTreeEcho/HypergraphBridgeAdapter.h"),
    ("DeepTreeEcho/Self/EchoSelf/ToroidalCognitiveAdapter.h",
     "Source/DeepTreeEcho/ToroidalCognitiveAdapter.h"),
    ("DeepTreeEcho/Self/Introspection/AutognosisSystem.h",
     "Source/DeepTreeEcho/AutognosisSystem.h"),
    ("DeepTreeEcho/Wisdom/RelevanceRealizationEnnead.h",
     "Source/DeepTreeEcho/RelevanceRealizationEnnead.h"),
    ("DeepTreeEcho/Wisdom/WisdomCultivation.h",
     "Source/DeepTreeEcho/WisdomCultivation.h"),
    ("UnrealEcho/Cognitive/DeepTreeEchoCognitiveCore.h",
     "Source/DeepTreeEcho/DeepTreeEchoCognitiveCore.h"),
    ("UnrealEcho/Consciousness/RecursiveMutualAwarenessSystem.h",
     "Source/DeepTreeEcho/RecursiveMutualAwarenessSystem.h"),
]


def main():
    check = "--check" in sys.argv[1:]
    stale = []
    for original, mirror in MIRRORS:
        src = os.path.join(ROOT, original)
        dst = os.path.join(ROOT, mirror)
        if os.path.isfile(dst) and filecmp.cmp(src, dst, shallow=False):
            continue
        stale.append(mirror)
        if not check:
            shutil.copyfile(src, dst)
    if check and stale:
        print("Header mirrors out of date (run tools/sync_uht_mirrors.py):")
        for mirror in stale:
            print("  " + mirror)
        return 1
    if not check:
        print(f"{len(stale)} mirror(s) updated, {len(MIRRORS) - len(stale)} already current")
    return 0


if __name__ == "__main__":
    sys.exit(main())
