// GP050 J2 exact old native callback hold. No grant, network identity,
// solver mutation, or gameplay authority. UE supplies independently
// observed actor identity and member/retirement state.
#pragma once
#include <cstdint>
#include <optional>
namespace d32::terrain::j3::j2callback {
struct Stamp {
    uint64_t epoch=0,capsule=0,revision=0,geometry=0,frame=0;
    int64_t nativeOrigin=-1;
    bool authority=false;
    uint8_t protocol=0;
};
inline bool allows(bool exactActor,bool member,bool queued,bool physicalBody,
                   const Stamp& retired,const std::optional<Stamp>& prior)noexcept{
    if(!exactActor)return false;
    // A native member may be held only after the actual retirement is queued;
    // a retired/nonmember actor may not have a surviving solver body.
    if(member?(!queued||!retired.capsule):physicalBody)return false;
    if(!prior)return true; // seed-free old actor stays inert
    const auto& s=*prior;
    return retired.epoch&&retired.capsule&&retired.revision&&retired.geometry&&retired.frame&&
        retired.nativeOrigin>=0&&s.authority&&s.protocol==9&&s.epoch==retired.epoch&&
        s.capsule==retired.capsule&&s.revision==retired.revision&&s.geometry==retired.geometry&&
        s.nativeOrigin==retired.nativeOrigin&&s.frame>0&&s.frame<=retired.frame;
}
}
