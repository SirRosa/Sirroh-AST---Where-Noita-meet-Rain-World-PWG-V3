// One local-only receipt mailbox for exact NP comparisons of the actual
// autonomous proxy's predicted history with its server-received state.
// No new RPC, serialized field, solver, or authority. The consuming domain
// independently checks retained history, current canonical field, and roster.
#pragma once
#include "J3ClientDomain32.h"
namespace d32::terrain::j3 {
class ExactReceiptInbox final {
    const wire::Profile profile_;
    const wire::transport::Profile transport_;
    const wire::TraversalReceipt traversal_;
    const std::shared_ptr<const ObjectAdmission> objects_;
    uint64_t frame_=0;
    wire::Bytes bytes_;
public:
    explicit ExactReceiptInbox(wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy,
        wire::transport::Profile tp=wire::transport::Profile::Legacy,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
        std::shared_ptr<const ObjectAdmission> objects={}):profile_(selected),transport_(tp),traversal_(traversal),
        objects_(objects?std::make_shared<const ObjectAdmission>(*objects):nullptr){
        if(!wire::compatibleProfile(selected,peer)||!wire::transport::valid(tp)||!wire::validTraversalReceipt(traversal)||
            (tp==wire::transport::Profile::Scaled&&selected!=wire::Profile::Legacy)||
            bool(objects_)!=(traversal==wire::TraversalReceipt::Version2Owners)||
            (objects_&&(!objects_->valid()||selected!=wire::Profile::Legacy||tp!=wire::transport::Profile::Scaled)))throw std::invalid_argument("receipt inbox profile");
    }
    // The UE caller must be the game-thread NP predicted/authority comparison.
    // Copy only an exact match, one bounded packet, monotonic latest observation.
    bool offer(uint64_t frame,std::span<const uint8_t> predicted,std::span<const uint8_t> authority){
        if(!frame||frame<=frame_||predicted.size()!=authority.size()||
           predicted.size()<wire::HeaderBytes||predicted.size()>wire::profileCap(profile_,transport_,traversal_)||
           !std::equal(predicted.begin(),predicted.end(),authority.begin()))return false;
        try{
            // Legacy inbox also refuses an attached packet; exact legacy frame
            // comparison is unchanged, and actual local domain rechecks it.
            auto p=wire::detail::parseEnvelope(authority,profile_,transport_,traversal_);
            if(!p||((profile_==wire::Profile::Attached||transport_==wire::transport::Profile::Scaled)&&p->topology.seed.frame!=frame)||
               (objects_&&!objects_->matchesOwners(p->topology)))return false;
            wire::Bytes next(authority.begin(),authority.end());bytes_.swap(next);frame_=frame;return true;}
        catch(...){return false;}
    }
    std::optional<wire::Bytes> takeThrough(uint64_t frame){
        if(bytes_.empty()||frame_>frame)return {};
        auto result=std::move(bytes_);bytes_.clear();return result;
    }
};
} // namespace d32::terrain::j3
