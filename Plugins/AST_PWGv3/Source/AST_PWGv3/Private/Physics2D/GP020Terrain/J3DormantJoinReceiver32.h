// Private DEC-015 dormant transfer receive seam. No native RPC, wire,
// worker launch, renderer or physics owner. Existing assembler/cutover/codec
// are reused. The caller must independently obtain the versioned actor/world
// witness and the exact trusted owner offer, not derive either from parts.
// Decode runs synchronously only in the portable fixture; native adapter
// must dispatch immutable work using its already reviewed worker boundary.
#pragma once
#include "J3VersionedAdmission32.h"
#include "J3RepairPacking32.h"
#include "J3TransferWindow32.h"
#include "WorldField/J3FieldWireA.h"
namespace d32::terrain::j3 {
template<class Handle> class DormantJoinReceiver final{
    using Clock=std::chrono::steady_clock;
    using Witness=ClientAdmissionWitness<Handle>;
    using Codec=f::a2::J3FieldCodec;
    const RejoinAdmissionGate<Handle> gate_;
    const f::a2::j3wire::Identity identity_;
    const TransferId channel_;
    FieldAssembler assembler_;
    CutoverReceipt cutover_;
    TransferRecovery recovery_;
    std::optional<TransferId> offer_;
    std::optional<std::vector<uint8_t>> complete_;
    bool handedOff_=false,closed_=false,failed_=false;
    bool observed(const RejoinWorld& world,const Witness& witness){
        if(closed_)return false;
        if(!gate_.observed(world,witness)){close();return false;}
        return true;
    }
    void discard()noexcept{assembler_.discard();cutover_.discard();complete_.reset();}
    void fail()noexcept{discard();failed_=true;}
public:
    struct PreparedSnapshot{
        TransferId id;
        typename Codec::Lease verified;
        wire::Bytes receipt;
    };
    DormantJoinReceiver(const RejoinAdmissionGate<Handle>& gate,f::a2::j3wire::Identity identity,TransferId channel):
        gate_(gate),identity_(std::move(identity)),channel_(channel),assembler_(channel),cutover_(channel){
        if(!gate_.channel(channel_)||channel_.serial!=1||!identity_.valid()||
           identity_.config.world!=channel_.world||identity_.fieldEpoch!=channel_.fieldEpoch||identity_.domainEpoch!=channel_.domainEpoch)
            throw std::invalid_argument("J3 dormant receiver identity");
    }
    DormantJoinReceiver(const DormantJoinReceiver&)=delete;
    DormantJoinReceiver& operator=(const DormantJoinReceiver&)=delete;
    DormantJoinReceiver(DormantJoinReceiver&&)=delete;
    DormantJoinReceiver& operator=(DormantJoinReceiver&&)=delete;
    void close()noexcept{closed_=true;discard();offer_.reset();recovery_.close();}
    bool announce(RejoinProfile incoming,const TransferId& exactOffer,const RejoinWorld& world,const Witness& witness,
                  Clock::time_point now=Clock::now()){
        if(!observed(world,witness)||handedOff_||incoming!=gate_.admission().profile||!gate_.channel(exactOffer)||
           !sameChannel(channel_,exactOffer)||exactOffer.transaction!=channel_.transaction)return false;
        if(recovery_.expired(now)){close();return false;}
        if(offer_&&*offer_==exactOffer&&!failed_)return true;
        if(recovery_.classify(exactOffer.serial)!=TransferRecovery::Admit::New||!recovery_.start(exactOffer.serial))return false;
        discard();offer_=exactOffer;failed_=false;return true;
    }
    PartStatus part(RejoinProfile incoming,const PartHeader& header,std::span<const uint8_t> bytes,
                    std::span<const uint8_t> receipt,const RejoinWorld& world,const Witness& witness,const Roster& roster,
                    Clock::time_point now=Clock::now()){
        if(!observed(world,witness)||handedOff_||!offer_)return PartStatus::Rejected;
        if(recovery_.expired(now)){close();return PartStatus::Expired;}
        if(recovery_.classify(header.id.serial)==TransferRecovery::Admit::Stale)return PartStatus::Stale;
        if(failed_||complete_||recovery_.waiting())return PartStatus::Busy;
        if(!gate_.part(incoming,*offer_,header,bytes.size(),receipt.size(),world,witness))return PartStatus::Rejected;
        if(header.index==0){
            auto p=wire::decode(receipt);
            if(!p||!gate_.receipt(*offer_,*p,roster)){fail();return PartStatus::Conflict;}
        }
        if(!cutover_.part(header,receipt,roster)){fail();return PartStatus::Conflict;}
        const auto status=assembler_.accept(header,bytes,now);
        if(status==PartStatus::Conflict||status==PartStatus::Expired){fail();return status;}
        if(status==PartStatus::Complete){
            auto payload=assembler_.take();
            if(!payload){fail();return PartStatus::Rejected;}
            complete_=std::move(payload);
        }
        return status;
    }
    bool expire(const RejoinWorld& world,const Witness& witness,Clock::time_point now=Clock::now()){
        if(!observed(world,witness))return true;
        if(recovery_.expired(now)){close();return true;}
        if(assembler_.expire(now)){fail();return true;}
        return false;
    }
    // Explicit recovery only after actual assembly/decode failure. No silent
    // serial replacement or second worker/receiver. Absolute server admission
    // budget remains separately enforced by NativeJoinOwner.
    bool retry(const RejoinWorld& world,const Witness& witness,Clock::time_point now=Clock::now()){
        if(!observed(world,witness)||handedOff_||!failed_||!offer_||!recovery_.request(now))return false;
        discard();return true;
    }
    std::optional<PreparedSnapshot> takeVerified(const RejoinWorld& world,const Witness& witness,const Roster& roster){
        if(!observed(world,witness)||handedOff_||failed_||!offer_||!complete_)return {};
        try{
            auto payload=unpackRepairField(std::move(*complete_),offer_->transaction>1);
            complete_.reset();
            const auto preparation=cutover_.forTransfer(*offer_);
            auto packet=wire::decode(preparation);
            if(!payload||!packet||!gate_.receipt(*offer_,*packet,roster)){fail();return {};}
            auto decoded=Codec::decode(*payload,identity_,{},true);
            if(decoded.status!=f::a2::j3wire::Status::Ok||!decoded.value||!decoded.value->bound()||
               decoded.value->kind()!=f::a2::j3wire::Kind::Snapshot||
               decoded.value->bound()->id.content.nextTx!=offer_->transaction){fail();return {};}
            PreparedSnapshot result{*offer_,std::move(decoded.value),wire::Bytes(preparation.begin(),preparation.end())};
            handedOff_=true;discard();return result;
        }catch(...){fail();return {};}
    }
};
}
