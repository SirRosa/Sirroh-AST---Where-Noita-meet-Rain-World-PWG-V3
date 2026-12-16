// D-owned bounded field payload framing. Used only on authenticated
// owner-specific channels. SHA256 detects mixed/corrupt parts, not authenticity.
#pragma once
#include "JointContentDigest32.h"
#include <chrono>
#include "WorldField/J3TransportLimits.h"
#include <span>
namespace d32::terrain::j3 {
namespace transport=pwg::j3transport;
inline constexpr size_t FieldMax=1024*1024,PartMax=16*1024,PartsMax=64;
struct TransferId{
    uint64_t world=0,fieldEpoch=0,domainEpoch=0,player=0,pawnGeneration=0,serial=0,transaction=0;
    bool operator==(const TransferId&)const=default;
    bool valid()const noexcept{return world&&fieldEpoch&&domainEpoch&&player&&pawnGeneration&&serial&&transaction;}
};
inline bool sameChannel(const TransferId& a,const TransferId& b){
    return a.world==b.world&&a.fieldEpoch==b.fieldEpoch&&a.domainEpoch==b.domainEpoch&&
           a.player==b.player&&a.pawnGeneration==b.pawnGeneration;
}
struct PartHeader{
    TransferId id;
    uint32_t total=0;
    uint16_t index=0,count=0;
    pwg::j1::Digest digest{};
    transport::Profile profile=transport::Profile::Legacy;
    bool operator==(const PartHeader&)const=default;
};
inline pwg::j1::Digest payloadHash(std::span<const uint8_t> b)noexcept{
    pwg::field::a2::j1prep::Sha256 h;for(auto v:b)h.byte(v);return h.finish();
}
inline bool partValid(const PartHeader& h,size_t n,transport::Profile profile=transport::Profile::Legacy){
    if(!transport::valid(profile)||h.profile!=profile||!h.id.valid()||!h.total||h.total>transport::field(profile)||!h.count||h.count>transport::parts(profile)||
       h.count!=(h.total+PartMax-1)/PartMax||h.index>=h.count||
       std::none_of(h.digest.begin(),h.digest.end(),[](auto b){return b!=0;}))return false;
    return n==std::min(PartMax,size_t(h.total)-size_t(h.index)*PartMax);
}
enum class PartStatus{Rejected,Stale,Conflict,Duplicate,Pending,Complete,Expired,Busy};
class FieldAssembler final {
    using Clock=std::chrono::steady_clock;
    const TransferId channel_;
    const transport::Profile profile_;
    struct Pending{PartHeader first;std::vector<uint8_t> bytes;std::array<bool,transport::parts(transport::Profile::Scaled)> present{};
        uint16_t received=0;Clock::time_point deadline,absolute;};
    std::optional<Pending> pending_;
    uint64_t high_=0,lastTx_=0;
public:
    explicit FieldAssembler(TransferId channel,transport::Profile profile=transport::Profile::Legacy):channel_(channel),profile_(profile){}
    // At most one allocation bounded by FieldMax. New serial cannot replace
    // incomplete serial silently; after timeout a new full snapshot is needed.
    PartStatus accept(const PartHeader& h,std::span<const uint8_t> bytes,Clock::time_point now=Clock::now()){
        if(!sameChannel(channel_,h.id)||!partValid(h,bytes.size(),profile_))return PartStatus::Rejected;
        // A retired or unrelated future serial cannot expire/erase the
        // current stage. The owner pump explicitly expires it.
        if(pending_&&h.id.serial<pending_->first.id.serial)return PartStatus::Stale;
        if(pending_&&h.id.serial>pending_->first.id.serial)return PartStatus::Busy;
        if(pending_&&(now>=pending_->deadline||now>=pending_->absolute)){pending_.reset();return PartStatus::Expired;}
        if(!pending_){
            if(h.id.serial<=high_||h.id.transaction<lastTx_)return PartStatus::Stale;
            try{Pending p;p.first=h;p.bytes.resize(h.total);p.deadline=now+std::chrono::seconds(transport::IdleSeconds);p.absolute=now+std::chrono::seconds(transport::lifetimeSeconds(profile_));
                pending_=std::move(p);high_=h.id.serial;}catch(...){return PartStatus::Rejected;}
        }
        auto& p=*pending_;
        if(h.id.serial<p.first.id.serial)return PartStatus::Stale;
        if(h.id.serial>p.first.id.serial)return PartStatus::Busy;
        if(h.id!=p.first.id||h.total!=p.first.total||h.count!=p.first.count||h.digest!=p.first.digest||h.profile!=p.first.profile){
            pending_.reset();return PartStatus::Conflict;
        }
        auto begin=p.bytes.begin()+size_t(h.index)*PartMax;
        if(p.present[h.index]){
            if(std::equal(bytes.begin(),bytes.end(),begin))return PartStatus::Duplicate;
            pending_.reset();return PartStatus::Conflict;
        }
        if(profile_==transport::Profile::Scaled)p.deadline=now+std::chrono::seconds(transport::IdleSeconds);
        std::copy(bytes.begin(),bytes.end(),begin);p.present[h.index]=true;++p.received;
        if(p.received!=h.count)return PartStatus::Pending;
        if(payloadHash(p.bytes)!=h.digest){pending_.reset();return PartStatus::Conflict;}
        return PartStatus::Complete;
    }
    std::optional<std::vector<uint8_t>> take(){
        if(!pending_||pending_->received!=pending_->first.count)return {};
        lastTx_=pending_->first.id.transaction;auto result=std::move(pending_->bytes);pending_.reset();return result;
    }
    // Called only after the outer authenticated contiguous fragment assembly
    // accepts a NEW byte range. Same immutable envelope and next missing part.
    // The full part still has to pass accept() and whole-field digest.
    bool fragmentProgress(const PartHeader& h,Clock::time_point now=Clock::now())noexcept{
        if(profile_!=transport::Profile::Scaled||!pending_)return false;
        auto& p=*pending_;
        if(now>=p.deadline||now>=p.absolute||h.id!=p.first.id||h.profile!=p.first.profile||
           h.total!=p.first.total||h.count!=p.first.count||h.digest!=p.first.digest||
           h.index>=h.count||h.index!=p.received||p.present[h.index])return false;
        p.deadline=now+std::chrono::seconds(transport::IdleSeconds);return true;
    }
    bool assembling()const noexcept{return pending_.has_value();}
    bool expire(Clock::time_point now=Clock::now()){
        if(pending_&&(now>=pending_->deadline||now>=pending_->absolute)){pending_.reset();return true;}return false;
    }
    size_t bufferCapacity()const noexcept{return pending_?pending_->bytes.capacity():0;}
    void discard()noexcept{pending_.reset();}
};
template<class Emit> bool emitField(const TransferId& id,std::span<const uint8_t> bytes,Emit&& emit,transport::Profile profile=transport::Profile::Legacy){
    if(!transport::valid(profile)||!id.valid()||bytes.empty()||bytes.size()>transport::field(profile))return false;
    PartHeader h{id,uint32_t(bytes.size()),0,uint16_t((bytes.size()+PartMax-1)/PartMax),payloadHash(bytes),profile};
    for(uint16_t i=0;i<h.count;++i){
        h.index=i;auto b=bytes.subspan(size_t(i)*PartMax,std::min(PartMax,bytes.size()-size_t(i)*PartMax));
        if(!emit(h,b))return false;
    }
    return true;
}
} // namespace d32::terrain::j3
