// Portable future owner-side connection/possession binding.
// Only trusted server adapter observations are accepted by this contract.
// No wire-facing credential parser, account authentication or UE integration.
// Membership and JoinAdmission own the actual physics lifecycle; this wrapper
// only binds a stable logical slot to one observed connection incarnation.
#pragma once
#include "J3JoinAdmission32.h"
#include "J3PeerIdentity32.h"
namespace d32::terrain::j3 {
enum class PeerExpiry{Inactive,Waiting,ReservationExpired,Retiring,Poisoned};
enum class DepartureStatus{Inactive,Waiting,HostOnly,Poisoned};
class PeerBinding final{
    using Clock=std::chrono::steady_clock;
    Membership& membership_;
    JointRuntime& runtime_;
    Coordinator& clock_;
    RemovalAuthority& removal_;
    const Participant hostMember_;
    const PeerPrincipal principal_;
    const uint64_t logicalPlayer_,epoch_,generationLimit_;
    struct Bound{
        PeerPossession actual;
        Participant participant;
        uint64_t activationFrame=0;
    };
    struct Pending{
        PeerConnection connection;
        uint64_t generation;
        Clock::time_point started;
        std::optional<Bound> native;
    };
    std::optional<Bound> active_;
    std::optional<Pending> pending_;
    uint64_t generationHigh_,connectionHigh_,controllerHigh_,stateHigh_,pawnHigh_;
    bool runtimeValid()const noexcept{
        const auto* w=runtime_.authorityWorld();
        return w&&runtime_.healthy()&&runtime_.ownsClock(clock_)&&clock_.healthy()&&
               matches(hostMember_,membership_.host())&&w->bindingValid(hostMember_.capsule)&&
               membership_.remote().player==logicalPlayer_&&membership_.remote().capsule.epoch==epoch_;
    }
    static RemovalIdentity identity(const Participant& p)noexcept{return {p.player,p.generation,p.capsule};}
    static bool matches(const Participant& p,const Participant& actual)noexcept{
        return p.player==actual.player&&p.generation==actual.generation&&p.capsule==actual.capsule;
    }
    bool fresh(const PeerPossession& actual)const noexcept{
        return actual.valid()&&actual.controller>controllerHigh_&&actual.playerState>stateHigh_&&actual.pawn>pawnHigh_;
    }
    bool pendingLive(Clock::time_point now)const noexcept{
        return pending_&&now>=pending_->started&&now-pending_->started<JoinAdmission::budget();
    }
    std::optional<RemovalIdentity> pendingIdentity(const PeerPossession& actual,Clock::time_point now)const noexcept{
        if(!runtimeValid()||membership_.phase()!=MembershipPhase::Joining||!pendingLive(now)||
           !pending_->native||actual!=pending_->native->actual)return {};
        const auto& p=pending_->native->participant;
        if(!runtime_.authorityWorld()->bindingValid(p.capsule)||!clock_.admissionPending(p.capsule))return {};
        return identity(p);
    }
public:
    // The initial two admitted members must have distinct authenticated
    // principals and distinct actual actor identities. The trusted adapter
    // owns allocation and revalidation of all incarnation IDs for this epoch.
    PeerBinding(Membership& m,JointRuntime& runtime,Coordinator& clock,RemovalAuthority& removal,
                topology::Registry registry,const PeerPossession& host,const PeerPossession& remote,uint64_t generationLimit=UINT64_MAX):
        membership_(m),runtime_(runtime),clock_(clock),removal_(removal),hostMember_(m.host()),
        principal_(remote.connection.principal),logicalPlayer_(m.remote().player),epoch_(m.host().capsule.epoch),generationLimit_(generationLimit),
        active_(Bound{remote,m.remote(),clock.tick()}),generationHigh_(m.remote().generation),
        connectionHigh_(std::max(host.connection.incarnation,remote.connection.incarnation)),
        controllerHigh_(std::max(host.controller,remote.controller)),stateHigh_(std::max(host.playerState,remote.playerState)),
        pawnHigh_(std::max(host.pawn,remote.pawn)){
        if(clock_.structuralOccupied()||clock_.peerOwnerClaimed_||!generationLimit_||m.remote().generation>generationLimit_||runtime_.peerBindingClaimed_||&removal_.runtime_!=&runtime_||removal_.closed_||removal_.retired_||removal_.joining_||
           !runtimeValid()||m.phase()!=MembershipPhase::Pair||!host.valid()||!remote.valid()||
           host.connection.epoch!=epoch_||remote.connection.epoch!=epoch_||
           host.connection.principal==remote.connection.principal||host.connection.incarnation==remote.connection.incarnation||
           host.controller==remote.controller||host.playerState==remote.playerState||host.pawn==remote.pawn||
           !runtime_.authorityWorld()->bindingValid(m.host().capsule)||!runtime_.authorityWorld()->bindingValid(m.remote().capsule))
            throw std::invalid_argument("J3 trusted peer binding");
        const auto& roster=removal_.roster_;
        const bool ledgerMatches=(matches(roster[0],m.host())&&matches(roster[1],m.remote()))||
                                 (matches(roster[1],m.host())&&matches(roster[0],m.remote()));
        auto receipt=runtime_.capture(std::move(registry),logicalPlayer_);
        if(!ledgerMatches||!receipt||!matchesRoster(receipt->seed,Roster{m.host(),m.remote()},logicalPlayer_))
            throw std::invalid_argument("J3 actual initial owner roster");
        runtime_.peerBindingClaimed_=true;clock_.peerOwnerClaimed_=true;
    }
    PeerBinding(const PeerBinding&)=delete;
    PeerBinding& operator=(const PeerBinding&)=delete;
    PeerBinding(PeerBinding&&)=delete;
    PeerBinding& operator=(PeerBinding&&)=delete;

    // Exact current possession only, and only after native membership is
    // active. This is not a client NP/render readiness claim.
    std::optional<RemovalIdentity> gameplayIdentity(const PeerPossession& actual)const noexcept{
        if(!runtimeValid()||membership_.phase()!=MembershipPhase::Pair||!active_||actual!=active_->actual||
           !matches(active_->participant,membership_.remote())||
           !runtime_.authorityWorld()->bindingValid(active_->participant.capsule)||
           clock_.admissionPending(active_->participant.capsule))return {};
        return identity(active_->participant);
    }
    std::optional<uint64_t> activationFrame(const PeerPossession& actual)const noexcept{
        return gameplayIdentity(actual)&&active_->activationFrame?std::optional<uint64_t>(active_->activationFrame):std::nullopt;
    }
    // Trusted server logout event. Actor may already be going away; the
    // exact connection incarnation is sufficient to revoke its own binding.
    bool depart(const PeerConnection& actual){
        if(!runtimeValid()||membership_.phase()!=MembershipPhase::Pair||!active_||
           actual!=active_->actual.connection||!matches(active_->participant,membership_.remote()))return false;
        const auto id=identity(active_->participant);
        if(!membership_.begin(clock_,runtime_,id.player,id.generation,id.capsule))return false;
        active_.reset();return true;
    }
    // Owner completes at the ONE observed native boundary. No clock step
    // is performed here. Before it, wait without mutating membership or the
    // ledger. After it, both must agree before the next reservation.
    DepartureStatus finishDeparture(topology::Registry registry){
        const auto start=membership_.departureFrame();
        if(!start)return DepartureStatus::Inactive;
        auto fail=[&](){membership_.close();runtime_.stop();return DepartureStatus::Poisoned;};
        if(!runtimeValid()||active_||pending_||clock_.tick()<*start||*start==UINT64_MAX)return fail();
        if(clock_.tick()==*start)return DepartureStatus::Waiting;
        const auto retired=membership_.remote();
        if(!membership_.finish(clock_,runtime_))return fail();
        const bool ledger=removal_.retired_?
            removal_.finishCancelledJoin(retired,std::move(registry)):
            removal_.retire(identity(retired),std::move(registry));
        if(!ledger)return fail();
        return DepartureStatus::HostOnly;
    }
    // Reservation cannot create a native body or grant any gameplay rights.
    // It burns a fresh logical generation even if possession never completes.
    // No pending or retired connection may be reused, including cancelled ones.
    std::optional<uint64_t> reserve(const PeerConnection& actual,Clock::time_point now=Clock::now()){
        if(!runtimeValid()||clock_.structuralOccupied()||membership_.phase()!=MembershipPhase::HostOnly||active_||pending_||
           removal_.closed_||!removal_.retired_||removal_.joining_||
           !actual.valid()||actual.epoch!=epoch_||actual.principal!=principal_||
           actual.incarnation<=connectionHigh_||runtime_.authorityWorld()->valid(membership_.remote().capsule))return {};
        const auto high=std::max(generationHigh_,membership_.remote().generation);
        if(high>=generationLimit_)return {};
        generationHigh_=high+1;connectionHigh_=actual.incarnation;
        pending_=Pending{actual,generationHigh_,now,{}};
        return generationHigh_;
    }
    // Owner-side lifecycle coordination only. This confers no gameplay or
    // pending receipt rights; the caller must still observe the exact actor.
    bool pendingFor(const PeerConnection& actual)const noexcept{
        return pending_&&pending_->connection==actual;
    }
    // Read-only observation of the exact dormant native participant, for
    // separately replicated owner binding. This is not gameplay admission.
    std::optional<RemovalIdentity> dormantIdentity(const PeerPossession& actual,Clock::time_point now=Clock::now())const noexcept{
        return pendingIdentity(actual,now);
    }
    // Actual server-side possession/shape, not client-proposed identity.
    // The native join uses the original reservation start; no reset of the
    // absolute portable admission budget at this second phase.
    JoinResult admit(const PeerPossession& actual,topology::Registry registry,const JoinExpectation& expected,
                     const PawnAdmission& shape,std::vector<Event>& events,Clock::time_point now=Clock::now()){
        if(!runtimeValid()||clock_.structuralOccupied()||membership_.phase()!=MembershipPhase::HostOnly||!pendingLive(now)||pending_->native||
           actual.connection!=pending_->connection||!fresh(actual))return JoinResult::Rejected;
        const Participant p{logicalPlayer_,pending_->generation,shape.key,shape.radius,shape.halfHeight,shape.mass};
        controllerHigh_=actual.controller;stateHigh_=actual.playerState;pawnHigh_=actual.pawn;
        const auto result=JoinAdmission::admitNativeBoundary(membership_,runtime_,clock_,removal_,std::move(registry),
            expected,p,shape,events,pending_->started);
        if(result==JoinResult::Admitted)pending_->native=Bound{actual,p};
        else pending_.reset();
        return result;
    }
    std::optional<wire::Packet> offer(const PeerPossession& actual,topology::Registry registry,uint64_t serial,
                                      Clock::time_point now=Clock::now()){
        if(!pendingIdentity(actual,now))return {};
        return JoinAdmission::offer(membership_,runtime_,clock_,std::move(registry),serial,now);
    }
    std::optional<wire::Packet> retry(const PeerPossession& actual,topology::Registry registry,uint64_t refused,uint64_t next,
                                      Clock::time_point now=Clock::now()){
        auto id=pendingIdentity(actual,now);if(!id)return {};
        return JoinAdmission::retryOffer(membership_,runtime_,clock_,std::move(registry),*id,refused,next,now);
    }
    template<class Prepare> bool offerPrepared(const PeerPossession& actual,topology::Registry registry,uint64_t serial,
            Prepare&& prepare,Clock::time_point now=Clock::now()){
        return pendingIdentity(actual,now)&&bool(JoinAdmission::offerPrepared(membership_,runtime_,clock_,
            std::move(registry),serial,std::forward<Prepare>(prepare),now));
    }
    template<class Prepare> bool retryPrepared(const PeerPossession& actual,topology::Registry registry,uint64_t refused,uint64_t next,
            Prepare&& prepare,Clock::time_point now=Clock::now()){
        auto id=pendingIdentity(actual,now);
        return id&&bool(JoinAdmission::retryPrepared(membership_,runtime_,clock_,std::move(registry),*id,refused,next,
            std::forward<Prepare>(prepare),now));
    }
    bool install(const PeerPossession& actual,topology::Registry registry,uint64_t serial,uint64_t tx,Clock::time_point now=Clock::now()){
        auto id=pendingIdentity(actual,now);if(!id)return false;
        if(!JoinAdmission::finalize(membership_,runtime_,clock_,removal_,std::move(registry),{*id,serial,tx},now))return false;
        active_=pending_->native;active_->activationFrame=clock_.tick();pending_.reset();return true;
    }
    // Exact trusted connection logout/cancel. Before native admission this
    // consumes only the reservation. After it, use the existing native retire
    // path, never delete an actor or create a solver here.
    bool cancel(const PeerConnection& actual){
        if(!runtimeValid()||!pending_||actual!=pending_->connection)return false;
        if(pending_->native){
            if(!JoinAdmission::cancel(membership_,runtime_,clock_,identity(pending_->native->participant)))return false;
        }else if(membership_.phase()!=MembershipPhase::HostOnly)return false;
        pending_.reset();return true;
    }
    PeerExpiry expire(Clock::time_point now=Clock::now()){
        if(!pending_)return PeerExpiry::Inactive;
        if(!runtimeValid())return PeerExpiry::Poisoned;
        if(pendingLive(now)||now<pending_->started)return PeerExpiry::Waiting;
        if(!pending_->native){
            if(membership_.phase()!=MembershipPhase::HostOnly)return PeerExpiry::Poisoned;
            pending_.reset();return PeerExpiry::ReservationExpired;
        }
        const auto result=JoinAdmission::expire(membership_,runtime_,clock_,now);
        if(result==JoinExpiry::Retiring){pending_.reset();return PeerExpiry::Retiring;}
        if(result==JoinExpiry::Waiting)return PeerExpiry::Waiting;
        pending_.reset();return PeerExpiry::Poisoned;
    }
};
}
