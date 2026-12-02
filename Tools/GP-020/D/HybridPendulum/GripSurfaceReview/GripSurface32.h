#pragma once
// H-owned extension of the existing semantic grip observation: authored
// top-face normal and tangent on the exact same committed body. Not a
// provider, reach/clearance grant, action ticket, force or native query.
#include "../GripQuery32.h"
namespace d32::hybrid {
struct GripSurfaceObservation {
    GripSelectionReview selection;
    XZ outwardNormal,tangent;
};
inline std::optional<GripSurfaceObservation> reviewGripSurface(
    const Descriptor& d,const topology::Seed& seed,const CommittedIdentity& current,
    topology::Assembly kind,const GripKey& key,const GripActorWitness& actual) {
    auto selection=reviewGripSelection(d,seed,current,kind,key,actual);
    if(!selection)return {};
    const auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),
        [&](const auto& b){return b.key==key.payload;});
    if(body==seed.bodies.end()||body->shape!=topology::Shape::Box)return {};
    const float c=std::cos(body->pose.angle),s=std::sin(body->pose.angle);
    const XZ n{-s,c},t{c,s};
    if(!finite(n)||!finite(t)||std::abs(std::hypot(n.x,n.z)-1.f)>1.e-4f)return {};
    // The corner has two incident faces: this is explicitly the authored
    // top face, NOT the currently contacted normal or a chosen AST role.
    return GripSurfaceObservation{*selection,n,t};
}
}
