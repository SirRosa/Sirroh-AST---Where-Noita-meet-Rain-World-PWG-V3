#pragma once
#include <cstdint>

namespace PWGStepPose {
// Diagnostic only: a flag readback is not proof of a later source update.
// Compare successive samples of the same native instances and role. Never
// interpret an animation update counter as an exact animation playback time.
struct FPostProcessSample
{
    std::uint64_t Frame=0;
    std::uint32_t BoneFrame=0, BoneRevision=0;
    std::uintptr_t Anim=0, Post=0;
    std::int16_t AnimUpdate=-1, PostUpdate=-1;
    int Role=0;
    bool Trial=false, Disabled=false, Eligible=false, OwnsDisable=false;
};
class FPostProcessReadback
{
    FPostProcessSample Last{};
    std::uint64_t StableSince=0;
    bool HasLast=false;
public:
    void Reset(){HasLast=false;StableSince=0;}
    bool Observe(const FPostProcessSample& S)
    {
        const auto P=Last;
        const bool Same=HasLast&&P.Anim==S.Anim&&P.Post==S.Post&&P.Role==S.Role&&
            P.Trial==S.Trial&&P.Disabled==S.Disabled&&P.Eligible==S.Eligible&&P.OwnsDisable==S.OwnsDisable&&
            S.Frame>P.Frame&&S.Frame-P.Frame==1;
        Last=S;HasLast=true;
        if(!Same){StableSince=S.Frame;return false;}
        const bool ExpectedOff=S.Trial&&S.Role==1;
        if(!S.Anim||!S.Post||S.Disabled!=ExpectedOff||S.Eligible==ExpectedOff||
           S.OwnsDisable!=ExpectedOff||(S.Role!=1&&S.Role!=2&&S.Role!=3)||
           S.Frame>UINT32_MAX||S.BoneFrame> S.Frame||S.BoneFrame<=StableSince||
           S.Frame-S.BoneFrame>1||S.BoneFrame<=P.BoneFrame||S.BoneRevision==P.BoneRevision||
           S.AnimUpdate==-1||P.AnimUpdate==-1||S.AnimUpdate==P.AnimUpdate)return false;
        // A disabled post process may be present but never updated. That
        // does not establish a controlled transition from its active state.
        if(S.PostUpdate==-1||P.PostUpdate==-1)return false;
        return ExpectedOff?S.PostUpdate==P.PostUpdate:S.PostUpdate!=P.PostUpdate;
    }
};
}
