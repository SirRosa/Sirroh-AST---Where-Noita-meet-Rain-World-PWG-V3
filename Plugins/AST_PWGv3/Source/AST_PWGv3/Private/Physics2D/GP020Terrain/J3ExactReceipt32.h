// One local-only receipt mailbox for exact NP comparisons of the actual
// autonomous proxy's predicted history with its server-received state.
// No new RPC, serialized field, solver, or authority. The consuming domain
// independently checks retained history, current canonical field, and roster.
#pragma once
#include "../GP020Wire/TopologyWire32.h"
namespace d32::terrain::j3 {
class ExactReceiptInbox final {
    const wire::Profile profile_;
    uint64_t frame_=0;
    wire::Bytes bytes_;
public:
    explicit ExactReceiptInbox(wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy):
        profile_(selected){
        if(!wire::compatibleProfile(selected,peer))throw std::invalid_argument("receipt inbox profile");
    }
    // The UE caller must be the game-thread NP predicted/authority comparison.
    // Copy only an exact match, one bounded packet, monotonic latest observation.
    bool offer(uint64_t frame,std::span<const uint8_t> predicted,std::span<const uint8_t> authority){
        if(!frame||frame<=frame_||predicted.size()!=authority.size()||
           predicted.size()<wire::HeaderBytes||predicted.size()>wire::profileCap(profile_)||
           !std::equal(predicted.begin(),predicted.end(),authority.begin()))return false;
        try{
            // Legacy inbox also refuses an attached packet; exact legacy frame
            // comparison is unchanged, and actual local domain rechecks it.
            auto p=wire::decode(authority,profile_);
            if(!p||(profile_==wire::Profile::Attached&&p->seed.frame!=frame))return false;
            wire::Bytes next(authority.begin(),authority.end());bytes_.swap(next);frame_=frame;return true;}
        catch(...){return false;}
    }
    std::optional<wire::Bytes> takeThrough(uint64_t frame){
        if(bytes_.empty()||frame_>frame)return {};
        auto result=std::move(bytes_);bytes_.clear();return result;
    }
};
} // namespace d32::terrain::j3
