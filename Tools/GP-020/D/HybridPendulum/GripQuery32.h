#pragma once
// H-owned semantic query projection. Not an AST admission service, action
// state machine, constraint, physical query collider, clock, or transport.
// Owner supplies the CURRENT independently authenticated committed receipt
// and actual profile; no query-derived receipt/roster may become authority.
#include "NativeCandidate/Presentation32.h"
namespace d32::hybrid {
struct GripKey {
    uint64_t group=0,generation=0,feature=0;
    Key payload{};
    uint8_t slot=0;
    bool operator==(const GripKey&)const=default;
};
struct GripObservation {
    GripKey key;
    CommittedIdentity identity;
    XZ local,position,pointVelocity;
};
// No user-supplied transform or owner ID. A semantic grip is a point on the
// existing centered uniform payload; both pose and velocity belong to the
// same actual common frame. No application of velocity to Mover here.
inline std::optional<GripObservation> observeGrip(const Descriptor& d,const topology::Seed& seed,
        const CommittedIdentity& current,topology::Assembly kind,const GripKey& requested){
    auto pair=projectCommitted(d,seed,current,kind);
    if(!pair||requested.slot>=2||
       requested!=GripKey{d.group,d.generation,d.feature,{d.epoch,d.first+2},requested.slot})return {};
    const auto& pose=pair->payload;
    const auto local=gripLocal(d)[requested.slot];
    // Published pose angle is the actual atan2 from World32::pose, not
    // requested initial angle. Exact trig reconstructs its presentation
    // orientation without applying b2MakeRot approximation a second time.
    const float c=std::cos(pose.angle),s=std::sin(pose.angle);
    const XZ offset{c*local.x-s*local.z,s*local.x+c*local.z};
    const XZ position{pose.p.x+offset.x,pose.p.z+offset.z};
    const XZ pointVelocity{pose.v.x-pose.omega*offset.z,pose.v.z+pose.omega*offset.x};
    if(!finite(position)||!finite(pointVelocity))return {};
    return GripObservation{requested,current,local,position,pointVelocity};
}

// Independent common-owner actor binding, never derive this from the
// untrusted physics packet or the query target. Geometry only; actual AST
// selection/trace/action authority remains the existing provider.
struct GripActorWitness {uint64_t epoch=0,player=0,generation=0;Key capsule{};};
struct GripSelectionReview {GripObservation grip;GripActorWitness actor;float capsuleDistanceCm=0;};
inline std::optional<GripSelectionReview> reviewGripSelection(const Descriptor& d,const topology::Seed& seed,
        const CommittedIdentity& current,topology::Assembly kind,const GripKey& requested,
        const GripActorWitness& actual){
    if(!actual.player||!actual.generation||actual.epoch!=current.epoch||actual.player!=current.recipient||
       actual.capsule.epoch!=current.epoch||!actual.capsule.id)return {};
    const auto member=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& m){return m.player==actual.player;});
    if(member==seed.members.end()||member->generation!=actual.generation||member->capsule!=actual.capsule||member->rig)return {};
    auto point=observeGrip(d,seed,current,kind,requested);
    if(!point)return {};
    const auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==actual.capsule;});
    if(body==seed.bodies.end()||body->shape!=topology::Shape::Capsule)return {};
    const float h=body->half.z-body->half.x;
    const float nearestZ=std::clamp(point->position.z,body->pose.p.z-h,body->pose.p.z+h);
    const float distance=std::max(0.f,std::hypot(point->position.x-body->pose.p.x,point->position.z-nearestZ)-body->half.x);
    if(!std::isfinite(distance))return {};
    // This is NOT a reach grant, line-of-sight test, collision query, held
    // state, physical intent or release. No arbitrary default range.
    return GripSelectionReview{*point,actual,distance};
}
}
