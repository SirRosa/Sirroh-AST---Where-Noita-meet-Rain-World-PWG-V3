// Private DEC-015 dormant transfer receive seam. No native RPC, wire,
// worker launch, renderer or physics owner. Existing assembler/cutover/codec
// are reused. The caller must independently obtain the versioned actor/world
// witness and the exact trusted owner offer, not derive either from parts.
// DecodeJob owns immutable input and can run on a worker without touching
// the game-thread receiver. Only exact completion can publish a verified
// handoff on the owner thread; a late result cannot revive a closed receiver.
#pragma once
#include "J3VersionedAdmission32.h"
#include "J3JoinTransfer32.h"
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
    const wire::Profile profile_;
    const std::optional<AttachedJoinSnapshot> attached_;
    FieldAssembler assembler_;
    CutoverReceipt cutover_;
    TransferRecovery recovery_;
    std::optional<TransferId> offer_;
    std::optional<std::vector<uint8_t>> complete_;
    struct DecodeTicket final{};
    std::shared_ptr<const DecodeTicket> ticket_;
    Clock::time_point decodeDeadline_{};
    bool handedOff_=false,closed_=false,failed_=false;
    bool observed(const RejoinWorld& world,const Witness& witness){
        if(closed_)return false;
        if(!gate_.observed(world,witness)){close();return false;}
        return true;
    }
    void discard()noexcept{assembler_.discard();cutover_.discard();complete_.reset();ticket_.reset();}
    void fail()noexcept{discard();failed_=true;}
    bool receiptMatches(const TransferId& id,const wire::Packet& packet,const Roster& roster)const{
        return gate_.receipt(id,packet,roster,attached_?&attached_->assembly():nullptr)&&
            (!attached_||attached_->matchesPacket(id,packet,roster));
    }
public:
    struct PreparedSnapshot{
        TransferId id;
        typename Codec::Lease verified;
        wire::Bytes receipt;
        std::optional<AttachedJoinSnapshot> attached; // explicit handoff profile; never Legacy fallback
    };
    class DecodeJob;
    class DecodeResult final{
        friend class DormantJoinReceiver;
        friend class DecodeJob;
        std::shared_ptr<const DecodeTicket> ticket_;
        typename Codec::Decoded decoded_;
        DecodeResult(std::shared_ptr<const DecodeTicket> ticket,typename Codec::Decoded decoded):
            ticket_(std::move(ticket)),decoded_(std::move(decoded)){}
    public:
        DecodeResult(DecodeResult&&)=default;
        DecodeResult& operator=(DecodeResult&&)=default;
        DecodeResult(const DecodeResult&)=delete;
        DecodeResult& operator=(const DecodeResult&)=delete;
    };
    class DecodeJob final{
        friend class DormantJoinReceiver;
        std::shared_ptr<const DecodeTicket> ticket_;
        f::a2::j3wire::Identity identity_;
        TransferId id_;
        std::vector<uint8_t> payload_;
        bool attached_;
        DecodeJob(std::shared_ptr<const DecodeTicket> ticket,f::a2::j3wire::Identity identity,TransferId id,
                  std::vector<uint8_t> payload,bool attached):
            ticket_(std::move(ticket)),identity_(std::move(identity)),id_(id),payload_(std::move(payload)),attached_(attached){}
    public:
        DecodeJob(DecodeJob&&)=default;
        DecodeJob& operator=(DecodeJob&&)=default;
        DecodeJob(const DecodeJob&)=delete;
        DecodeJob& operator=(const DecodeJob&)=delete;
        DecodeResult run()&&{
            typename Codec::Decoded result;
            auto ticket=std::move(ticket_);
            try{
                if(ticket){
                    auto payload=unpackRepairField(std::move(payload_),fieldPackingAllowed(true,id_.transaction,attached_));
                    if(payload)result=Codec::decode(*payload,identity_,{},true);
                }
            }catch(...){result={};}
            return DecodeResult(std::move(ticket),std::move(result));
        }
    };
    DormantJoinReceiver(const RejoinAdmissionGate<Handle>& gate,f::a2::j3wire::Identity identity,TransferId channel,
                        wire::Profile selected=wire::Profile::Legacy,std::optional<AttachedJoinSnapshot> attached={}):
        gate_(gate),identity_(std::move(identity)),channel_(channel),profile_(selected),attached_(std::move(attached)),
        assembler_(channel),cutover_(channel,attached_?std::make_shared<const AttachedAdmission>(attached_->assembly()):nullptr,selected,selected){
        if(!wire::compatibleProfile(selected,selected)||bool(attached_)!=(selected==wire::Profile::Attached)||
           (attached_&&(!attached_->matchesOffer(channel_,gate_.admission().member)||
                        attached_->activation().content.origin!=identity_.origin))||
           !gate_.channel(channel_)||channel_.serial!=1||!identity_.valid()||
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
           !sameChannel(channel_,exactOffer)||exactOffer.transaction!=channel_.transaction||
           (attached_&&!attached_->matchesOffer(exactOffer,gate_.admission().member)))return false;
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
        if(failed_||complete_||ticket_||recovery_.waiting())return PartStatus::Busy;
        if(!gate_.part(incoming,*offer_,header,bytes.size(),receipt.size(),world,witness))return PartStatus::Rejected;
        if(header.index==0){
            auto p=wire::decode(receipt,profile_);
            if(!p||!receiptMatches(*offer_,*p,roster)){fail();return PartStatus::Conflict;}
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
        if(recovery_.expired(now)||(ticket_&&now>=decodeDeadline_)){close();return true;}
        if(assembler_.expire(now)){fail();return true;}
        return false;
    }
    // Explicit recovery only after actual assembly/decode failure. No silent
    // serial replacement or second worker/receiver. Absolute server admission
    // budget remains separately enforced by NativeJoinOwner.
    bool retry(const RejoinWorld& world,const Witness& witness,Clock::time_point now=Clock::now()){
        if(attached_||!observed(world,witness)||handedOff_||ticket_||!failed_||!offer_||!recovery_.request(now))return false;
        discard();return true;
    }
    std::optional<DecodeJob> takeDecode(const RejoinWorld& world,const Witness& witness,const Roster& roster,
                                        Clock::time_point now=Clock::now()){
        if(!observed(world,witness)||handedOff_||failed_||!offer_||!complete_||ticket_)return {};
        try{
            const auto preparation=cutover_.forTransfer(*offer_);
            auto packet=wire::decode(preparation,profile_);
            if(!packet||!receiptMatches(*offer_,*packet,roster)){fail();return {};}
            auto ticket=std::make_shared<const DecodeTicket>();
            DecodeJob job(ticket,identity_,*offer_,std::move(*complete_),bool(attached_));
            complete_.reset();ticket_=std::move(ticket);
            decodeDeadline_=now+std::chrono::seconds(10);
            return std::optional<DecodeJob>(std::move(job));
        }catch(...){fail();return {};}
    }
    // Owner-thread only, after the actual worker has completed. A late or
    // different receiver's result may never install. If a dispatch fails,
    // the adapter must close this receiver, not start a parallel job.
    std::optional<PreparedSnapshot> finishDecode(DecodeResult&& result,const RejoinWorld& world,
            const Witness& witness,const Roster& roster,Clock::time_point now=Clock::now()){
        if(!observed(world,witness)||handedOff_||failed_||!offer_||!ticket_)return {};
        if(now>=decodeDeadline_){close();return {};}
        if(result.ticket_!=ticket_)return {};
        ticket_.reset();result.ticket_.reset();
        try{
            auto decoded=std::move(result.decoded_);
            const auto preparation=cutover_.forTransfer(*offer_);
            auto packet=wire::decode(preparation,profile_);
            if(!packet||!receiptMatches(*offer_,*packet,roster)||
               decoded.status!=f::a2::j3wire::Status::Ok||!decoded.value||!decoded.value->bound()||
               decoded.value->kind()!=f::a2::j3wire::Kind::Snapshot||
               decoded.value->bound()->id.content.nextTx!=offer_->transaction||
               (attached_&&!attached_->read(*offer_,decoded.value,preparation))){fail();return {};}
            PreparedSnapshot prepared{*offer_,std::move(decoded.value),wire::Bytes(preparation.begin(),preparation.end()),attached_};
            handedOff_=true;discard();return prepared;
        }catch(...){fail();return {};}
    }
};
}
