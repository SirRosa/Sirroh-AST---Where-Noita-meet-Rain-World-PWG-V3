#pragma once
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Plan/G6TerrainSource.h"
#include "Integration/GP020GP030J1.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace PWGv3J3UE {
// Trusted local opt-in, not selected from a packet. The authenticated
// admission still carries the original physical 10cm-unit fixture values.
// The field profile and identity hash are independently verified on receive.
inline std::optional<uint16_t> LocalScaledSide(){
    const auto* Cmd=FCommandLine::Get();
    if(!FString(Cmd).Contains(TEXT("PWGv3GP031ScaledSide=")))return uint16_t(0);
    FString Value;
    if(!FParse::Value(Cmd,TEXT("PWGv3GP031ScaledSide="),Value)||
       !FParse::Param(Cmd,TEXT("PWGv3J3TerrainMP"))||
       !FParse::Param(Cmd,TEXT("PWGv3J1Terrain"))||
       !FParse::Param(Cmd,TEXT("PWGv3Sandbox"))||
       !FParse::Param(Cmd,TEXT("PWGv3Harness"))||
       FParse::Param(Cmd,TEXT("PWGv3J3AttachedPilot")))return {};
    if(Value==TEXT("128"))return uint16_t(128);
    if(Value==TEXT("256"))return uint16_t(256);
    return {};
}
// The terrain recipe is selected locally; an incoming packet cannot opt in.
// Zero is the unchanged 040/050 terrain source.
inline std::optional<uint64_t> LocalIntegratedTerrainSeed(){
    const auto* Cmd=FCommandLine::Get();
    if(!FParse::Param(Cmd,TEXT("PWGv3GP060IntegratedTerrain")))return uint64_t(0);
    int32 Seed=0;
    const auto Side=LocalScaledSide();
    if(!Side||*Side!=128||
       !FParse::Param(Cmd,TEXT("PWGv3GP040TraversalNP"))||
       FParse::Param(Cmd,TEXT("PWGv3GP040TraversalOwnersNP"))||
       FParse::Param(Cmd,TEXT("PWGv3GP050StepCourse"))||
       FParse::Param(Cmd,TEXT("PWGv3GP060FreshSlice"))||
       !FParse::Value(Cmd,TEXT("PWGv3GP060RecipeSeed="),Seed)||Seed<=0)return {};
    const FString Args(Cmd);
    if(FParse::Param(Cmd,TEXT("PWGv3GP050Product"))){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        FString Role;
        if(!FParse::Param(Cmd,TEXT("PWGv3DeveloperAdmission"))||!FParse::Param(Cmd,TEXT("PWGv3GP050Tool"))||
           !FParse::Param(Cmd,TEXT("PWGv3GP031DiagnosticScene"))||!FParse::Param(Cmd,TEXT("SirrohDeveloperNoSave"))||
           FParse::Param(Cmd,TEXT("PWGv3Persistence"))||FParse::Param(Cmd,TEXT("PWGv3GP050R4"))||
           FParse::Param(Cmd,TEXT("PWGv3GP050R4Restore"))||Args.Contains(TEXT("PWGv3GP031F5Replay="))||
           Args.Contains(TEXT("PWGv3GP050R3Dormant="))||FParse::Param(Cmd,TEXT("PWGv3GP031F5Resume"))||
           !FParse::Value(Cmd,TEXT("PWGv3Role="),Role)||(Role!=TEXT("host")&&Role!=TEXT("client"))||
           ((Role==TEXT("host"))!=Args.Contains(TEXT("PWGv3GP031F5Root="))))return {};
#else
        return {};
#endif
    }else if(Args.Contains(TEXT("PWGv3GP031F5")))return {};
    return uint64_t(Seed);
}
using pwg::field::a2::scaledfixture::SelectFixture;
using pwg::field::a2::scaledfixture::FixtureLimits;
}
