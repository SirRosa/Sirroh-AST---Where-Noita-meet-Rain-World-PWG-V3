#pragma once
#include "WorldField/ScaledFixtureA.h"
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
using pwg::field::a2::scaledfixture::SelectFixture;
using pwg::field::a2::scaledfixture::FixtureLimits;
}
