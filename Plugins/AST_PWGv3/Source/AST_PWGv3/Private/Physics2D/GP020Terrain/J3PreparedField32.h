// Field-only transfer on an independently authenticated reservation.
#pragma once
#include "J3TransferWindow32.h"
#include "J3RepairPacking32.h"
#include "WorldField/J3FieldWireA.h"
namespace d32::terrain::j3 {
struct PreparedFieldPin {
    TransferId id;
    uint64_t capsule=0,revision=0;
    pwg::j1::ActivationId activation;
    bool valid()const noexcept{
        const auto& c=activation.content;
        return id.valid()&&id.transaction==1&&c.nextTx==1&&!c.baseTx&&
            id.world==c.request.world&&id.fieldEpoch==c.request.fieldEpoch&&id.domainEpoch==c.request.domainEpoch&&
            capsule&&revision&&activation.activationTick&&activation.completedDomainTick==activation.activationTick-1;
    }
    bool operator==(const PreparedFieldPin&)const=default;
};
class PreparedFieldSender final {
    using Clock=std::chrono::steady_clock;
    PreparedFieldPin pin_;
    std::vector<uint8_t> bytes_;
    pwg::j1::Digest digest_{};
    TransferWindow window_;
    Clock::time_point deadline_;
    uint16_t count_=0;
public:
    static std::optional<PreparedFieldSender> start(const PreparedFieldPin& pin,std::span<const uint8_t> canonical,
            Clock::time_point expiry,Clock::time_point now=Clock::now()){
        if(!pin.valid()||expiry<=now||expiry-now>std::chrono::seconds(30))return {};
        auto packed=packRepairField(canonical,true);
        if(!packed||packed->empty()||packed->size()>FieldMax)return {};
        PreparedFieldSender out;out.pin_=pin;out.bytes_=std::move(*packed);out.digest_=payloadHash(out.bytes_);
        out.deadline_=std::min(expiry,now+std::chrono::seconds(10));
        out.count_=uint16_t((out.bytes_.size()+PartMax-1)/PartMax);
        if(!out.window_.begin(pin.id.serial,out.count_))return {};
        return out;
    }
    bool expired(Clock::time_point now=Clock::now())const noexcept{return now>=deadline_;}
    bool complete()const noexcept{return window_.complete();}
    const PreparedFieldPin& pin()const noexcept{return pin_;}
    template<class Emit> bool pump(Emit&& emit,Clock::time_point now=Clock::now()){
        if(expired(now))return false;
        for(uint16_t n=0;n<FieldWindow;++n){
            auto i=window_.peek();if(!i)return true;
            PartHeader h{pin_.id,uint32_t(bytes_.size()),*i,count_,digest_};
            auto part=std::span<const uint8_t>(bytes_).subspan(size_t(*i)*PartMax,std::min(PartMax,bytes_.size()-size_t(*i)*PartMax));
            if(!partValid(h,part.size())||!emit(h,part))return false;
            window_.next(); // Commit pacing credit only after synchronous emission succeeds.
        }
        return true;
    }
    AckProgress ack(uint64_t serial,uint16_t index,Clock::time_point now=Clock::now())noexcept{
        return expired(now)||serial!=pin_.id.serial?AckProgress::Invalid:window_.ack(serial,index);
    }
};
// No replica, solver or scene owned here. Retain the same verified lease for
// the existing CP17 ReplicaDomain::prepareAttachedField. No fake Cutover.
class PreparedFieldReceiver final {
    using Clock=std::chrono::steady_clock;
    using Codec=pwg::field::a2::J3FieldCodec;
    const PreparedFieldPin pin_;
    const pwg::field::a2::j3wire::Identity identity_;
    const Clock::time_point deadline_;
    FieldAssembler assembler_;
    Codec::Lease verified_;
    bool failed_=false;
public:
    PreparedFieldReceiver(PreparedFieldPin pin,pwg::field::a2::j3wire::Identity identity,Clock::time_point expiry):
        pin_(std::move(pin)),identity_(std::move(identity)),deadline_(expiry),assembler_(pin_.id){
        const auto now=Clock::now();
        if(!pin_.valid()||!identity_.valid()||deadline_<=now||deadline_-now>std::chrono::seconds(30)||
           identity_.config.world!=pin_.id.world||identity_.fieldEpoch!=pin_.id.fieldEpoch||
           identity_.domainEpoch!=pin_.id.domainEpoch||identity_.origin!=pin_.activation.content.origin)
            throw std::invalid_argument("J3 prepared field pin");
    }
    const PreparedFieldPin& pin()const noexcept{return pin_;}
    Clock::time_point deadline()const noexcept{return deadline_;}
    Codec::Lease verified()const noexcept{return !failed_&&Clock::now()<deadline_?verified_:Codec::Lease{};}
    PartStatus accept(const PartHeader& h,uint64_t capsule,uint64_t revision,std::span<const uint8_t> bytes,
                      Clock::time_point now=Clock::now()){
        if(failed_||now>=deadline_||verified_||h.id!=pin_.id||capsule!=pin_.capsule||revision!=pin_.revision)return PartStatus::Rejected;
        auto s=assembler_.accept(h,bytes,now);
        if(s==PartStatus::Conflict||s==PartStatus::Expired){failed_=true;return s;}
        if(s!=PartStatus::Complete)return s;
        auto raw=assembler_.take();
        if(raw)raw=unpackRepairField(std::move(*raw),true);
        if(!raw){failed_=true;return PartStatus::Conflict;}
        // Immutable canonical codec; bounded by FieldMax. No UObject or solver.
        auto d=Codec::decode(*raw,identity_,{},true);
        if(Clock::now()>=deadline_||d.status!=pwg::field::a2::j3wire::Status::Ok||!d.value||
           d.value->kind()!=pwg::field::a2::j3wire::Kind::Snapshot||!d.value->bound()||
           !(d.value->bound()->id==pin_.activation)){failed_=true;return PartStatus::Conflict;}
        verified_=std::move(d.value);return PartStatus::Complete;
    }
};
}
