// Native admission prerequisite for a future authenticated J3 rejoin.
// This is NOT a connection or input admission path. Current UE login stays
// closed after activation; the owner must later atomically bind the new roster,
// removal ledger, actual AST possession, client field and NP resume barrier.
// Only portable changed-risk tests invoke this candidate.
#pragma once
#include "J3Membership32.h"
#include "J3RemovalAuthority32.h"
namespace d32::terrain::j3 {
struct JoinExpectation {
    j::BoundLease bound;
    uint64_t frame=0,revision=0,high=0;
};
enum class JoinResult {Rejected,NativeRejected,Admitted,Poisoned};
enum class JoinExpiry {Inactive,Waiting,Retiring,Poisoned};
// Owner-side context obtained from an authenticated existing install ACK,
// not a new client-asserted player/geometry/pose field or wire protocol.
struct JoinInstallAck {
    RemovalIdentity authenticated;
    uint64_t serial=0,transaction=0;
};
class JoinAdmission final{
    using Clock=std::chrono::steady_clock;
    // Portable future owner policy, not a production UE timeout grant.
    // The full admission has one absolute deadline, never extended by retries.
    static constexpr auto JoinBudget=std::chrono::seconds(30);
    static constexpr uint8_t MaxRetries=2;
    static bool ownsPending(const Membership& m,const RemovalIdentity& id)noexcept{
        if(m.phase_!=MembershipPhase::Joining||!m.joining_)return false;
        const auto& p=m.joining_->participant;
        return id.player==p.player&&id.generation==p.generation&&id.capsule==p.capsule;
    }
    static bool inTime(const Membership& m,Clock::time_point now)noexcept{
        return m.phase_==MembershipPhase::Joining&&m.joining_&&now<m.joining_->deadline;
    }
    // Conservative fixed J3 fixture clearance: require a half-centimetre
    // margin (the native penetration threshold) and known resident owners.
    // Test the whole rounded capsule against canonical solid cells, not
    // merely the one-sided contour (which cannot detect deep burial).
    static bool clearField(const j::BoundLease& bound,const PawnAdmission& a){
        auto closure=GeometryClosure::deriveVerified(bound);
        if(!closure)return false;
        const auto& id=bound->id.content;
        const auto& root=bound->finalRoot;
        const auto& cfg=root->config();
        if(cfg.side!=128||cfg.cellCmNumerator!=10||cfg.cellCmDenominator!=1||
           id.origin.chunk!=f::Key{0,0})return false;
        for(int x=-1;x<=0;++x){
            f::Key key{x,0};
            const auto it=root->chunks().find(key);
            if(it==root->chunks().end()||!root->derivedReady(key)||
               std::none_of(bound->source->owners.begin(),bound->source->owners.end(),
                   [&](const auto& owner){return owner.key==key&&owner.owner==it->second->stamp();}))return false;
        }
        const double x=a.position.x,z=a.position.z,h=double(a.halfHeight)-a.radius;
        const double r=double(a.radius)+.5;
        const int64_t loX=int64_t(std::floor((x-r)/10)),hiX=int64_t(std::floor((x+r)/10));
        const int64_t loZ=int64_t(std::floor((z-h-r)/10)),hiZ=int64_t(std::floor((z+h+r)/10));
        // Only the two actual derived owners, never the surrounding halo.
        if(loX< -128||hiX>=128||loZ<0||hiZ>=128||loX>hiX||loZ>hiZ)return false;
        for(int64_t iz=loZ;iz<=hiZ;++iz)for(int64_t ix=loX;ix<=hiX;++ix){
            const double dx=std::max({10*double(ix)-x,0.0,x-10*double(ix+1)});
            const double dz=std::max({10*double(iz)-(z+h),0.0,(z-h)-10*double(iz+1)});
            if(dx*dx+dz*dz>r*r)continue;
            const auto& chunk=root->chunks().at({ix<0?-1:0,0});
            const auto* material=root->registry().find(chunk->at(uint16_t(ix<0?ix+128:ix),uint16_t(iz)));
            if(!material||material->solid)return false;
        }
        return true;
    }
    static std::optional<wire::Packet> currentPair(const Membership& m,const JointRuntime& runtime,const Coordinator& clock,topology::Registry registry){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_)return {};
        const auto& pending=*m.joining_;const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
        if(!w||!b||!runtime.interactive()||runtime.busy()||!runtime.ownsClock(clock)||!clock.healthy()||
           b->bound!=pending.bound||w->tick()!=clock.tick()||w->tick()<=pending.frame||
           w->rev()!=pending.revision||w->highWater()!=pending.high||
           !clock.admissionPending(pending.participant.capsule)||w->valid(m.remote_.capsule))return {};
        const auto& used=clock.lastUsed();const auto key=pending.participant.capsule;
        const auto it=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==key;});
        if(it==used.end()||!it->missing||it->input!=Input{key,0,0,false})return {};
        auto receipt=runtime.capture(std::move(registry),pending.participant.player);
        if(!receipt||!matchesRoster(receipt->seed,Roster{m.host_,pending.participant},pending.participant.player))return {};
        return receipt;
    }
public:
    static constexpr auto budget()noexcept{return JoinBudget;}
    // The authoritative caller supplies exact actual actor identity/pose,
    // never a client-asserted transform. This prerequisite has no UE caller.
    static std::optional<JoinExpectation> expect(const JointRuntime& runtime){
        const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
        if(!w||!b||!runtime.interactive()||runtime.busy())return {};
        return JoinExpectation{b->bound,w->tick(),w->rev(),w->highWater()};
    }
    static bool verifyNativeExpectation(const Membership& membership,const JointRuntime& runtime,const Coordinator& clock,
                       topology::Registry registry,const JoinExpectation& expected,const Participant& incoming,const PawnAdmission& a){
        try{
            const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
            const auto& host=membership.host();const auto& retired=membership.remote();
            if(membership.phase()!=MembershipPhase::HostOnly||!w||!b||!runtime.healthy()||
               !runtime.interactive()||runtime.busy()||!clock.topologyStable()||!runtime.ownsClock(clock)||
               expected.bound!=b->bound||expected.frame!=w->tick()||expected.revision!=w->rev()||
               expected.high!=w->highWater()||clock.tick()!=w->tick()||
               !w->bindingValid(host.capsule)||w->valid(retired.capsule)||
               !incoming.player||!incoming.generation||incoming.player==host.player||
               incoming.player!=retired.player||incoming.generation<=retired.generation||
               incoming.capsule!=a.key||a.key.epoch!=host.capsule.epoch||
               expected.high>=UINT64_MAX-1||a.key.id!=expected.high+1||
               incoming.radius!=a.radius||incoming.half!=a.halfHeight||incoming.mass!=a.mass||
               !topology::bounded(a.position)||!topology::bounded(a.velocity)||
               !std::isfinite(a.radius)||!std::isfinite(a.halfHeight)||!std::isfinite(a.mass)||
               a.radius<1||a.halfHeight-a.radius<1||a.halfHeight>1000||a.mass<=0||a.mass>500)return false;
            auto current=runtime.capture(std::move(registry),host.player);
            if(!current||current->seed.frame!=expected.frame||current->seed.revision!=expected.revision||
               current->seed.high!=expected.high||current->seed.nativeOrigin!=clock.origin()||
               !matchesParticipants(current->seed,std::span<const Participant>(&host,1),host.player))return false;
            return clearField(expected.bound,a);
        }catch(...){return false;}
    }
    // Synchronous native boundary ONLY. Never expose a permit or cache it
    // across a step. Ordinary native join still rejects chains. Successful
    // callers must complete a coherent membership/NP handoff before exposing
    // gameplay; existing production fixed-member gates deliberately stay shut.
    static JoinResult admitNativeBoundary(Membership& membership,JointRuntime& runtime,Coordinator& clock,RemovalAuthority& removal,
            topology::Registry registry,const JoinExpectation& expected,const Participant& incoming,const PawnAdmission& a,
            std::vector<Event>& events,Clock::time_point now=Clock::now()){
        if(&removal.runtime_!=&runtime||!verifyNativeExpectation(membership,runtime,clock,registry,expected,incoming,a)||
           !removal.reserveJoin(incoming,std::move(registry)))return JoinResult::Rejected;
        const auto* w=runtime.authorityWorld();
        if(!w)return JoinResult::Rejected;
        TerrainJoinPermit permit(*w,expected.frame,expected.revision,expected.high,a);
        if(!clock.join(a,events,&permit)){
            removal.joining_.reset();return clock.healthy()?JoinResult::NativeRejected:JoinResult::Poisoned;
        }
        if(!w->bindingValid(a.key)||w->valid(membership.remote().capsule)||w->tick()!=expected.frame||
           w->rev()<=expected.revision||w->highWater()!=a.key.id||runtime.bundle()->bound!=expected.bound){
            runtime.stop();return JoinResult::Poisoned;
        }
        // Native existence is not permission to send movement. The common
        // Coordinator marks this exact key dormant, and the old removal
        // authority slot remains retired until finalize().
        membership.joining_=Membership::PendingJoin{incoming,expected.bound,expected.frame,w->rev(),w->highWater(),0,0,0,now+JoinBudget};
        membership.phase_=MembershipPhase::Joining;
        return JoinResult::Admitted;
    }
    // Existing owner transport would use this exact common-frame packet
    // alongside the full snapshot. The current portable prerequisite has no UE RPC
    // caller; the owner transport must authenticate all retry/install requests.
    template<class Prepare> static std::optional<wire::Packet> offerPrepared(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,uint64_t serial,Prepare&& prepare,Clock::time_point now=Clock::now()){
        if(!serial||!inTime(m,now)||m.joining_->serial)return {};
        auto receipt=currentPair(m,runtime,clock,std::move(registry));
        if(!receipt||!prepare(*receipt))return {};
        m.joining_->serial=serial;m.joining_->offeredFrame=receipt->seed.frame;return receipt;
    }
    static std::optional<wire::Packet> offer(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,uint64_t serial,Clock::time_point now=Clock::now()){
        return offerPrepared(m,runtime,clock,std::move(registry),serial,[](const wire::Packet&){return true;},now);
    }
    // Explicit recovery of the current uninstalled offer. Old serials cannot
    // activate or reset the budget. The server chooses exactly the next serial.
    // The identity is derived by the future owner channel, never by wire data.
    template<class Prepare> static std::optional<wire::Packet> retryPrepared(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,const RemovalIdentity& authenticated,uint64_t refusedSerial,uint64_t nextSerial,
            Prepare&& prepare,Clock::time_point now=Clock::now()){
        if(!inTime(m,now)||!ownsPending(m,authenticated))return {};
        auto& pending=*m.joining_;
        if(!refusedSerial||refusedSerial!=pending.serial||pending.serial==UINT64_MAX||
           nextSerial!=pending.serial+1||pending.retries>=MaxRetries)return {};
        auto receipt=currentPair(m,runtime,clock,std::move(registry));
        if(!receipt||receipt->seed.frame<pending.offeredFrame||!prepare(*receipt))return {};
        ++pending.retries;pending.serial=nextSerial;pending.offeredFrame=receipt->seed.frame;
        return receipt;
    }
    static std::optional<wire::Packet> retryOffer(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,const RemovalIdentity& authenticated,uint64_t refusedSerial,uint64_t nextSerial,
            Clock::time_point now=Clock::now()){
        return retryPrepared(m,runtime,clock,std::move(registry),authenticated,refusedSerial,nextSerial,
            [](const wire::Packet&){return true;},now);
    }
    // ACK is only authenticated owner-channel pacing evidence. The client
    // still independently requires the measured display and fresh real NP
    // alignment. Preserve the single existing removal ledger and high-water.
    static bool finalize(Membership& m,JointRuntime& runtime,Coordinator& clock,RemovalAuthority& removal,
                         topology::Registry registry,const JoinInstallAck& ack,Clock::time_point now=Clock::now()){
        if(!inTime(m,now)||!ownsPending(m,ack.authenticated)||&removal.runtime_!=&runtime)return false;
        const auto p=m.joining_->participant;const auto& id=ack.authenticated;
        if(!m.joining_->serial||ack.serial!=m.joining_->serial||
           ack.transaction!=m.joining_->bound->id.content.nextTx||
           id.player!=p.player||id.generation!=p.generation||id.capsule!=p.capsule)return false;
        auto actual=currentPair(m,runtime,clock,registry);
        if(!actual||actual->seed.frame<m.joining_->offeredFrame)return false;
        if(!removal.rebind(p,std::move(registry)))return false;
        if(!clock.activateJoined(p.capsule)){
            removal.closed_=true;m.close();runtime.stop();return false;
        }
        m.remote_=p;m.joining_.reset();m.phase_=MembershipPhase::Pair;return true;
    }
    // Cancellation before activation: retire the dormant native capsule on
    // the same clock, preserve the old removal ledger and advance the logical
    // generation tombstone even though this attempt never became interactive.
    static bool cancel(Membership& m,JointRuntime& runtime,Coordinator& clock,const RemovalIdentity& id){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_||!runtime.ownsClock(clock))return false;
        const auto p=m.joining_->participant;const auto* w=runtime.authorityWorld();
        if(!w||!clock.healthy()||id.player!=p.player||id.generation!=p.generation||id.capsule!=p.capsule||
           !clock.admissionPending(p.capsule)||!w->bindingValid(p.capsule)||!w->bindingValid(m.host_.capsule)||
           !runtime.cancelForMembership()||!clock.queueRetire(p.capsule))return false;
        m.before_=clock.tick();m.revision_=w->rev();m.high_=w->highWater();
        m.remote_=p;m.joining_.reset();m.phase_=MembershipPhase::Departing;return true;
    }
    // Owner watchdog: no peer cooperation needed. It only queues retirement
    // on the existing clock; the normal membership boundary must finish it.
    // A caller must use the runtime's actual Coordinator.
    static JoinExpiry expire(Membership& m,JointRuntime& runtime,Coordinator& clock,Clock::time_point now=Clock::now()){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_)return JoinExpiry::Inactive;
        if(!runtime.ownsClock(clock))return JoinExpiry::Poisoned;
        if(now<m.joining_->deadline)return JoinExpiry::Waiting;
        const auto p=m.joining_->participant;
        if(cancel(m,runtime,clock,{p.player,p.generation,p.capsule}))return JoinExpiry::Retiring;
        m.close();runtime.stop();return JoinExpiry::Poisoned;
    }
};
}
