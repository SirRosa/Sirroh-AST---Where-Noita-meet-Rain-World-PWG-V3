#pragma once
#include "CoreMinimal.h"
#include "WorldField/Visual/SceneMode.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
namespace PWGv3Visual {
inline pwg::field::visual::SceneMode SelectedScene(){
    const auto* C=FCommandLine::Get();
    FString Side;
    const bool Scaled=FParse::Value(C,TEXT("PWGv3GP031ScaledSide="),Side)&&
        (Side==TEXT("128")||Side==TEXT("256"));
    return pwg::field::visual::selectScene({Scaled,
        FParse::Param(C,TEXT("PWGv3J3TerrainMP")),FParse::Param(C,TEXT("PWGv3Sandbox")),
        FParse::Param(C,TEXT("PWGv3Harness")),FParse::Param(C,TEXT("PWGv3J1Terrain")),
        FParse::Param(C,TEXT("PWGv3J3AttachedPilot")),FParse::Param(C,TEXT("PWGv3INTTerrainCatchPilot")),
        FParse::Param(C,TEXT("PWGv3GP031DiagnosticScene")),FParse::Param(C,TEXT("PWGv3GP031Showcase"))});
}
// Invalid explicit request remains visible to existing fail-closed scope check.
inline bool ShowcaseRequested(){return SelectedScene()!=pwg::field::visual::SceneMode::Diagnostic;}
inline bool ShowcaseScope(){return SelectedScene()==pwg::field::visual::SceneMode::Showcase;}
inline bool GuidedDecorationScope(){
    const auto* C=FCommandLine::Get();
    return FParse::Param(C,TEXT("PWGv3GP060Guided128"))&&
        FParse::Param(C,TEXT("PWGv3GP060V2Surface"))&&
        FParse::Param(C,TEXT("PWGv3GP060Decorations"))&&
        FParse::Param(C,TEXT("SirrohDeveloperNoSave"))&&
        !FParse::Param(C,TEXT("PWGv3J3TerrainMP"));
}
inline bool StyledSceneRequested(){
    return ShowcaseScope()||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031Style"));
}
}
