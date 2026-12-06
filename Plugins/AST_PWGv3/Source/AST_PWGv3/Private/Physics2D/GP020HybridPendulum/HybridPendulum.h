#pragma once
// DEC-019 H1: authoring/initialization only. No world, tick, sync or diagnostic owner.
#include "../GP020Topology/JointedSeed32.h"
namespace d32::hybrid {
struct Descriptor {
    uint32_t version=1;
    uint64_t epoch=0, first=0, group=0, generation=0, feature=0, geometryRevision=0;
    XZ anchor{}, rodHalf{5,150}, payloadHalf{100,30};
    float rodMass=3, payloadMass=60, friction=.4f, angle=0;
    // v1 profile: symmetric uniform boxes, common initial angle, zero velocity.
    float linearDamping=0, angularDamping=0;
    bool motor=false, spring=false, limit=false, rodContact=true;
};
struct Layout {
    std::array<topology::Body,3> bodies;
    std::array<topology::Joint,2> joints;
    topology::Group group;
};
// Match the exact pinned solver rotation used by World::initialMotion.
inline XZ rotate(XZ v,float a){return cm(b2RotateVector(b2MakeRot(a),meters(v)));}
inline XZ add(XZ a,XZ b){return {a.x+b.x,a.z+b.z};}
inline XZ point(const Pose& p,XZ local){return add(p.p,rotate(local,p.angle));}
// UE X/Z -> Box2D x/y: positive solver angle corresponds to negative UE +Y right-handed axis.
inline float inertiaSI(XZ half,float mass){return mass*(half.x*half.x+half.z*half.z)/30000.f;}
inline bool validDescriptor(const Descriptor& d){
    auto h=[](XZ x){return finite(x)&&x.x>=1&&x.z>=1&&x.x<=1000&&x.z<=1000;};
    auto m=[](float x){return std::isfinite(x)&&x>=.1f&&x<=500;};
    return d.version==1&&d.epoch&&d.first&&d.first<std::numeric_limits<uint64_t>::max()-4&&
        d.group&&d.generation&&d.feature&&d.geometryRevision&&topology::bounded(d.anchor,6000)&&
        h(d.rodHalf)&&h(d.payloadHalf)&&m(d.rodMass)&&m(d.payloadMass)&&
        std::isfinite(d.friction)&&d.friction>=0&&d.friction<=2&&
        std::isfinite(d.angle)&&std::abs(d.angle)<=3.14159265f&&
        d.linearDamping==0&&d.angularDamping==0&&!d.motor&&!d.spring&&!d.limit;
}
inline std::optional<Layout> describe(const Descriptor& d){
    if(!validDescriptor(d))return {};
    using namespace topology;
    auto k=[&](uint64_t n){return Key{d.epoch,d.first+n};};
    auto rc=add(d.anchor,rotate({0,-d.rodHalf.z},d.angle));
    auto pc=add(d.anchor,rotate({0,-2*d.rodHalf.z-d.payloadHalf.z},d.angle));
    Layout l{};
    l.bodies={Body{k(0),Shape::StaticBox,{2,2},0,0,true,true,{d.anchor,{},0,0}},
        Body{k(1),Shape::Box,d.rodHalf,d.rodMass,d.friction,false,!d.rodContact,{rc,{},d.angle,0}},
        Body{k(2),Shape::Box,d.payloadHalf,d.payloadMass,d.friction,false,false,{pc,{},d.angle,0}}};
    l.joints={Joint{k(3),k(0),k(1),{0,0},{0,d.rodHalf.z}},
        Joint{k(4),k(1),k(2),{0,-d.rodHalf.z},{0,d.payloadHalf.z}}};
    // NativePendulum is usable only for explicit rod-noncontact compatibility fixture.
    // Full-contact layout deliberately has no representable v1 group.
    l.group={d.rodContact?0:d.group,Assembly::NativePendulum,{k(0),k(1),k(2)},{k(3),k(4)}};
    return l;
}
// Owner must supply an unstepped staging world and discard the whole staging candidate
// on any failure. No mutation of a live world, no stepping and no implicit registry.
inline bool stage(World& w,const Descriptor& d,uint64_t ownerEpoch){
    auto l=describe(d);
    if(!l||!w.healthy()||w.tick()!=0||d.epoch!=ownerEpoch||d.first<=w.highWater())return false;
    for(const auto& b:l->bodies){
        if(!w.box(b.key,b.pose.p,b.half,b.mass,b.lock,b.friction,b.noContacts))return false;
        if(b.mass>0&&!w.initialMotion(b.key,b.pose.v,b.pose.angle,b.pose.omega))return false;
    }
    for(const auto& j:l->joints)if(!w.hinge(j.key,j.a,j.b,j.localA,j.localB))return false;
    return true;
}
// Transactional physics-only v1 fixture projection; semantic generation/feature
// remain owner-side, not represented by v1. Never silently remove rod contacts.
// Only a fresh initial fixture with explicitly chosen compatibility profile.
inline bool appendV1(topology::Seed& s,const Descriptor& d){
    auto l=describe(d);
    if(!l||d.rodContact||s.epoch!=d.epoch||s.geometryRevision!=d.geometryRevision||
       d.first<=s.high||s.frame!=0)return false;
    auto next=s;
    next.bodies.insert(next.bodies.end(),l->bodies.begin(),l->bodies.end());
    next.joints.insert(next.joints.end(),l->joints.begin(),l->joints.end());
    next.groups.push_back(l->group);next.high=d.first+4;
    if(!topology::valid(next))return false;
    s=std::move(next);return true;
}
}
