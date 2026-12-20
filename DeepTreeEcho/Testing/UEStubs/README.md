# UE stand-in headers

Minimal stand-ins for Unreal Engine headers (`CoreMinimal.h`, `GameFramework/`, empty
`*.generated.h`, ...) used to compile and syntax-check DeepTreeEcho code outside Unreal.

They must stay out of `Source/DeepTreeEcho/`: a quoted include such as
`#include "CoreMinimal.h"` searches the including file's own folder first, so a stand-in
there would shadow the real engine header (and an empty `*.generated.h` would shadow the
header tool's output) in a real Unreal build.

Standalone CMake targets that need them add this folder to their include path.
