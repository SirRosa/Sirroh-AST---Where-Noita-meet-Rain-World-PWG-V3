// Rejoin-specific client gate around the existing single ClientReplica.
// No new physics domain, NP clock or wire. All Witness observations must be
// independently obtained from actual replicated owner bindings and actors.
// The caller of alignAuthority must still verify actual Mover/NP frame/pose
// as in the existing adapter; portable tests exercise the lower-level seam.
#pragma once
#include "J3AdmissionProjection32.h"
#include "J3ReplicaDomain32.h"
namespace d32::terrain::j3 {
template<class Handle> class ClientJoinReplica final {
    using Witness=ClientAdmissionWitness<Handle>;
    AdmissionProjection projection_;
    const Witness pins_;
    ClientReplica replica_;
    std::optional<Roster> shapePins_;
    bool closed_=false;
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
    bool actorBoundary(const Witness& actual,const Roster& roster)noexcept{
        if(closed_)return false;
        if(!actual.host.valid()||!actual.remote.valid()||!pins_.sameActors(actual)||
           !rosterMatches(roster)||!shapeMatches(roster)){
            closeMembership();return false;
        }
        return true;
    }
    bool observed(const Witness& actual,const Roster& roster)noexcept{
        if(!actorBoundary(actual,roster))return false;
        if(actual.matches(projection_))return true;
        // A valid active observation may arrive before its separate
        // activation call. Wait, without exposing dormant gameplay.
        if(projection_.remoteStage==ActorAdmissionStage::Dormant&&actual.remote.stage==ActorAdmissionStage::Active)return false;
        // A committed active binding cannot regress or change its floor.
        if(projection_.remoteStage==ActorAdmissionStage::Active)closeMembership();
        return false;
    }
    bool active(const Witness& actual,const Roster& roster)noexcept{
        return observed(actual,roster)&&projection_.remoteStage==ActorAdmissionStage::Active;
    }
public:
    ClientJoinReplica(AdmissionProjection dormant,const Witness& actual,std::unique_ptr<f::a2::J1RenderOwner> renderer,bool portableMock=false):
        projection_(dormant),pins_(actual),replica_(uint64_t(dormant.remote.player),std::move(renderer),portableMock,true){
        if(dormant.remoteStage!=ActorAdmissionStage::Dormant||!actual.matches(dormant))
            throw std::invalid_argument("J3 actual dormant actor binding");
    }
    ClientJoinReplica(const ClientJoinReplica&)=delete;
    ClientJoinReplica& operator=(const ClientJoinReplica&)=delete;
    ClientJoinReplica(ClientJoinReplica&&)=delete;
    ClientJoinReplica& operator=(ClientJoinReplica&&)=delete;
    void closeMembership()noexcept{closed_=true;replica_.suspend();}
    j::Code stage(f::a2::J3FieldCodec::Lease verified,std::span<const uint8_t> receipt,const Witness& actual,const Roster& roster){
        if(!observed(actual,roster))return j::Code::Stale;
        auto p=wire::decode(receipt);
        if(!p||!npSeedFits(p->seed,1))return j::Code::Invalid;
        const auto result=replica_.stage(std::move(verified),receipt,roster);
        if(result==j::Code::Pending&&!shapePins_)shapePins_=roster;
        return result;
    }
    j::Code pump(const Witness& actual,const Roster& roster){
        if(!observed(actual,roster))return j::Code::Stale;
        return replica_.pump(roster);
    }
    bool presentationReady(const Witness& actual,const Roster& roster)noexcept{
        return observed(actual,roster)&&replica_.presentationReady();
    }
    j::BoundLease bound()const noexcept{return replica_.committedBound();}
    bool activate(const AdmissionProjection& next,const Witness& actual,const Roster& roster){
        if(!actorBoundary(actual,roster)||projection_.remoteStage!=ActorAdmissionStage::Dormant||
           !replica_.presentationReady()||next.activationFrame<replica_.confirmedFrame()||
           !pins_.acceptsActivation(projection_,next,actual))return false;
        projection_=next;return true;
    }
    bool alignAuthority(std::span<const uint8_t> bytes,const Witness& actual,const Roster& roster){
        if(!active(actual,roster)||!replica_.presentationReady())return false;
        auto p=wire::decode(bytes);
        if(!p||p->seed.frame<=projection_.activationFrame||!npSeedFits(p->seed,1))return false;
        return replica_.alignAuthority(bytes,roster);
    }
    bool interactive(const Witness& actual,const Roster& roster)noexcept{
        return active(actual,roster)&&replica_.interactive();
    }
    const topology::Seed* gameplay(const Witness& actual,const Roster& roster){
        return interactive(actual,roster)?replica_.gameplay(roster):nullptr;
    }
    bool advance(const Input& input,const Witness& actual,const Roster& roster){
        const auto* current=gameplay(actual,roster);
        return current&&npSeedFits(*current,1)&&replica_.advance(input,roster);
    }
    bool alignExact(std::span<const uint8_t> bytes,const Witness& actual,const Roster& roster){
        if(!interactive(actual,roster))return false;
        auto p=wire::decode(bytes);
        return p&&p->seed.frame>projection_.activationFrame&&replica_.alignExact(bytes,roster);
    }
    bool restore(uint64_t frame,const wire::GeometryStamp& stamp,const Witness& actual,const Roster& roster){
        return interactive(actual,roster)&&frame>projection_.activationFrame&&replica_.restore(frame,stamp,roster);
    }
    bool confirmExact(std::span<const uint8_t> bytes,const Witness& actual,const Roster& roster){
        if(!interactive(actual,roster))return false;
        auto p=wire::decode(bytes);
        return p&&p->seed.frame>projection_.activationFrame&&replica_.confirmExact(bytes,roster);
    }
    ContactView ground(Key key,const Witness& actual,const Roster& roster){
        return interactive(actual,roster)?replica_.ground(key,roster):ContactView{};
    }
};
}
