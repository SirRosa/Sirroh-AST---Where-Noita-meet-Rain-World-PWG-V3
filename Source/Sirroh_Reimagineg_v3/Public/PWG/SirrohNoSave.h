#pragma once
#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Ordinary Development play only. This is a persistence policy, not admission,
// filesystem permissions or a sandbox override. Reads remain untouched.
namespace SirrohNoSave
{
    inline bool EnabledFor(const TCHAR* CommandLine)
    {
#if UE_BUILD_DEVELOPMENT
        return FParse::Param(CommandLine,TEXT("SirrohDeveloperNoSave"));
#else
        return false;
#endif
    }

    inline bool Enabled() { return EnabledFor(FCommandLine::Get()); }

    inline bool PermitWrite(const TCHAR* Operation)
    {
        if (!Enabled()) return true;
        UE_LOG(LogTemp,Display,TEXT("SIRROH_NO_SAVE suppressed=%s"),Operation);
        return false;
    }
}
