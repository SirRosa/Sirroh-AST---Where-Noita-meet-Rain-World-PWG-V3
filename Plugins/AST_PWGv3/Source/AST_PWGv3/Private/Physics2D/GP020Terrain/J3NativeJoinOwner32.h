// Portable integration seam for a future authenticated native owner.
// One registry + one existing PeerBinding, no second membership/solver/clock.
// Native auth is upstream. Nothing here opens the UE login gate or accepts
// wire-supplied identity, proof, actor handles or transforms.
#pragma once
#include "J3NativeRegistry32.h"
#include "J3PeerBinding32.h"
#include "J3AdmissionProjection32.h"
#include "J3JoinTransfer32.h"
#include <memory>
namespace d32::terrain::j3 {
enum class RemotePoll {Rejected,Reserved,Bound,Cancelled,Retiring,Poisoned};
template<class Handle> class SessionReconnectCapability;
template<class Handle> class NativeJoinOwner final {
    friend class SessionReconnectCapability<Handle>;
    using Clock=std::chrono::steady_clock;
    using Objects=NativeObjects<Handle>;
    using Proof=VerifiedConnection<Handle>;
    struct BoundConnection { PeerConnection id; Handle channel; };
    Membership& membership_;
    JointRuntime& runtime_;
    Coordinator& clock_;
    RemovalAuthority& removal_;
    NativePeerRegistry<Handle> registry_;
    std::unique_ptr<PeerBinding> binding_;
    std::optional<BoundConnection> host_,remote_;
    std::optional<JoinTransfer> transfer_;
    bool closed_=false,capabilityClaimed_=false,directPolicyUsed_=false;
    bool epochOpen()const noexcept{return !closed_&&runtime_.healthy()&&membership_.phase()!=MembershipPhase::Closed;}
    bool claimCapabilityOwner()noexcept{
        if(!epochOpen()||capabilityClaimed_||directPolicyUsed_||membership_.phase()!=MembershipPhase::Pair||!host_||!remote_)return false;
        capabilityClaimed_=true;return true;
    }
    bool nextFrameFits()const noexcept{return npFrameFits(clock_.origin(),clock_.tick(),1);}
    bool hostMatches(const Objects& actualHost)const{
        return !closed_&&host_&&runtime_.healthy()&&nextFrameFits()&&membership_.phase()!=MembershipPhase::Closed&&
               bool(registry_.observe(host_->id,actualHost));
    }
    std::optional<PeerPossession> observe(const PeerConnection& id,const Objects& actual,const Objects& actualHost)const{
        if(!hostMatches(actualHost)||!remote_||remote_->id!=id)return {};
        return registry_.observe(id,actual);
    }
    bool revokeRemote(){
        if(!remote_)return false;
        const bool ok=registry_.close(remote_->id,remote_->channel);
        remote_.reset();transfer_.reset();return ok;
    }
    void poison(){
        if(remote_)revokeRemote();
        if(host_){registry_.close(host_->id,host_->channel);host_.reset();}
        closed_=true;membership_.close();runtime_.stop();
    }
    bool disconnectCurrent(){
        if(closed_||!remote_)return false;
        const auto id=remote_->id;
        const bool ok=binding_->pendingFor(id)?binding_->cancel(id):binding_->depart(id);
        if(!ok||!revokeRemote()){poison();return false;}
        return true;
    }
public:
    struct Reservation { PeerConnection connection; uint64_t generation; };
    NativeJoinOwner(Membership& m,JointRuntime& rt,Coordinator& clock,RemovalAuthority& removal,
                    topology::Registry canonical,const Proof& hostProof,const Objects& host,
                    const Proof& remoteProof,const Objects& remote,size_t capacity):
        membership_(m),runtime_(rt),clock_(clock),removal_(removal),registry_(m.host().capsule.epoch,capacity){
        if(clock_.structuralOccupied()||clock_.peerOwnerClaimed_||removal_.nativeOwnerClaimed_||clock_.nativeOwnerClaimed||!clock_.inbox.empty())
            throw std::invalid_argument("J3 sole native owner requires completed input boundary");
        const auto& hm=m.host();const auto& rm=m.remote();
        if(!npFrameFits(clock.origin(),clock.tick(),1)||!projectAdmission({hm.player,hm.generation,hm.capsule},{rm.player,rm.generation,rm.capsule},ActorAdmissionStage::Active,clock.tick()))
            throw std::invalid_argument("J3 owner logical projection range");
        // Provider results must be in monotonically issued order for this
        // epoch. Bootstrap only on the already admitted canonical pair.
        auto h=registry_.reserve(hostProof);
        auto r=registry_.reserve(remoteProof);
        if(!h||!r)throw std::invalid_argument("J3 owner bootstrap connection");
        auto hp=registry_.attach(*h,host);
        auto rp=registry_.attach(*r,remote);
        if(!hp||!rp)throw std::invalid_argument("J3 owner bootstrap possession");
        host_=BoundConnection{*h,hostProof.connection};
        remote_=BoundConnection{*r,remoteProof.connection};
        binding_=std::make_unique<PeerBinding>(m,rt,clock,removal,std::move(canonical),*hp,*rp,ProjectionIdMax);
        removal_.nativeOwnerClaimed_=true;clock_.nativeOwnerClaimed=true;
    }
    // These referenced owners MUST outlive this wrapper; future UE
    // teardown destroys capabilities first, then this owner, then the
    // ledger/runtime/clock. Abandoning the wrapper cannot leave a healthy
    // domain stepping without its sole native identity gate. Do not step
    // or retire individual bodies in a destructor. Domain teardown owns
    // physical disposal; no new owner claim is allowed for this epoch.
    ~NativeJoinOwner()noexcept{
        if(!closed_){membership_.close();runtime_.stop();}
    }
    NativeJoinOwner(const NativeJoinOwner&)=delete;
    NativeJoinOwner& operator=(const NativeJoinOwner&)=delete;
    NativeJoinOwner(NativeJoinOwner&&)=delete;
    NativeJoinOwner& operator=(NativeJoinOwner&&)=delete;

    // Require a fresh host observation in every remote operation. The
    // trusted owner polls before each common-frame boundary; an invalid RPC
    // observation refuses the RPC but cannot itself cause teardown.
    bool pollHost(const Objects& actualHost){
        if(hostMatches(actualHost))return true;
        if(!closed_)poison();
        return false;
    }
    // Trusted owner shutdown, while the referenced runtime and clock still
    // exist. A destroyed wrapper must never be treated as a transferable
    // owner claim. Idempotent and terminal for the current domain epoch.
    void closeEpoch(){if(!closed_)poison();}
    // Trusted native host logout callback only; exact dead weak serial works.
    bool disconnectHostController(const Handle& exactController){
        if(closed_||!host_||registry_.connectionForController(exactController)!=host_->id)return false;
        poison();return true;
    }
    std::optional<RemovalIdentity> gameplayIdentity(const PeerConnection& id,const Objects& actual,const Objects& actualHost)const{
        auto p=observe(id,actual,actualHost);
        return p?binding_->gameplayIdentity(*p):std::nullopt;
    }
    // Native Mover adapter supplies independently observed role/possession
    // and the proposed command for that exact capsule. Raw numeric keys
    // cannot submit via Coordinator after the opt-in owner has claimed it.
    // The existing common frame window, duplicate and conflict policy is
    // applied unchanged. Host may keep moving during remote admission.
    SubmitResult submitHostInput(const Objects& actualHost,int64_t frame,Input in){
        if(!hostMatches(actualHost)||in.pawn!=membership_.host().capsule)return SubmitResult::Unknown;
        if(frame>int64_t(ProjectionIdMax))return SubmitResult::Future;
        return clock_.submitOwned(frame,in);
    }
    SubmitResult submitRemoteInput(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
                                   int64_t frame,Input in){
        auto member=gameplayIdentity(id,actual,actualHost);
        if(!member||in.pawn!=member->capsule)return SubmitResult::Unknown;
        if(frame>int64_t(ProjectionIdMax))return SubmitResult::Future;
        return clock_.submitOwned(frame,in);
    }
    // Only the native owner supplies ledger identity, never an RPC numeric
    // slot. Host motion is independent of terrain admission: no new terrain
    // intent while a dormant member is joining or departure is unfinalized.
    RemovalReply submitHostRemoval(const Objects& actualHost,const RemovalIntent& intent,topology::Registry canonical){
        if(!hostMatches(actualHost))return {RemovalStatus::Denied};
        const auto phase=membership_.phase();
        if(phase!=MembershipPhase::Pair&&phase!=MembershipPhase::HostOnly)return {RemovalStatus::Busy};
        const auto& h=membership_.host();
        auto result=removal_.submitOwned({h.player,h.generation,h.capsule},intent,std::move(canonical));
        if(result.status==RemovalStatus::Closed)poison();
        return result;
    }
    RemovalReply submitRemoteRemoval(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
                                     const RemovalIntent& intent,topology::Registry canonical){
        auto member=gameplayIdentity(id,actual,actualHost);
        if(!member)return {RemovalStatus::Denied};
        auto result=removal_.submitOwned(*member,intent,std::move(canonical));
        if(result.status==RemovalStatus::Closed)poison();
        return result;
    }
    // Project only from both actual observations and existing membership.
    // No application ID or key from a peer can influence this descriptor.
    std::optional<AdmissionProjection> bindingProjection(const PeerConnection& id,const Objects& actual,
            const Objects& actualHost,Clock::time_point now=Clock::now())const{
        auto p=observe(id,actual,actualHost);if(!p)return {};
        const auto& hm=membership_.host();
        const RemovalIdentity host{hm.player,hm.generation,hm.capsule};
        if(auto active=binding_->gameplayIdentity(*p)){
            auto frame=binding_->activationFrame(*p);
            return frame?projectAdmission(host,*active,ActorAdmissionStage::Active,*frame):std::nullopt;
        }
        if(auto dormant=binding_->dormantIdentity(*p,now))return projectAdmission(host,*dormant,ActorAdmissionStage::Dormant);
        return {};
    }
    // Native owner obtains this from actual connection callback, not RPC data.
    std::optional<PeerConnection> connectionForController(const Handle& controller)const{
        auto id=registry_.connectionForController(controller);
        return !closed_&&id&&remote_&&remote_->id==*id?id:std::nullopt;
    }
    bool disconnectController(const Handle& exactController){
        return connectionForController(exactController)&&disconnectCurrent();
    }
    bool disconnectConnection(const PeerConnection& id,const Handle& exactChannel){
        return !closed_&&remote_&&remote_->id==id&&remote_->channel==exactChannel&&disconnectCurrent();
    }
    // Trusted game-thread owner poll before a common-frame step. This is
    // NOT a remote RPC or a client-side replication observer. Exact channel
    // required even when dead; never allow a delayed old observation to
    // retire its successor. While merely reserved a live channel may have
    // no complete possession yet. Once attached, loss/change of any actual
    // native object revokes the row and uses the existing retirement path.
    RemotePoll pollRemote(const PeerConnection& id,const Handle& exactChannel,
            const std::optional<Objects>& actual,const Objects& actualHost){
        if(closed_||!remote_||remote_->id!=id||remote_->channel!=exactChannel)return RemotePoll::Rejected;
        if(!pollHost(actualHost))return RemotePoll::Poisoned;
        const auto attached=registry_.attachment(id,exactChannel);
        if(!attached){poison();return RemotePoll::Poisoned;}
        if(exactChannel.valid()){
            if(!*attached)return binding_->pendingFor(id)?RemotePoll::Reserved:(poison(),RemotePoll::Poisoned);
            if(actual&&registry_.observe(id,*actual))return RemotePoll::Bound;
        }
        if(!disconnectCurrent())return RemotePoll::Poisoned;
        return *attached?RemotePoll::Retiring:RemotePoll::Cancelled;
    }
    DepartureStatus finishDeparture(const Objects& actualHost,topology::Registry canonical){
        if(!pollHost(actualHost))return DepartureStatus::Poisoned;
        if(remote_)return DepartureStatus::Inactive;
        const auto result=binding_->finishDeparture(std::move(canonical));
        if(result==DepartureStatus::Poisoned)poison();
        return result;
    }
    // Direct verified-provider seam remains available only when no
    // session capability owner has been selected. Once selected, all
    // reservations must pass that one policy gate for this epoch.
    std::optional<Reservation> reserve(const Proof& proof,const Objects& actualHost,Clock::time_point now=Clock::now()){
        if(capabilityClaimed_||clock_.structuralOccupied())return {};
        directPolicyUsed_=true; // no mid-epoch migration from another identity policy
        return reserveVerified(proof,actualHost,now);
    }
private:
    // Admission burns a generation only via existing PeerBinding. Failed
    // logical reservation closes the just-created native row immediately.
    std::optional<Reservation> reserveVerified(const Proof& proof,const Objects& actualHost,Clock::time_point now){
        if(!hostMatches(actualHost)||clock_.structuralOccupied())return {};
        auto id=registry_.reserve(proof);
        if(!id)return {};
        if(remote_){
            if(!registry_.close(*id,proof.connection))poison();
            return {};
        }
        auto generation=binding_->reserve(*id,now);
        if(!generation){
            if(!registry_.close(*id,proof.connection))poison();
            return {};
        }
        remote_=BoundConnection{*id,proof.connection};
        return Reservation{*id,*generation};
    }
public:
    // Exactly one attach. A malformed native observation can be retried
    // within the existing deadline, without binding or creating a body.
    // Once attached, rejected actual native admission is terminal for this
    // incarnation; clean both layers, never leave an orphan open registry row.
    JoinResult admit(const PeerConnection& id,const Objects& actual,const Objects& actualHost,topology::Registry canonical,
                     const JoinExpectation& expected,const PawnAdmission& shape,
                     std::vector<Event>& events,Clock::time_point now=Clock::now()){
        if(!hostMatches(actualHost)||clock_.structuralOccupied()||!remote_||remote_->id!=id||!binding_->pendingFor(id))return JoinResult::Rejected;
        if(!shape.key.id||shape.key.id>ProjectionCapsuleMax||shape.key.epoch!=membership_.host().capsule.epoch||
           !expected.revision||expected.revision>=ProjectionIdMax||!expected.bound||
           !expected.bound->id.content.geometryRevision||expected.bound->id.content.geometryRevision>ProjectionIdMax||
           !npFrameFits(clock_.origin(),expected.frame,2))return JoinResult::Rejected;
        auto p=registry_.attach(id,actual);
        if(!p)return JoinResult::Rejected;
        auto result=binding_->admit(*p,std::move(canonical),expected,shape,events,now);
        if(result==JoinResult::Admitted)return result;
        if(result==JoinResult::Poisoned||!runtime_.healthy()){poison();return JoinResult::Poisoned;}
        if(binding_->pendingFor(id)&&!binding_->cancel(id)){poison();return JoinResult::Poisoned;}
        if(!revokeRemote()){poison();return JoinResult::Poisoned;}
        return result;
    }
    bool offer(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
            topology::Registry canonical,uint64_t serial,Clock::time_point now=Clock::now()){
        auto p=observe(id,actual,actualHost);auto projection=bindingProjection(id,actual,actualHost,now);
        if(transfer_||serial!=1||!p||!projection)return false;
        auto bundle=runtime_.bundle();if(!bundle)return false;
        std::optional<JoinTransfer> candidate;
        if(!binding_->offerPrepared(*p,std::move(canonical),serial,[&](const wire::Packet& receipt){
            auto prepared=JoinTransfer::prepare(bundle->bound,receipt,*projection,serial);if(!prepared){candidate.reset();return false;} candidate.emplace(std::move(*prepared));return true;
        },now))return false;
        if(!candidate)return false;
        transfer_.emplace(std::move(*candidate));return true;
    }
    bool retry(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
            topology::Registry canonical,uint64_t refused,uint64_t next,Clock::time_point now=Clock::now()){
        auto p=observe(id,actual,actualHost);auto projection=bindingProjection(id,actual,actualHost,now);
        if(!transfer_||transfer_->id().serial!=refused||!p||!projection)return false;
        auto bundle=runtime_.bundle();if(!bundle)return false;
        std::optional<JoinTransfer> candidate;
        if(!binding_->retryPrepared(*p,std::move(canonical),refused,next,[&](const wire::Packet& receipt){
            auto prepared=JoinTransfer::prepare(bundle->bound,receipt,*projection,next);if(!prepared){candidate.reset();return false;} candidate.emplace(std::move(*prepared));return true;
        },now))return false;
        if(!candidate)return false;
        transfer_.emplace(std::move(*candidate));return true;
    }
    template<class Emit> JoinPartSend sendNext(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
                                               Emit&& emit,Clock::time_point now=Clock::now()){
        auto p=observe(id,actual,actualHost);
        if(!transfer_||!p||!binding_->dormantIdentity(*p,now))return JoinPartSend::Rejected;
        return transfer_->sendNext(std::forward<Emit>(emit),now);
    }
    AckProgress ackPart(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
                        uint64_t serial,uint16_t index,Clock::time_point now=Clock::now()){
        auto p=observe(id,actual,actualHost);
        if(!transfer_||!p||!binding_->dormantIdentity(*p,now))return AckProgress::Invalid;
        return transfer_->ack(serial,index,now);
    }
    bool install(const PeerConnection& id,const Objects& actual,const Objects& actualHost,topology::Registry canonical,
            uint64_t serial,uint64_t transaction,Clock::time_point now=Clock::now()){
        auto p=observe(id,actual,actualHost);
        if(!p||!transfer_||!transfer_->complete()||transfer_->id().serial!=serial||
           transfer_->id().transaction!=transaction)return false;
        const auto* w=runtime_.authorityWorld();
        if(!w||!w->tick()||w->tick()>=ProjectionIdMax||!npFrameFits(clock_.origin(),w->tick(),1))return false;
        const bool ok=binding_->install(*p,std::move(canonical),serial,transaction,now);
        if(ok)transfer_.reset();
        else if(!runtime_.healthy())poison();
        return ok;
    }
    PeerExpiry expire(const Objects& actualHost,Clock::time_point now=Clock::now()){
        if(!pollHost(actualHost))return PeerExpiry::Poisoned;
        const auto result=binding_->expire(now);
        if(result==PeerExpiry::Poisoned){poison();return result;}
        if(result==PeerExpiry::ReservationExpired||result==PeerExpiry::Retiring){
            if(!revokeRemote()){poison();return PeerExpiry::Poisoned;}
        }
        return result;
    }
};
}
