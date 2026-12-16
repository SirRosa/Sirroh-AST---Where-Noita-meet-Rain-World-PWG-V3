// A2: one passive handoff record carried by the existing server admission
// owner. No principal allocation, membership/physics reservation or wire RPC.
#pragma once
#include "J3DeveloperGrants32.h"
#include "J3NativeRegistry32.h"
namespace d32::terrain::j3::developer {
enum class LoginStage:uint8_t { Reserved,Controller,Attached,Published,Cancelled };
enum class LoginMode:uint8_t { InitialPair,LiveDomain };
inline constexpr auto LoginSpawnBudget=std::chrono::seconds(30);
template<class Handle> class LoginHandoff final {
    const Ticket<Handle> ticket_;
    const PeerConnection reservation_;
    const LoginMode mode_;
    const uint64_t logicalSerial_,generation_;
    const Clock::time_point deadline_;
    LoginStage stage_=LoginStage::Reserved;
    std::optional<Handle> controller_;
    std::optional<NativeObjects<Handle>> objects_;
    std::optional<PeerPossession> possession_;
    bool handedToOwner_=false;
    bool same(const PeerConnection& reservation,const Handle& channel)const noexcept{
        return reservation==reservation_&&channel==ticket_.channel;
    }
    bool live(Clock::time_point now)const noexcept{
        return now<deadline_&&now>=deadline_-LoginSpawnBudget;
    }
public:
    // The logical serial/generation are from the existing owner reservation,
    // or initial bootstrap's reserved native connection incarnation; no new
    // serial or pawn generation is minted by this carrier.
    LoginHandoff(Ticket<Handle> t,PeerConnection reservation,LoginMode mode,
                 uint64_t logicalSerial,uint64_t generation,Clock::time_point now):
        ticket_(std::move(t)),reservation_(reservation),mode_(mode),
        logicalSerial_(logicalSerial),generation_(generation),deadline_(now+LoginSpawnBudget){
        if(ticket_.source!=Source::Developer||!ticket_.scope.valid()||!ticket_.channel.valid()||
           !reservation_.valid()||reservation_.epoch!=ticket_.scope.domainEpoch||
           reservation_.principal!=ticket_.principal||!logicalSerial_||!generation_||
           (mode_==LoginMode::InitialPair&&(ticket_.kind!=Kind::JoinNew||
              logicalSerial_!=reservation_.incarnation))||
           (ticket_.kind==Kind::ReconnectExisting&&mode_!=LoginMode::LiveDomain))
            throw std::invalid_argument("GP050 A2 exact owner reservation");
    }
    LoginHandoff(const LoginHandoff&)=delete;
    LoginHandoff& operator=(const LoginHandoff&)=delete;
    const Ticket<Handle>& ticket()const noexcept{return ticket_;}
    const PeerConnection& reservation()const noexcept{return reservation_;}
    LoginMode mode()const noexcept{return mode_;}
    uint64_t logicalSerial()const noexcept{return logicalSerial_;}
    uint64_t generation()const noexcept{return generation_;}
    LoginStage stage()const noexcept{return stage_;}
    const std::optional<Handle>& controller()const noexcept{return controller_;}
    const std::optional<NativeObjects<Handle>>& objects()const noexcept{return objects_;}
    const std::optional<PeerPossession>& possession()const noexcept{return possession_;}
    bool exactChannel(const Handle& channel)const noexcept{return ticket_.channel==channel;}
    bool spawnExpired(Clock::time_point now)const noexcept{
        return (stage_==LoginStage::Reserved||stage_==LoginStage::Controller)&&!live(now);
    }
    bool recordController(const PeerConnection& reservation,const Handle& channel,const Handle& controller,
                          Clock::time_point now)noexcept{
        if(stage_!=LoginStage::Reserved||!same(reservation,channel)||!live(now)||
           !channel.valid()||!controller.valid()||channel==controller)return false;
        controller_=controller;stage_=LoginStage::Controller;return true;
    }
    bool spawnAllowed(const Handle& channel,const Handle& controller,Clock::time_point now)const noexcept{
        return stage_==LoginStage::Controller&&exactChannel(channel)&&controller_&&*controller_==controller&&
            channel.valid()&&controller.valid()&&live(now);
    }
    // Actual registry.attach is done once by the caller before this record is
    // advanced. If attach or grant.consume fails, cancel exact owner reservation.
    bool recordAttachment(const PeerConnection& reservation,const NativeObjects<Handle>& actual,
                          const PeerPossession& proof,Clock::time_point now)noexcept{
        if(!spawnAllowed(actual.connection,actual.controller,now)||!same(reservation,actual.connection)||
           !actual.valid()||!proof.valid()||proof.connection!=reservation_||
           (ticket_.kind==Kind::ReconnectExisting&&proof.pawn<=ticket_.previousPawnGeneration))return false;
        objects_=actual;possession_=proof;stage_=LoginStage::Attached;return true;
    }
    // The sole existing runtime adopts the same row and generation. No
    // second reserve. The carrier still holds it for exact cancellation.
    bool handToOwner(const PeerConnection& reservation,const NativeObjects<Handle>& actual)noexcept{
        if(stage_!=LoginStage::Attached||handedToOwner_||!same(reservation,actual.connection)||
           !actual.valid()||!objects_||*objects_!=actual)return false;
        handedToOwner_=true;return true;
    }
    bool ownerHasReservation()const noexcept{return handedToOwner_;}
    bool pendingActivation(const PeerConnection& reservation,const NativeObjects<Handle>& actual)const noexcept{
        return stage_==LoginStage::Attached&&handedToOwner_&&same(reservation,actual.connection)&&
            actual.valid()&&objects_&&*objects_==actual;
    }
    // The actual owner calls this after its independently verified K50-B
    // barrier and grant liveness checks. Never from RPC data/Ready alone.
    bool published(const PeerConnection& reservation,const NativeObjects<Handle>& actual)noexcept{
        if(!pendingActivation(reservation,actual))return false;
        stage_=LoginStage::Published;return true;
    }
    // Cancellation is marked only after the actual owner's cleanup has
    // accepted the exact reservation. Caller can retry a busy owner boundary
    // without accidentally cancelling the successor. A published row must
    // go through normal owner retirement, not pre-activation cancellation.
    bool cancel(const PeerConnection& reservation,const Handle& channel)noexcept{
        if(!same(reservation,channel)||stage_==LoginStage::Cancelled||stage_==LoginStage::Published)return false;
        stage_=LoginStage::Cancelled;return true;
    }
};
}
