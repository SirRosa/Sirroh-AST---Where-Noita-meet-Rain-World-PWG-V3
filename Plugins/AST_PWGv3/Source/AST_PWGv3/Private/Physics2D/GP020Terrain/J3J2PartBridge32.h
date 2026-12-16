// J2-only paced logical part adapter; uses the existing M3/J3 fragment
// assembler and B Sender/Receiver. No separate field store or owner.
#pragma once
#include "J3J2ControlWire32.h"
#include "WorldField/J3InitialPacing32.h"
namespace d32::terrain::j3::gp050join::paced {
namespace Pace=pwg::j3pace;
inline constexpr uint32_t Magic=0x5054324au; // J2TP
inline constexpr uint8_t Version=1;
inline constexpr size_t HeaderBytes=81;
static_assert(HeaderBytes==Pace::LogicalHeader);
inline size_t partLength(const PartHeader& h)noexcept{
    if(!h.total||size_t(h.index)*PartMax>=h.total)return 0;
    return std::min(PartMax,size_t(h.total)-size_t(h.index)*PartMax);
}
inline bool valid(const Pin& p,const PartHeader& h)noexcept{
    const auto& id=h.id;
    return p.valid()&&control::serialValid(p,id.serial)&&id==p.id(id.serial-p.firstWireSerial,id.transaction)&&
        id.world<=INT32_MAX&&id.domainEpoch<=INT32_MAX&&id.fieldEpoch<=INT32_MAX&&
        id.player<=INT32_MAX&&id.pawnGeneration<=INT32_MAX&&id.transaction<=F::MaxTransactions&&
        partValid(h,partLength(h),Profile);
}
inline Pace::Key key(const PartHeader& h)noexcept{
    const auto& id=h.id;
    return {int32_t(id.world),int32_t(id.domainEpoch),int32_t(id.player),int32_t(id.pawnGeneration),
        int32_t(h.total),int64_t(id.serial),int64_t(id.transaction),h.index,h.count,h.digest,Profile};
}
inline std::optional<Bytes> logical(const Pin& p,const PartHeader& h,std::span<const uint8_t> payload){
    try{
        if(!valid(p,h)||!partValid(h,payload.size(),Profile))return {};
        W::Writer w;w.u(Magic,4);w.u(Version,1);
        for(auto n:{h.id.world,h.id.domainEpoch,h.id.fieldEpoch,h.id.player,h.id.pawnGeneration})w.u(n,4);
        w.u(h.id.serial,8);w.u(h.id.transaction,8);w.u(h.total,4);w.u(h.index,2);w.u(h.count,2);w.digest(h.digest);
        if(w.bytes.size()!=HeaderBytes)return {};
        w.bytes.insert(w.bytes.end(),payload.begin(),payload.end());return std::move(w.bytes);
    }catch(...){return {};}
}
inline std::optional<std::span<const uint8_t>> payload(const Pin& p,const PartHeader& h,std::span<const uint8_t> wire)noexcept{
    if(!valid(p,h)||wire.size()!=HeaderBytes+partLength(h))return {};
    W::Reader r{wire};
    if(r.u(4)!=Magic||r.u(1)!=Version)return {};
    for(auto n:{h.id.world,h.id.domainEpoch,h.id.fieldEpoch,h.id.player,h.id.pawnGeneration})if(r.u(4)!=n)return {};
    if(r.u(8)!=h.id.serial||r.u(8)!=h.id.transaction||r.u(4)!=h.total||
       r.u(2)!=h.index||r.u(2)!=h.count||r.digest()!=h.digest||!r.ok||r.pos!=HeaderBytes)return {};
    return wire.subspan(r.pos);
}
// Actual owner channel and exact transfer scope are supplied independently
// to each callback. No stale fragment can allocate, advance or ACK a successor.
// No worker/renderer is owned here; Receiver remains sole B detached stage.
class Ingress final{
    const Pin pin_;
    Receiver& receiver_;
    Pace::Assembly assembly_;
    std::optional<PartHeader> current_;
    std::optional<PartHeader> completed_;
public:
    Ingress(Pin pin,Receiver& receiver):pin_(std::move(pin)),receiver_(receiver){
        if(!pin_.valid()||!receiver_.ownsPin(pin_))throw std::invalid_argument("J2 fragment ingress pin");
    }
    Ingress(const Ingress&)=delete;Ingress& operator=(const Ingress&)=delete;
    size_t bufferCapacity()const noexcept{return assembly_.bufferCapacity();}
    bool active()const noexcept{return current_.has_value();}
    // Owner control callback must use this instead of announcing a barrier
    // while the first fragment of a not-yet-complete tail is outstanding.
    bool expectBarrier(const Barrier& b,Clock::time_point now=Clock::now()){
        return !active()&&receiver_.expectBarrier(b,now);
    }
    std::optional<Ready> ready()const{return active()?std::nullopt:receiver_.ready(pin_);}
    struct Outcome{Result result=Result::Rejected;std::optional<control::PartAck> ack;};
    template<class Observed,class Verify> Outcome push(const Observed& observed,const C::TransferScope& scope,
        const PartHeader& h,int32_t offset,std::span<const uint8_t> bytes,Verify&& verify,Clock::time_point now=Clock::now()){
        if(!pin_.observes(observed)||scope!=pin_.scope)return {Result::Stale,{}};
        if(!valid(pin_,h)||bytes.size()>size_t(Pace::Slice)||
           !Pace::shape(int32_t(HeaderBytes+partLength(h)),offset,int32_t(bytes.size()),Profile))return {};
        // Late callbacks never replace a newer partial part. Exact duplicate
        // full parts are handled by B; a replay of a fragment does not ACK.
        if(completed_&&(h.id.serial<completed_->id.serial||
           (h.id.serial==completed_->id.serial&&h.index<=completed_->index)))return {Result::Stale,{}};
        if(current_&&*current_!=h)return {};
        if(!current_&&(offset||(!completed_?h.index!=0:
           h.id.serial==completed_->id.serial?h.index!=uint16_t(completed_->index+1):
           h.index!=0||completed_->index+1!=completed_->count)))return {};
        if(!receiver_.poll(pin_,now)){discard();return {Result::Abort,{}};}
        if(!receiver_.admitsPart(pin_,h,now))return {};
        try{
            const auto st=assembly_.push(key(h),int32_t(HeaderBytes+partLength(h)),offset,bytes);
            if(st==Pace::Status::Reject)return {};
            if(st==Pace::Status::Duplicate)return {Result::Duplicate,{}};
            current_=h;
            if(!receiver_.noteFragment(pin_,h,now)){receiver_.abort(pin_);discard();return {Result::Abort,{}};}
            if(st==Pace::Status::Pending)return {Result::Pending,{}};
            auto full=assembly_.take();current_.reset();
            auto body=full?payload(pin_,h,*full):std::nullopt;
            if(!body){receiver_.abort(pin_);discard();return {Result::Abort,{}};}
            auto r=receiver_.part(pin_,h,*body,std::forward<Verify>(verify),now);
            if(r==Result::Pending||r==Result::Accepted||r==Result::Duplicate){
                completed_=h;return {r,control::PartAck{h.id.serial,h.index}};
            }
            if(r==Result::Abort)discard();
            return {r,{}};
        }catch(...){receiver_.abort(pin_);discard();return {Result::Abort,{}};}
    }
    void discard()noexcept{assembly_=Pace::Assembly{};current_.reset();completed_.reset();}
};
}
