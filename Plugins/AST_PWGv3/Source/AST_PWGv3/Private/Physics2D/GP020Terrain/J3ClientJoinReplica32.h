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
    bool observed(const Witness& actual,const Roster& roster)const noexcept{
        return !closed_&&actual.matches(projection_)&&pins_.sameActors(actual)&&rosterMatches(roster);
    }
    bool active(const Witness& actual,const Roster& roster)const noexcept{
        return projection_.remoteStage==ActorAdmissionStage::Active&&observed(actual,roster);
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
        return replica_.stage(std::move(verified),receipt,roster);
    }
    j::Code pump(const Witness& actual,const Roster& roster){
        if(!observed(actual,roster))return j::Code::Stale;
        return replica_.pump(roster);
    }
    bool presentationReady(const Witness& actual,const Roster& roster)const noexcept{
        return observed(actual,roster)&&replica_.presentationReady();
    }
    j::BoundLease bound()const noexcept{return replica_.committedBound();}
    bool activate(const AdmissionProjection& next,const Witness& actual,const Roster& roster){
        if(closed_||projection_.remoteStage!=ActorAdmissionStage::Dormant||!rosterMatches(roster)||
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
    bool interactive(const Witness& actual,const Roster& roster)const noexcept{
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
