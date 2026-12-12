// Authority-owned fixed-pilot lifecycle. UE remains one-way; future join
// prerequisite is invoked only by the explicit owner-side JoinAdmission.
// Only the admitted remote member may retire; host identity and the sole
// Coordinator, canonical field, geometry lease and clock survive.
#pragma once
#include "J3ClientDomain32.h"
#include "J3ProductJoinPin32.h"
#include "J3GP050JoinTransport32.h"
#include "JointRuntime32.h"
#include <chrono>
namespace d32::terrain::j3 {
enum class MembershipPhase{Pair,Departing,HostOnly,Joining,Closed};
// PREPARED is deliberately NOT a solver member or MembershipPhase::Joining.
 // A fresh attempt serial and generation survive cancellation as watermarks.
struct PreparedAdmission {
    Participant participant;
    j::BoundLease bound;
    uint64_t serial=0,revision=0,high=0;
    std::chrono::steady_clock::time_point deadline{};
};
class Membership final{
    friend class JoinAdmission;
    friend class JoinTransfer; // read-only Attached dormant-offer preparation
    Participant host_,remote_;
    struct PendingJoin{
        Participant participant;
        j::BoundLease bound;
        uint64_t frame=0,revision=0,high=0,serial=0,offeredFrame=0;
        uint8_t retries=0;
        std::chrono::steady_clock::time_point deadline{};
        // PREPARED reservation serial is distinct from legacy transfer serial.
        uint64_t reservationSerial=0;
    };
    std::optional<PendingJoin> joining_;
    std::optional<PreparedAdmission> prepared_;
    std::optional<ProductJoinPin> productReserved_;
    std::optional<PeerPossession> productPossession_;
    // Same owner, same pair. After irreversible roster publication the
    // remote is still neutral in Coordinator until actual AP NP alignment.
    struct ProductPublication {
        gp050join::Pin transport;
        gp050join::Barrier barrier;
        const gp050join::Sender* sender=nullptr; // owned by existing runtime, retained until retirement or finish
        bool transmitted=false;
    };
    std::optional<ProductPublication> productPublication_;
    uint64_t preparedSerial_=0,preparedGeneration_=0;
    bool preparedConfirmed_=false;
    MembershipPhase phase_=MembershipPhase::Closed;
    uint64_t before_=0,revision_=0,high_=0;
public:
    Membership(Participant host,Participant remote):host_(host),remote_(remote){
        if(!host_.player||!remote_.player||!host_.generation||!remote_.generation||
           !host_.capsule.epoch||host_.capsule.epoch!=remote_.capsule.epoch||
           !host_.capsule.id||!remote_.capsule.id||host_.player==remote_.player||
           host_.capsule==remote_.capsule)throw std::invalid_argument("J3 member identity");
        phase_=MembershipPhase::Pair;
    }
    MembershipPhase phase()const noexcept{return phase_;}
    bool productPublishedPending()const noexcept{return productPublication_.has_value();}
    std::optional<uint64_t> departureFrame()const noexcept{
        return phase_==MembershipPhase::Departing?std::optional<uint64_t>(before_):std::nullopt;
    }
    const Participant& host()const noexcept{return host_;}
    const Participant& remote()const noexcept{return remote_;}
    bool isHost(uint64_t player,uint64_t generation,Key key)const noexcept{
        return player==host_.player&&generation==host_.generation&&key==host_.capsule;
    }
    bool isRemote(uint64_t player,uint64_t generation,Key key)const noexcept{
        return player==remote_.player&&generation==remote_.generation&&key==remote_.capsule;
    }
    bool begin(Coordinator& clock,JointRuntime& runtime,uint64_t player,uint64_t generation,Key key){
        if(!runtime.ownsClock(clock)||clock.structuralOccupied()||!isRemote(player,generation,key))return false;
        if(phase_==MembershipPhase::Departing||phase_==MembershipPhase::HostOnly)return true;
        const auto* w=runtime.authorityWorld();
        if(phase_!=MembershipPhase::Pair||!clock.healthy()||!w||w->tick()!=clock.tick()||
           !w->bindingValid(host_.capsule)||!w->bindingValid(remote_.capsule)||
           !runtime.cancelForMembership()||!clock.queueRetire(key))return false;
        before_=clock.tick();revision_=w->rev();high_=w->highWater();
        phase_=MembershipPhase::Departing;return true;
    }
    // Future authenticated native logout adapter must close the old peer
    // before invoking this owner transition. No Login/PreLogin entry here.
    bool beginAttached(Coordinator& clock,JointRuntime& runtime,uint64_t player,uint64_t generation,Key key){
        if(!runtime.ownsClock(clock)||!isRemote(player,generation,key)||phase_!=MembershipPhase::Pair)return false;
        const auto* w=runtime.authorityWorld();
        if(!w||!clock.healthy()||w->tick()!=clock.tick()||!runtime.queueAttachedDeparture(host_.capsule,remote_.capsule))return false;
        before_=clock.tick();revision_=w->rev();high_=w->highWater();
        phase_=MembershipPhase::Departing;return true;
    }
    bool finish(const Coordinator& clock,const JointRuntime& runtime){
        if(!runtime.ownsClock(clock)||phase_!=MembershipPhase::Departing)return false;
        const auto* w=runtime.authorityWorld();
        if(!clock.healthy()||!w||clock.tick()!=before_+1||w->tick()!=clock.tick()||
           w->rev()<=revision_||w->highWater()<high_||
           !w->bindingValid(host_.capsule)||w->valid(remote_.capsule)||
           clock.lastUsed().size()!=1||clock.lastUsed()[0].input.pawn!=host_.capsule){
            phase_=MembershipPhase::Closed;return false;
        }
        phase_=MembershipPhase::HostOnly;return true;
    }
    void close()noexcept{phase_=MembershipPhase::Closed;joining_.reset();prepared_.reset();productReserved_.reset();productPossession_.reset();productPublication_.reset();preparedConfirmed_=false;}
};
}
