#include "Instrumentation/ManualR3Witness.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/OutputDeviceRedirector.h"
#include "UObject/UObjectGlobals.h"
#include "CoreGlobals.h"
#include <atomic>

namespace PWGv3ManualR3 {
bool Requested()
{
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && PWGV3_WITH_BOX2D32
    const TCHAR* Cmd=FCommandLine::Get();
    FString Role;
    return FParse::Param(Cmd,TEXT("PWGv3GP050ManualR3")) &&
        APWGv3DynamicPlayground::R3PairLiveRequested() &&
        FParse::Param(Cmd,TEXT("PWGv3D2WriterPilot")) &&
        !FParse::Param(Cmd,TEXT("PWGv3D2Pilot")) &&
        !FParse::Param(Cmd,TEXT("PWGv3D2RoleEvidence")) &&
        !FParse::Param(Cmd,TEXT("PWGv3Persistence")) &&
        FParse::Value(Cmd,TEXT("PWGv3Role="),Role) &&
        (Role==TEXT("host")||Role==TEXT("client"));
#else
    return false;
#endif
}
bool StepCourseRequested()
{
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && PWGV3_WITH_BOX2D32
    const TCHAR* Cmd=FCommandLine::Get();
    FString Role;
    const bool MP=APWGv3DynamicPlayground::TraversalNPProtocolRequested()==11;
    return FParse::Param(Cmd,TEXT("PWGv3GP050StepCourse")) &&
        (MP||FParse::Param(Cmd,TEXT("PWGv3GP050ContinuousStepSP"))) &&
        FParse::Param(Cmd,TEXT("PWGv3Harness")) &&
        FParse::Param(Cmd,TEXT("PWGv3Sandbox")) &&
        FParse::Param(Cmd,TEXT("PWGv3J1Terrain")) &&
        FParse::Param(Cmd,TEXT("PWGv3D2WriterPilot")) &&
        !FParse::Param(Cmd,TEXT("PWGv3GP050ManualR3")) &&
        (MP||!FParse::Param(Cmd,TEXT("PWGv3J3TerrainMP"))) &&
        !FParse::Param(Cmd,TEXT("PWGv3GP050Product")) &&
        !FParse::Param(Cmd,TEXT("PWGv3D2Pilot")) &&
        !FParse::Param(Cmd,TEXT("PWGv3D2RoleEvidence")) &&
        !FParse::Param(Cmd,TEXT("PWGv3Persistence")) &&
        FParse::Value(Cmd,TEXT("PWGv3Role="),Role) &&
        (MP?(Role==TEXT("host")||Role==TEXT("client")):Role==TEXT("standalone"));
#else
    return false;
#endif
}
bool IntegratedTerrainRequested()
{
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && PWGV3_WITH_BOX2D32
    const TCHAR* Cmd=FCommandLine::Get();
    FString Role;
    return FParse::Param(Cmd,TEXT("PWGv3GP060IntegratedTerrain"))&&
        APWGv3DynamicPlayground::TraversalNPProtocolRequested()==9&&
        FParse::Param(Cmd,TEXT("PWGv3D2WriterPilot"))&&
        FParse::Param(Cmd,TEXT("SirrohDeveloperNoSave"))&&
        FParse::Param(Cmd,TEXT("PWGv3Harness"))&&FParse::Param(Cmd,TEXT("PWGv3Sandbox"))&&
        FParse::Param(Cmd,TEXT("PWGv3J1Terrain"))&&
        !FParse::Param(Cmd,TEXT("PWGv3GP050Product"))&&
        !FParse::Param(Cmd,TEXT("PWGv3D2Pilot"))&&!FParse::Param(Cmd,TEXT("PWGv3D2RoleEvidence"))&&
        !FParse::Param(Cmd,TEXT("PWGv3Persistence"))&&
        FParse::Value(Cmd,TEXT("PWGv3Role="),Role)&&(Role==TEXT("host")||Role==TEXT("client"));
#else
    return false;
#endif
}
namespace {
class FSuppressionWitness final : public FOutputDevice {
public:
    std::atomic<bool> Seen{false};
    bool CanBeUsedOnAnyThread() const override { return true; }
    bool CanBeUsedOnMultipleThreads() const override { return true; }
    void Serialize(const TCHAR* Text,ELogVerbosity::Type Verbosity,const FName& Category) override
    {
        // The existing UI subsystem emits this only after actually clearing
        // its legacy callback in the exact sandbox. No disk log is trusted.
        if (Verbosity==ELogVerbosity::Display &&
            Category==FName(TEXT("LogSirrohUI")) &&
            FCString::Strcmp(Text,TEXT("PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1"))==0)
            Seen.store(true);
    }
};
FSuppressionWitness Witness;
FDelegateHandle Preload;
bool bInstalled=false;
}
void Install()
{
    if((!Requested()&&!StepCourseRequested()&&!IntegratedTerrainRequested()) || bInstalled || !GLog)return;
    GLog->AddOutputDevice(&Witness);
    Witness.Seen.store(false);
    Preload=FCoreUObjectDelegates::PreLoadMap.AddLambda([](const FString&){Witness.Seen.store(false);});
    bInstalled=true;
}
void Shutdown()
{
    if(!bInstalled)return;
    FCoreUObjectDelegates::PreLoadMap.Remove(Preload);
    if(GLog)GLog->RemoveOutputDevice(&Witness);
    Witness.Seen.store(false);
    bInstalled=false;
}
bool LegacySuppressionObserved()
{
    return (Requested()||StepCourseRequested()||IntegratedTerrainRequested())&&bInstalled&&Witness.Seen.load();
}
}
