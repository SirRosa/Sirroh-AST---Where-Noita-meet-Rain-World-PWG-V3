// Proposed owner-side logical actor-binding projection. Portable only.
// No RPC/serialization/UPROPERTY change: v3 still maps raw UE IDs and
// cannot silently adopt this meaning. Independently replicated server
// actor bindings must be observed before constructing a new replica.
// Native handles, principal, proof and channel incarnations stay server-only.
#pragma once
#include "J3RemovalAuthority32.h"
#include <limits>
namespace d32::terrain::j3 {
inline constexpr uint64_t ProjectionIdMax=uint64_t((std::numeric_limits<int32_t>::max)());
inline constexpr uint64_t ProjectionKeyMax=uint64_t((std::numeric_limits<int64_t>::max)());
enum class ActorAdmissionStage:uint8_t{Dormant,Active};
struct MemberProjection {
    int32_t player=0,generation=0;
    int64_t capsule=0;
    bool valid()const noexcept{return player>0&&generation>0&&capsule>0;}
    bool operator==(const MemberProjection&)const=default;
};
inline std::optional<MemberProjection> projectMember(const RemovalIdentity& id){
    if(!id.player||id.player>ProjectionIdMax||!id.generation||id.generation>ProjectionIdMax||
       !id.capsule.epoch||id.capsule.epoch>ProjectionIdMax||!id.capsule.id||id.capsule.id>ProjectionKeyMax)return {};
    return MemberProjection{int32_t(id.player),int32_t(id.generation),int64_t(id.capsule.id)};
}
struct AdmissionProjection {
    int32_t domainEpoch=0;
    // Explicit roles; not inferred from order, UE IDs or recipient-supplied values.
    MemberProjection host,remote;
    ActorAdmissionStage remoteStage=ActorAdmissionStage::Dormant;
    uint64_t activationFrame=0; // last dormant common frame; require a later actual NP frame
    bool valid()const noexcept{
        return domainEpoch>0&&host.valid()&&remote.valid()&&host.player!=remote.player&&host.capsule!=remote.capsule&&
            ((remoteStage==ActorAdmissionStage::Dormant&&!activationFrame)||
             (remoteStage==ActorAdmissionStage::Active&&activationFrame&&activationFrame<ProjectionIdMax));
    }
    bool operator==(const AdmissionProjection&)const=default;
};
inline std::optional<AdmissionProjection> projectAdmission(const RemovalIdentity& host,const RemovalIdentity& remote,
                                                           ActorAdmissionStage stage,uint64_t activationFrame=0){
    auto h=projectMember(host),r=projectMember(remote);
    if(!h||!r||host.capsule.epoch!=remote.capsule.epoch)return {};
    AdmissionProjection out{int32_t(host.capsule.epoch),*h,*r,stage,activationFrame};
    return out.valid()?std::optional<AdmissionProjection>(out):std::nullopt;
}
template<class Handle> struct ActorBindingObservation {
    int32_t epoch=0;
    MemberProjection binding;
    ActorAdmissionStage stage=ActorAdmissionStage::Dormant;
    Handle playerState,pawn;
    bool local=false;
    bool valid()const noexcept{
        return epoch>0&&binding.valid()&&playerState.valid()&&pawn.valid()&&playerState!=pawn&&
               (stage==ActorAdmissionStage::Dormant||stage==ActorAdmissionStage::Active);
    }
    bool operator==(const ActorBindingObservation&)const=default;
};
// Actual replicated server binding tuple and local actor handles, sourced
// independently of the admission packet and NP physics receipt. Not an
// authentication assertion, render witness or permission to move.
template<class Handle> struct ClientAdmissionWitness {
    ActorBindingObservation<Handle> host,remote;
    uint64_t remoteActivationFrame=0; // independently observed replicated owner binding
    bool matches(const AdmissionProjection& p)const noexcept{
        return p.valid()&&host.valid()&&remote.valid()&&host.epoch==p.domainEpoch&&remote.epoch==p.domainEpoch&&
            host.binding==p.host&&remote.binding==p.remote&&host.stage==ActorAdmissionStage::Active&&
            remote.stage==p.remoteStage&&remoteActivationFrame==p.activationFrame&&!host.local&&remote.local&&host.playerState!=remote.playerState&&
            host.playerState!=remote.pawn&&host.pawn!=remote.playerState&&host.pawn!=remote.pawn;
    }
    // A dormant-to-active transition can retain only the same actual actors
    // and exact binding tuple. A different generation or actor needs a NEW
    // replica. Active does not satisfy field installation or real NP alignment.
    bool sameActors(const ClientAdmissionWitness& actual)const noexcept{
        return host.epoch==actual.host.epoch&&remote.epoch==actual.remote.epoch&&
            host.binding==actual.host.binding&&remote.binding==actual.remote.binding&&
            host.playerState==actual.host.playerState&&host.pawn==actual.host.pawn&&
            remote.playerState==actual.remote.playerState&&remote.pawn==actual.remote.pawn&&
            host.local==actual.host.local&&remote.local==actual.remote.local;
    }
    bool acceptsActivation(const AdmissionProjection& before,const AdmissionProjection& after,
                           const ClientAdmissionWitness& actual)const noexcept{
        return before.remoteStage==ActorAdmissionStage::Dormant&&after.remoteStage==ActorAdmissionStage::Active&&
            before.domainEpoch==after.domainEpoch&&before.host==after.host&&before.remote==after.remote&&
            matches(before)&&actual.matches(after)&&sameActors(actual);
    }
};
}
