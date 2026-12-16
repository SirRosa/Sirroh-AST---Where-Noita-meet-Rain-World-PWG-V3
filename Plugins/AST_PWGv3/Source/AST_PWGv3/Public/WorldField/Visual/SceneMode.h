#pragma once
#include <cstdint>
namespace pwg::field::visual {
inline constexpr uint64_t ShowcaseGeneratorHash=0x4750333156533031ULL;
inline constexpr uint32_t StyleVersion=1,ShowcaseFineStyleVersion=2,GuidedV2StyleVersion=3;
enum class SceneMode:uint8_t{Diagnostic,Showcase,Invalid};
struct SceneSelection {
    bool scaled=false,ordinary=false,sandbox=false,harness=false,j1=false;
    bool attached=false,catchPilot=false,diagnostic=false,explicitShowcase=false;
};
inline SceneMode selectScene(const SceneSelection& s)noexcept{
    const bool eligible=s.scaled&&s.ordinary&&s.sandbox&&s.harness&&s.j1&&!s.attached;
    const bool diagnostic=s.catchPilot||s.diagnostic;
    if(s.explicitShowcase&&(!eligible||diagnostic))return SceneMode::Invalid;
    return eligible&&!diagnostic?SceneMode::Showcase:SceneMode::Diagnostic;
}
}
