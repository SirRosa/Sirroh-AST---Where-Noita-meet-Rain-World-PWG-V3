// Rejoin-specific client gate around the existing single ClientReplica.
// No new physics domain, NP clock or wire. All Witness observations must be
// independently obtained from actual replicated owner bindings and actors.
// The caller of alignAuthority must still verify actual Mover/NP frame/pose
// as in the existing adapter; portable tests exercise the lower-level seam.
#pragma once
#include "J3DormantJoinReceiver32.h"
#include "J3ReplicaDomain32.h"
namespace d32::terrain::j3 {
template<class Handle> class ClientJoinReplica final {
    using Witness=ClientAdmissionWitness<Handle>;
    using Clock=std::chrono::steady_clock;
    const RejoinWorld world_;
    AdmissionProjection projection_;
    const Witness pins_;
    const std::optional<AttachedJoinSnapshot> attached_;
    const Clock::time_point attachedDeadline_;
    ClientReplica replica_;
    std::optional<Roster> shapePins_;
    std::optional<TransferId> initialOffer_;
    // Fresh actual NP observation watermark, not transfer-local receipt.
    wire::Bytes latestAuthority_;
    uint64_t latestFrame_=0,latestTx_=0,latestGeometryRevision_=0;
    std::optional<wire::GeometryStamp> latestStamp_;
    bool closed_=false;
    bool stampMatches(const wire::GeometryStamp& stamp)const noexcept{
        return stamp.world==uint64_t(world_.world)&&stamp.fieldEpoch==uint64_t(world_.fieldEpoch);
    }
    bool packetMatches(const wire::Packet& p)const noexcept{
        return stampMatches(p.geometry)&&p.seed.epoch==uint64_t(world_.domainEpoch)&&npSeedFits(p.seed,1);
    }
    static AdmissionProjection checkedProjection(const RejoinAdmissionGate<Handle>& gate,const RejoinWorld& actualWorld,const Witness& actual){
        if(!gate.observed(actualWorld,actual)||gate.admission().member.remoteStage!=ActorAdmissionStage::Dormant)
            throw std::invalid_argument("J3 actual versioned dormant binding");
        return gate.admission().member;
    }
    bool rosterMatches(const Roster& roster)const noexcept{
        if(roster[0].player==roster[1].player)return false;
        for(const auto& expected:{projection_.host,projection_.remote}){
            const auto found=std::find_if(roster.begin(),roster.end(),[&](const auto& member){
                auto p=projectMember({member.player,member.generation,member.capsule});
                return p&&*p==expected&&member.capsule.epoch==uint64_t(projection_.domainEpoch);
            });
            if(found==roster.end())return false;
        }
        return true;
    }
    bool shapeMatches(const Roster& roster)const noexcept{
        auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.01f;};
        for(const auto& current:roster){
            if(!std::isfinite(current.radius)||!std::isfinite(current.half)||!std::isfinite(current.mass)||
               current.radius<=0||current.half<=current.radius||current.mass<=0)return false;
            if(shapePins_){
                const auto old=std::find_if(shapePins_->begin(),shapePins_->end(),[&](const auto& m){return m.player==current.player;});
                if(old==shapePins_->end()||!near(old->radius,current.radius)||!near(old->half,current.half)||!near(old->mass,current.mass))return false;
            }
        }
        return true;
    }
    // A witness is a fresh trusted local observation, not an incoming
    // packet or a cached prior sample. Once constructed, loss or replacement
    // of an actor/descriptor is terminal for this replica. A future adapter
    // must wait for initial replication completeness BEFORE constructing it.
    bool actorBoundary(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster)noexcept{
        if(closed_)return false;
        if(attached_&&Clock::now()>=attachedDeadline_){closeMembership();return false;}
        if(actualWorld!=world_||!actual.host.valid()||!actual.remote.valid()||!pins_.sameActors(actual)||
           !rosterMatches(roster)||!shapeMatches(roster)){
            closeMembership();return false;
        }
        return true;
    }
    bool observed(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster)noexcept{
        if(!actorBoundary(actualWorld,actual,roster))return false;
        if(actual.matches(projection_))return true;
        // A valid active observation may arrive before its separate
        // activation call. Wait, without exposing dormant gameplay.
        if(projection_.remoteStage==ActorAdmissionStage::Dormant&&actual.remote.stage==ActorAdmissionStage::Active)return false;
        // A committed active binding cannot regress or change its floor.
        if(projection_.remoteStage==ActorAdmissionStage::Active)closeMembership();
        return false;
    }
    bool active(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster)noexcept{
        return observed(actualWorld,actual,roster)&&projection_.remoteStage==ActorAdmissionStage::Active;
    }
public:
    ClientJoinReplica(const RejoinAdmissionGate<Handle>& gate,const RejoinWorld& actualWorld,const Witness& actual,
                      std::unique_ptr<f::a2::J1RenderOwner> renderer,bool portableMock=false,
                      wire::Profile selected=wire::Profile::Legacy,
                      std::optional<AttachedJoinSnapshot> expectedAttached={},
                      Clock::time_point deadline={}):
        world_(gate.admission().world),projection_(checkedProjection(gate,actualWorld,actual)),pins_(actual),
        attached_(std::move(expectedAttached)),attachedDeadline_(deadline),
        replica_(uint64_t(projection_.remote.player),std::move(renderer),portableMock,true,
                 attached_?std::make_shared<const AttachedAdmission>(attached_->assembly()):nullptr,selected,selected){
        const auto now=Clock::now();
        if(bool(attached_)!=(selected==wire::Profile::Attached)||
           (attached_&&(portableMock||deadline<=now||deadline-now>std::chrono::seconds(30)||
             !gate.channel(attached_->id())||!attached_->matchesOffer(attached_->id(),projection_))))
            throw std::invalid_argument("J3 dormant Attached installation owner");
    }
    ClientJoinReplica(const ClientJoinReplica&)=delete;
    ClientJoinReplica& operator=(const ClientJoinReplica&)=delete;
    ClientJoinReplica(ClientJoinReplica&&)=delete;
    ClientJoinReplica& operator=(ClientJoinReplica&&)=delete;
    void closeMembership()noexcept{closed_=true;initialOffer_.reset();latestAuthority_.clear();replica_.closeMembership();}
private:
    j::Code stageVerified(f::a2::J3FieldCodec::Lease verified,std::span<const uint8_t> receipt,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!observed(actualWorld,actual,roster))return j::Code::Stale;
        auto p=wire::decode(receipt);
        if(!p||!packetMatches(*p)||!verified||!verified->bound())return j::Code::Invalid;
        const auto& id=verified->bound()->id.content.request;
        if(id.world!=uint64_t(world_.world)||id.fieldEpoch!=uint64_t(world_.fieldEpoch)||id.domainEpoch!=uint64_t(world_.domainEpoch))return j::Code::Invalid;
        const auto result=replica_.stage(std::move(verified),receipt,roster);
        if(result==j::Code::Pending&&!shapePins_)shapePins_=roster;
        return result;
    }
public:
    using PreparedSnapshot=typename DormantJoinReceiver<Handle>::PreparedSnapshot;
    // The dormant receiver's exact, independently decoded initial snapshot.
    // No acknowledgement until the original renderer and CAS have completed.
    j::Code stageDormant(const PreparedSnapshot& prepared,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!observed(actualWorld,actual,roster)||projection_.remoteStage!=ActorAdmissionStage::Dormant)return j::Code::Stale;
        // A prepared snapshot never selects its own profile. The independently
        // pinned owner chooses Attached before receiver construction.
        if(bool(prepared.attached)!=bool(attached_))return j::Code::Invalid;
        if(initialOffer_)return j::Code::Busy;
        const auto& id=prepared.id;
        if(!id.valid()||id.world!=uint64_t(world_.world)||id.fieldEpoch!=uint64_t(world_.fieldEpoch)||
           id.domainEpoch!=uint64_t(world_.domainEpoch)||id.player!=uint64_t(projection_.remote.player)||
           id.pawnGeneration!=uint64_t(projection_.remote.generation)||id.serial>ProjectionKeyMax||id.transaction>ProjectionKeyMax||
           !prepared.verified||!prepared.verified->bound()||
           prepared.verified->kind()!=f::a2::j3wire::Kind::Snapshot||
           prepared.verified->bound()->id.content.nextTx!=id.transaction)return j::Code::Invalid;
        j::Code result=j::Code::Invalid;
        if(attached_){
            if(!attached_->matchesOffer(id,projection_)||
               prepared.attached->installPin()!=attached_->installPin())return j::Code::Invalid;
            auto packet=attached_->read(id,prepared.verified,prepared.receipt);
            if(!packet||!attached_->matchesPacket(id,*packet,roster))return j::Code::Invalid;
            // Same versioned owner, CAS, renderer and requireNP resume gate
            // used by ordinary Attached. No alternative solver or Legacy.
            result=replica_.stage(prepared.verified,prepared.receipt,roster);
            if(result==j::Code::Pending)shapePins_=roster;
        }else{
            auto packet=wire::decode(prepared.receipt);
            if(!packet||!packetMatches(*packet)||packet->geometry.transaction!=id.transaction||
               !matchesRoster(packet->seed,roster,id.player))return j::Code::Invalid;
            result=stageVerified(prepared.verified,prepared.receipt,actualWorld,actual,roster);
        }
        if(result==j::Code::Pending)initialOffer_=id;
        // A verified handoff has been consumed; staging failure cannot be
        // silently retried by constructing a second receiver/replica.
        else if(result!=j::Code::Busy)closeMembership();
        return result;
    }
    // Later active terrain cutovers retain the existing replica owner. The
    // initial dormant admission cannot be bypassed via this route.
    j::Code stage(f::a2::J3FieldCodec::Lease verified,std::span<const uint8_t> receipt,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!active(actualWorld,actual,roster))return j::Code::Stale;
        if(!verified||!verified->bound())return j::Code::Invalid;
        const auto tx=verified->bound()->id.content.nextTx;
        if(tx<latestTx_)return j::Code::Stale;
        if(tx==latestTx_&&latestStamp_){
            auto packet=wire::decode(receipt);
            if(!packet||packet->geometry!=*latestStamp_||packet->seed.geometryRevision!=latestGeometryRevision_)
                return j::Code::Invalid;
        }
        return stageVerified(std::move(verified),receipt,actualWorld,actual,roster);
    }
    j::Code pump(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!observed(actualWorld,actual,roster))return j::Code::Stale;
        const auto result=replica_.pump(roster);
        if(result==j::Code::Poisoned||
           (projection_.remoteStage==ActorAdmissionStage::Dormant&&initialOffer_&&
            result!=j::Code::Ok&&result!=j::Code::Pending&&result!=j::Code::NotReady))
            closeMembership();
        return result;
    }
    bool presentationReady(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster)noexcept{
        return observed(actualWorld,actual,roster)&&replica_.presentationReady();
    }
    // Forward actual viewport verification to the SAME replica. Future UE
    // adapter must obtain a fresh observation for both probe and receipt.
    std::optional<viewport::Target> viewportTarget(const RejoinWorld& world,const Witness& actual,const Roster& roster){
        return observed(world,actual,roster)?replica_.viewportTarget():std::nullopt;
    }
    bool recordViewport(const RejoinWorld& world,const Witness& actual,const Roster& roster,
            const viewport::Target& target,uint64_t serial,uint64_t requestFrame,uint64_t captureFrame,
            uint16_t bottom,uint16_t thickness,uint16_t half,const viewport::Plan& plan,std::span<const viewport::Rgb> pixels){
        return observed(world,actual,roster)&&replica_.recordViewport(target,serial,requestFrame,captureFrame,bottom,thickness,half,plan,pixels);
    }
    j::BoundLease bound()const noexcept{return replica_.committedBound();}
    std::optional<TransferId> installationReceipt(const RejoinWorld& world,const Witness& actual,const Roster& roster){
        if(attached_||!initialOffer_||projection_.remoteStage!=ActorAdmissionStage::Dormant||!presentationReady(world,actual,roster)||
           !bound()||bound()->id.content.nextTx!=initialOffer_->transaction)return {};
        return initialOffer_; // local readiness evidence, not proof of RPC delivery
    }
    // Actual completed CAS + displayed presentation, still no NP authority.
    // The host correlates the existing Installed(serial,tx) RPC with its
    // own immutable pin; it must not accept client-supplied identity fields.
    std::optional<AttachedInstallReceipt> attachedInstallationReceipt(const RejoinWorld& world,const Witness& actual,const Roster& roster){
        if(!attached_||!initialOffer_||*initialOffer_!=attached_->id()||
           projection_.remoteStage!=ActorAdmissionStage::Dormant||!presentationReady(world,actual,roster)||
           !bound()||!(bound()->id==attached_->activation())||replica_.npAuthorized()||replica_.interactive()||
           replica_.confirmedFrame()!=attached_->installPin().frame)return {};
        return attached_->installPin();
    }
    bool activate(const RejoinAdmission& next,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        // No Attached activation via the existing Legacy active transition.
        if(attached_)return false;
        if(!actorBoundary(actualWorld,actual,roster)||projection_.remoteStage!=ActorAdmissionStage::Dormant||
           next.profile!=SessionRejoinProfile||next.world!=world_||!next.valid()||
           !initialOffer_||!bound()||bound()->id.content.nextTx!=initialOffer_->transaction||
           !replica_.presentationReady()||next.member.activationFrame<replica_.confirmedFrame()||
           !pins_.acceptsActivation(projection_,next.member,actual))return false;
        projection_=next.member;return true;
    }
    // Call only for a trusted actual native NP authority observation, not
    // the field transfer's own topology receipt. A newer geometry receipt
    // closes the old motion path even when field data has not arrived yet.
    // The watermark is not permission to move; actual pose/frame alignment
    // remains a separate trusted call at the existing NP correction site.
    bool observeAuthority(std::span<const uint8_t> bytes,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!active(actualWorld,actual,roster))return false;
        auto p=wire::decode(bytes);
        const auto current=bound();
        if(!p||!current||p->seed.frame<=projection_.activationFrame||!packetMatches(*p)||
           !matchesRoster(p->seed,roster,uint64_t(projection_.remote.player))||
           p->geometry.transaction<current->id.content.nextTx||
           p->geometry.transaction<latestTx_||p->seed.frame<latestFrame_)return false;
        if(p->geometry.transaction==current->id.content.nextTx&&!replica_.matchesCommittedAuthority(*p))return false;
        if(latestStamp_&&p->geometry.transaction==latestTx_&&
           (p->geometry!=*latestStamp_||p->seed.geometryRevision!=latestGeometryRevision_))return false;
        if(latestFrame_&&p->seed.frame==latestFrame_)
            return latestAuthority_.size()==bytes.size()&&std::equal(bytes.begin(),bytes.end(),latestAuthority_.begin());
        try{latestAuthority_.assign(bytes.begin(),bytes.end());}
        catch(...){closeMembership();return false;}
        latestFrame_=p->seed.frame;latestTx_=p->geometry.transaction;
        latestStamp_=p->geometry;latestGeometryRevision_=p->seed.geometryRevision;
        if(latestTx_>current->id.content.nextTx)replica_.suspend();
        return true;
    }
    bool alignAuthority(std::span<const uint8_t> bytes,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!observeAuthority(bytes,actualWorld,actual,roster)||!replica_.presentationReady()||
           !bound()||latestTx_!=bound()->id.content.nextTx)return false;
        return replica_.alignAuthority(bytes,roster);
    }
    bool interactive(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster)noexcept{
        return active(actualWorld,actual,roster)&&bound()&&latestTx_==bound()->id.content.nextTx&&replica_.interactive();
    }
    const topology::Seed* gameplay(const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        return interactive(actualWorld,actual,roster)?replica_.gameplay(roster):nullptr;
    }
    bool advance(const Input& input,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        const auto* current=gameplay(actualWorld,actual,roster);
        return current&&npSeedFits(*current,1)&&replica_.advance(input,roster);
    }
    bool alignExact(std::span<const uint8_t> bytes,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!interactive(actualWorld,actual,roster))return false;
        auto p=wire::decode(bytes);
        return p&&packetMatches(*p)&&p->seed.frame>projection_.activationFrame&&replica_.alignExact(bytes,roster);
    }
    bool restore(uint64_t frame,const wire::GeometryStamp& stamp,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        return interactive(actualWorld,actual,roster)&&stampMatches(stamp)&&frame>projection_.activationFrame&&replica_.restore(frame,stamp,roster);
    }
    bool confirmExact(std::span<const uint8_t> bytes,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        if(!interactive(actualWorld,actual,roster))return false;
        auto p=wire::decode(bytes);
        return p&&packetMatches(*p)&&p->seed.frame>projection_.activationFrame&&replica_.confirmExact(bytes,roster);
    }
    ContactView ground(Key key,const RejoinWorld& actualWorld,const Witness& actual,const Roster& roster){
        return interactive(actualWorld,actual,roster)?replica_.ground(key,roster):ContactView{};
    }
};
}
