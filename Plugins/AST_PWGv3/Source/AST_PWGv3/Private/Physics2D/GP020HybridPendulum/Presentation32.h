#pragma once
// H2 adapter projection from the existing authority receipt, NOT a new state,
// clock, transport, interpolation, or gameplay query owner. Compile after the
// reviewed common HybridPendulum assembly capability is installed.
#include "HybridPendulum.h"
namespace d32::hybrid {
struct CommittedIdentity {
    uint64_t epoch=0, frame=0, topologyRevision=0, geometryRevision=0, origin=0;
    uint64_t group=0, generation=0, feature=0, recipient=0;
    int64_t nativeOrigin=-1;
    bool operator==(const CommittedIdentity&) const=default;
};
struct PresentationPair {
    CommittedIdentity identity;
    Pose rod,payload;
};
inline bool nearScalar(float a,float b,float tolerance=.001f) {
    return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=tolerance;
}
inline bool nearXZ(XZ a,XZ b,float tolerance=.001f) {
    return nearScalar(a.x,b.x,tolerance)&&nearScalar(a.z,b.z,tolerance);
}
// expected is supplied by the already authenticated and installed common
// owner. This function is not an authorization or field geometry validator.
// AttachedKind must be the explicitly negotiated D8-owned attached hybrid
// assembly enum, never an integer invented by H. The current v1 validator
// recognizes no such kind, so this compiles but cannot activate on v1.
// Geometry/origin changes require owner-revalidated descriptor and identity;
// no local acceptance of a later or stale receipt.
inline std::optional<PresentationPair> projectCommitted(
    const Descriptor& d,const topology::Seed& s,const CommittedIdentity& expected,
    topology::Assembly attachedKind)
{
    using namespace topology;
    auto layout=describe(d);
    if(attachedKind==Assembly::NativePendulum||attachedKind==Assembly::PassiveRig||
       !layout||!d.rodContact||!expected.generation||!expected.feature||
       expected.group!=d.group||expected.generation!=d.generation||
       expected.feature!=d.feature||expected.epoch!=d.epoch||
       (expected.geometryRevision!=d.geometryRevision&&
        (d.geometryRevision==UINT64_MAX||expected.geometryRevision!=d.geometryRevision+1))||
       s.epoch!=expected.epoch||s.frame!=expected.frame||
       s.revision!=expected.topologyRevision||s.geometryRevision!=expected.geometryRevision||
       s.originId!=expected.origin||s.ownPlayer!=expected.recipient||
       s.nativeOrigin!=expected.nativeOrigin||!valid(s))return {};
    auto g=std::find_if(s.groups.begin(),s.groups.end(),[&](const Group& x){return x.id==d.group;});
    if(g==s.groups.end()||attachedKind!=Assembly::HybridPendulum)return {};
    auto original=layout->group;original.id=d.group;original.kind=attachedKind;
    const bool detached=g->kind==Assembly::DetachedHybridPendulum;
    if(detached){
        auto next=detachedHybrid(original);
        if(!next||!sameGroup(*g,*next)||expected.geometryRevision!=d.geometryRevision+1)return {};
    }else if(!sameGroup(*g,original)||expected.geometryRevision!=d.geometryRevision)return {};
    std::array<const Body*,3> body{};
    for(size_t i=detached?1:0;i<3;++i){
        auto it=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const Body& x){return x.key==g->bodies[i];});
        if(it==s.bodies.end())return {};
        const auto& want=layout->bodies[i];
        if(it->shape!=want.shape||it->lock!=want.lock||it->noContacts!=want.noContacts||
           !nearXZ(it->half,want.half)||!nearScalar(it->mass,want.mass)||
           !nearScalar(it->friction,want.friction))return {};
        body[i]=&*it;
    }
    if(!detached&&!nearXZ(body[0]->pose.p,d.anchor))return {};
    for(size_t i=detached?1:0;i<2;++i){
        auto it=std::find_if(s.joints.begin(),s.joints.end(),[&](const Joint& x){return x.key==g->joints[i];});
        if(it==s.joints.end()||it->a!=layout->joints[i].a||it->b!=layout->joints[i].b||
           !nearXZ(it->localA,layout->joints[i].localA)||!nearXZ(it->localB,layout->joints[i].localB))return {};
    }
    return PresentationPair{expected,body[1]->pose,body[2]->pose};
}
// This is the transform of a semantic point only. Actual dynamic support
// velocity/force belongs to World32::ground and Mover; never add displacement.
inline std::array<XZ,2> gripLocal(const Descriptor& d){
    return {XZ{-d.payloadHalf.x,d.payloadHalf.z},XZ{d.payloadHalf.x,d.payloadHalf.z}};
}
}
