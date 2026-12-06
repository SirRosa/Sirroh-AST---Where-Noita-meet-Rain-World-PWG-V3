// Owner-specific dormant join transfer. Uses existing canonical codec,
// receipt, repair packing and bounded pacing; no second wire, physics
// authority or clock. Portable owner integration only, UE login stays shut.
#pragma once
#include "J3AdmissionProjection32.h"
#include "J3Membership32.h"
#include "J3CutoverReceipt32.h"
#include "J3RepairPacking32.h"
#include "J3TransferWindow32.h"
#include "WorldField/J3FieldWireA.h"
namespace d32::terrain::j3 {
// Separate trusted owner expectation, NOT decoded from the snapshot or a
// client's echo. Preserve the originally finalized assembly; the new roster
// cannot change its app keys. A future adapter must bind these pins to the
// independently observed owner channel before reading the transfer.
// Exact local installation evidence / server-side correlated ACK pin.
 // No peer may select any of these identity fields on the server.
struct AttachedInstallReceipt {
    TransferId transfer;
    Key capsule;
    uint64_t frame,revision;
    bool operator==(const AttachedInstallReceipt&)const=default;
};
class AttachedJoinSnapshot final {
    AttachedAdmission assembly_;
    j::ActivationId activation_;
    AdmissionProjection projection_;
    Roster roster_;
    TransferId id_;
    uint64_t frame_,revision_,high_;
    int64_t origin_;
    AttachedJoinSnapshot(const AttachedAdmission& a,const j::ActivationId& act,
            const AdmissionProjection& projection,const Roster& roster,const TransferId& id,
            uint64_t frame,uint64_t revision,uint64_t high,int64_t origin):
        assembly_(a),activation_(act),projection_(projection),roster_(roster),id_(id),
        frame_(frame),revision_(revision),high_(high),origin_(origin){}
    friend class JoinTransfer;
    std::optional<wire::Packet> readCutover(const TransferId& id,const j::BoundLease& bound,
                                             std::span<const uint8_t> receipt)const{
        try{
            if(id!=id_||!bound||!(bound->id==activation_)||
               receipt.size()<wire::HeaderBytes||receipt.size()>CutoverReceiptMax)return {};
            auto closure=GeometryClosure::deriveVerified(bound);
            auto packet=wire::decode(receipt,wire::Profile::Attached);
            if(!closure||!packet||!matchesPacket(id,*packet,roster_)||
               !assembly_.geometry(*packet,*closure))return {};
            return packet;
        }catch(...){return {};}
    }
public:
    // Only independent owner/native observations, never packet-derived pins.
    static std::optional<AttachedJoinSnapshot> pin(const AttachedAdmission& original,
            const j::BoundLease& bound,const AdmissionProjection& projection,const Roster& roster,
            const TransferId& id,uint64_t frame,uint64_t revision,uint64_t high,int64_t origin){
        if(!bound||!GeometryClosure::deriveVerified(bound))return {};
        return pinExpected(original,bound->id,projection,roster,id,frame,revision,high,origin);
    }
    // Client must obtain these expected pins independently of all snapshot
    // parts, from its trusted owner observation. No bound from decoded bytes.
    static std::optional<AttachedJoinSnapshot> pinExpected(const AttachedAdmission& original,
            const j::ActivationId& activation,const AdmissionProjection& projection,const Roster& roster,
            const TransferId& id,uint64_t frame,uint64_t revision,uint64_t high,int64_t origin){
        try{
            const auto actual=projectAdmission({roster[0].player,roster[0].generation,roster[0].capsule},
                {roster[1].player,roster[1].generation,roster[1].capsule},ActorAdmissionStage::Dormant);
            if(!actual||*actual!=projection||
               !id.valid()||id.serial!=1||id.transaction!=1||!frame||!revision||revision>ProjectionIdMax||
               !npFrameFits(origin,frame,1)||!activation.activationTick||activation.activationTick>frame||
               activation.completedDomainTick!=activation.activationTick-1||
               activation.nativeOutputFrame!=origin+int64_t(activation.activationTick)-1||
               high!=roster[1].capsule.id||high<=roster[0].capsule.id)return {};
            const auto& c=activation.content;
            if(c.baseTx||c.nextTx!=1||c.request.id||!c.job||c.geometryRevision!=1)return {};
            if(id.world!=c.request.world||id.fieldEpoch!=c.request.fieldEpoch||id.domainEpoch!=c.request.domainEpoch||
               id.domainEpoch!=uint64_t(projection.domainEpoch)||id.player!=roster[1].player||
               id.pawnGeneration!=roster[1].generation||c.nextTx!=id.transaction||
               original.world!=id.world||original.fieldEpoch!=id.fieldEpoch||original.domainEpoch!=id.domainEpoch||
               original.origin!=c.origin.revision||!original.fixedContent||*original.fixedContent!=c.digest||
               !original.binding.generation||!original.binding.anchorFeature.id||
               original.binding.anchorFeature.epoch!=id.domainEpoch||
               original.binding.anchorFeature.id>=high)return {};
            for(auto k:original.group.bodies)if(!k.id||k.epoch!=id.domainEpoch||k.id>=high)return {};
            for(auto k:original.group.joints)if(!k.id||k.epoch!=id.domainEpoch||k.id>=high)return {};
            return AttachedJoinSnapshot(original,activation,projection,roster,id,frame,revision,high,origin);
        }catch(...){return {};}
    }
    const AdmissionProjection& members()const noexcept{return projection_;}
    const AttachedAdmission& assembly()const noexcept{return assembly_;}
    const j::ActivationId& activation()const noexcept{return activation_;}
    const TransferId& id()const noexcept{return id_;}
    AttachedInstallReceipt installPin()const noexcept{return {id_,roster_[1].capsule,frame_,revision_};}
    bool matchesOffer(const TransferId& id,const AdmissionProjection& projection)const noexcept{
        return id==id_&&projection==projection_;
    }
    // Before assembly allocation or field decode, verify the expected
    // transfer, activation stamp and BOTH independently pinned rosters.
    bool matchesPacket(const TransferId& id,const wire::Packet& packet,const Roster& actual)const{
        const auto& c=activation_.content;
        const wire::GeometryStamp stamp{c.request.world,c.request.fieldEpoch,c.nextTx,c.job,activation_.activationTick,
            c.origin.chunk.x,c.origin.chunk.z,c.digest};
        return id==id_&&packet.geometry==stamp&&npSeedFits(packet.seed,1)&&
            packet.seed.frame==frame_&&packet.seed.revision==revision_&&packet.seed.high==high_&&
            packet.seed.nativeOrigin==origin_&&packet.seed.geometryRevision==c.geometryRevision&&
            packet.seed.originId==c.origin.revision&&
            assembly_.descriptor(packet,roster_,id_.player)&&assembly_.descriptor(packet,actual,id_.player);
    }
    // Receiver-side read after existing canonical field codec has verified
    // a Snapshot. No world creation, input gate, ACK or installation here.
    std::optional<wire::Packet> read(const TransferId& id,const pwg::field::a2::J3FieldCodec::Lease& verified,
                                     std::span<const uint8_t> receipt)const{
        if(!verified||verified->kind()!=pwg::field::a2::j3wire::Kind::Snapshot)return {};
        return readCutover(id,verified->bound(),receipt);
    }
};
enum class JoinPartSend {Sent,Waiting,Rejected};
class JoinTransfer final {
    using Clock=std::chrono::steady_clock;
    TransferId id_{};
    std::optional<AttachedJoinSnapshot> attachedSnapshot_;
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
    static std::optional<JoinTransfer> prepareProfile(const j::BoundLease& bound,const wire::Packet& packet,
                                               const AdmissionProjection& projection,uint64_t serial,wire::Profile profile){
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
            auto bytes=wire::encode(packet,profile);
            if(!raw||raw->empty()||raw->size()>FieldMax||!bytes||bytes->size()<wire::HeaderBytes||bytes->size()>CutoverReceiptMax)return {};
            auto packed=packRepairField(*raw,fieldPackingAllowed(true,id.nextTx,profile==wire::Profile::Attached));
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
public:
    // Read-only owner projection before the native adapter binds possession.
    // Preparation still rechecks membership/clock/bound and captures physics.
    static std::optional<AdmissionProjection> pendingAttachedProjection(const Membership& m,Clock::time_point now){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_||m.joining_->serial||now>=m.joining_->deadline)return {};
        const auto& p=m.joining_->participant;
        return projectAdmission({m.host_.player,m.host_.generation,m.host_.capsule},
            {p.player,p.generation,p.capsule},ActorAdmissionStage::Dormant);
    }
    static std::optional<JoinTransfer> prepare(const j::BoundLease& bound,const wire::Packet& packet,
                                               const AdmissionProjection& projection,uint64_t serial){
        return prepareProfile(bound,packet,projection,serial,wire::Profile::Legacy);
    }
    // Build actual NP5 snapshot + cutover bytes for ONE already-reserved dormant
    // member. No login, new body, activation, acknowledgement or second owner.
    // The future authenticated owner must retain the result and publish only
    // through its existing reservation/transfer barrier. Never call from an RPC
    // with peer-supplied identity, registry, pose or receipt.
    static std::optional<JoinTransfer> prepareAttached(Membership& m,const JointRuntime& runtime,
            const Coordinator& clock,topology::Registry registry,uint64_t serial,Clock::time_point now=Clock::now()){
        try{
            if(m.phase_!=MembershipPhase::Joining||!m.joining_||serial!=1)return {};
            auto& pending=*m.joining_;const auto& incoming=pending.participant;
            const auto& host=m.host_;const auto& retired=m.remote_;
            const auto* w=runtime.authorityWorld();const auto active=runtime.bundle();
            if(now>=pending.deadline||pending.serial||!w||!active||!runtime.ownsClock(clock)||
               !runtime.healthy()||!runtime.interactive()||runtime.busy()||!clock.healthy()||
               runtime.selectedProfile()!=wire::Profile::Attached||!clock.attachedOccupied()||clock.attachedPending()||
               active->bound!=pending.bound||w->tick()!=clock.tick()||w->tick()<=pending.frame||
               w->rev()!=pending.revision||w->highWater()!=pending.high||incoming.capsule.id!=pending.high||
               incoming.player==host.player||incoming.generation<=retired.generation||
               incoming.capsule==retired.capsule||incoming.capsule.epoch!=host.capsule.epoch||
               !w->bindingValid(host.capsule)||!w->bindingValid(incoming.capsule)||w->valid(retired.capsule)||
               !clock.admissionPending(incoming.capsule))return {};
            const auto& used=clock.lastUsed();
            const auto u=std::find_if(used.begin(),used.end(),[&](const auto& x){return x.input.pawn==incoming.capsule;});
            if(used.size()!=2||u==used.end()||!u->missing||u->input!=Input{incoming.capsule,0,0,false})return {};
            auto projection=projectAdmission({host.player,host.generation,host.capsule},
                {incoming.player,incoming.generation,incoming.capsule},ActorAdmissionStage::Dormant);
            if(!projection)return {};
            const Roster roster{host,incoming};
            const auto* original=runtime.selectedAttached();
            if(!original||runtime.support(original->feature,active)!=original->binding.anchorFeature||
               !w->bindingValid(original->binding.anchorFeature))return {};
            for(auto k:original->group.bodies)if(!w->bindingValid(k))return {};
            for(auto k:original->group.joints)if(!w->bindingValid(k))return {};
            // JointRuntime selects its independent, originally bound assembly
            // and canonical geometry. Never rederive its anchor from the new key.
            auto packet=runtime.captureSelected(std::move(registry),incoming.player,roster);
            if(!packet||packet->seed.frame!=w->tick()||packet->seed.revision!=pending.revision||
               packet->seed.high!=pending.high||packet->seed.nativeOrigin!=clock.origin())return {};
            auto offer=prepareProfile(active->bound,*packet,*projection,serial,wire::Profile::Attached);
            if(!offer)return {};
            auto pinned=AttachedJoinSnapshot::pin(*original,active->bound,*projection,roster,
                offer->id_,clock.tick(),pending.revision,pending.high,clock.origin());
            if(!pinned||!pinned->readCutover(offer->id_,active->bound,offer->receipt_))return {};
            offer->attachedSnapshot_=std::move(pinned);
            // Bind the exact prepared bytes to the one pending generation.
            // No send/ACK or activation; a second preparation cannot replace
            // this serial, and remote input remains admissionPending.
            pending.serial=serial;pending.offeredFrame=packet->seed.frame;
            return offer;
        }catch(...){return {};}
    }
    const TransferId& id()const noexcept{return id_;}
    const std::optional<AttachedJoinSnapshot>& attachedSnapshot()const noexcept{return attachedSnapshot_;}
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
