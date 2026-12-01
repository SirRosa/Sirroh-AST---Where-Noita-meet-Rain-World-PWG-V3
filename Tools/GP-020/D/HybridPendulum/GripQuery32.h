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
}
