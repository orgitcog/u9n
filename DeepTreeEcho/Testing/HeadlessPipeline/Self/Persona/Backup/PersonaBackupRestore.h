#pragma once
// Headless stand-in: see ../../../README.md
#include "CoreMinimal.h"

struct FPersonaBackupRestore
{
    template <typename... TArgs>
    static bool CreateBackup(const FString&, const TArgs&...) { return false; }
};
