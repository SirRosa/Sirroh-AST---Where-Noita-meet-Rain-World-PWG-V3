// Owner-specific dormant join transfer. Uses existing canonical codec,
// receipt, repair packing and bounded pacing; no second wire, physics
// authority or clock. Portable owner integration only, UE login stays shut.
#pragma once
#include "J3AdmissionProjection32.h"
#include "J3CutoverReceipt32.h"
#include "J3RepairPacking32.h"
#include "J3TransferWindow32.h"
#include "WorldField/J3FieldWireA.h"
namespace d32::terrain::j3 {
enum class JoinPartSend {Sent,Waiting,Rejected};
class JoinTransfer final {
    using Clock=std::chrono::steady_clock;
    TransferId id_{};
    std::vector<uint8_t> payload_,receipt_;
    pwg::j1::Digest digest_{};
    uint16_t count_=0;
    TransferWindow window_;
    std::optional<Clock::time_point> firstSent_;
    bool expired_=false;
    bool sendingAllowed(Clock::time_point now)noexcept{
        if(expired_)return false;
        if(!firstSent_)return true;
        if(now<*firstSent_)return false;
        if(!window_.complete()&&now-*firstSent_>=std::chrono::seconds(10)){expired_=true;return false;}
        return true;
    }
public:
    static std::optional<JoinTransfer> prepare(const j::BoundLease& bound,const wire::Packet& packet,
                                               const AdmissionProjection& projection,uint64_t serial){
        try{
            if(!projection.valid()||projection.remoteStage!=ActorAdmissionStage::Dormant||!serial||serial>ProjectionKeyMax||
               !bound||!bound->source||!npSeedFits(packet.seed,1))return {};
            const auto& id=bound->id.content;
            auto closure=GeometryClosure::deriveVerified(bound);
            if(!closure||!closure->matches(packet)||!id.request.world||id.request.world>ProjectionIdMax||
               !id.request.fieldEpoch||id.request.fieldEpoch>ProjectionIdMax||id.request.domainEpoch!=uint64_t(projection.domainEpoch)||
               !id.nextTx||id.nextTx>ProjectionKeyMax||packet.seed.ownPlayer!=uint64_t(projection.remote.player))return {};
            // The input packet is the exact currentPair receipt from the
            // membership owner; independently check projected IDs and keys.
            if(packet.seed.members.size()!=2)return {};
            for(const auto& member:{projection.host,projection.remote}){
                const auto it=std::find_if(packet.seed.members.begin(),packet.seed.members.end(),[&](const auto& m){
                    return m.player==uint64_t(member.player)&&m.generation==uint64_t(member.generation)&&
                        m.capsule==Key{uint64_t(projection.domainEpoch),uint64_t(member.capsule)}&&!m.rig;});
                if(it==packet.seed.members.end())return {};
            }
            auto raw=pwg::field::a2::J3FieldCodec::encode(bound,pwg::field::a2::j3wire::Kind::Snapshot);
            auto bytes=wire::encode(packet);
            if(!raw||raw->empty()||raw->size()>FieldMax||!bytes||bytes->size()<wire::HeaderBytes||bytes->size()>CutoverReceiptMax)return {};
            auto packed=packRepairField(*raw,id.nextTx>1); // existing accepted repair rule, not tx1 optimization
            if(!packed||packed->empty()||packed->size()>FieldMax)return {};
            JoinTransfer out;
            out.id_={id.request.world,id.request.fieldEpoch,id.request.domainEpoch,uint64_t(projection.remote.player),
                uint64_t(projection.remote.generation),serial,id.nextTx};
            out.payload_=std::move(*packed);out.receipt_=std::move(*bytes);
            out.digest_=payloadHash(out.payload_);out.count_=uint16_t((out.payload_.size()+PartMax-1)/PartMax);
            if(!out.window_.begin(serial,out.count_))return {};
            return out;
        }catch(...){return {};}
    }
    const TransferId& id()const noexcept{return id_;}
    bool complete()const noexcept{return window_.complete();}
    // Trusted synchronous emit copies both views before returning; no
    // reentrant owner calls. Failed emission consumes no credit.
    template<class Emit> JoinPartSend sendNext(Emit&& emit,Clock::time_point now){
        if(!sendingAllowed(now))return JoinPartSend::Rejected;
        auto staged=window_;
        auto index=staged.next();if(!index)return JoinPartSend::Waiting;
        const PartHeader h{id_,uint32_t(payload_.size()),*index,count_,digest_};
        auto part=std::span<const uint8_t>(payload_).subspan(size_t(*index)*PartMax,
                std::min(PartMax,payload_.size()-size_t(*index)*PartMax));
        auto receipt=*index?std::span<const uint8_t>{}:std::span<const uint8_t>(receipt_);
        // A failed synchronous emit cannot advance the window or start
        // the receiver's conservative 10-second assembly deadline.
        try{if(!partValid(h,part.size())||!emit(h,part,receipt))return JoinPartSend::Rejected;}
        catch(...){return JoinPartSend::Rejected;}
        if(!firstSent_)firstSent_=now;
        window_=staged;return JoinPartSend::Sent;
    }
    AckProgress ack(uint64_t serial,uint16_t index,Clock::time_point now)noexcept{
        if(serial!=id_.serial||!firstSent_||!sendingAllowed(now))return AckProgress::Invalid;
        return window_.ack(serial,index);
    }
};
}
