#pragma once
#include "Traversal/FeatureProvider.h"
#include "Traversal/CapsuleClearance.h"
namespace pwg::traversal {
// Immutable inputs from the admitted domain frame. IDs/revisions and inventory
// completeness are supplied by the existing owner, never minted by this view.
struct MovingFeature {
    Ref identity;
    Vec2 a,b,normal,position,velocity;
    double angle=0,omega=0;
    uint64_t capabilities=0;
};
inline std::optional<FeatureSegment> movingSegment(const MovingFeature& f){
    if(!f.identity.valid()||(f.identity.source!=Source::Body&&f.identity.source!=Source::POI)||
       !f.a.finite()||!f.b.finite()||!f.normal.finite()||!f.position.finite()||
       !f.velocity.finite()||!std::isfinite(f.angle)||!std::isfinite(f.omega)||
       std::abs(dot(f.normal,f.normal)-1)>1.e-6)return {};
    const double c=std::cos(f.angle),s=std::sin(f.angle);
    auto rotate=[&](Vec2 p){return Vec2{c*p.x-s*p.z,s*p.x+c*p.z};};
    const auto n=rotate(f.normal);
    auto point=[&](Vec2 p){
        auto r=rotate(p),x=f.position+r,v=f.velocity+Vec2{-f.omega*r.z,f.omega*r.x};
        return Anchor{x.x,x.z,n.x,n.z,v.x,v.z};
    };
    FeatureSegment out{f.identity,point(f.a),point(f.b),Availability::Valid,f.capabilities};
    if(!out.a.valid()||!out.b.valid())return {};
    return out;
}
inline std::shared_ptr<const FeatureSnapshot> movingFeatureView(View view,
    std::shared_ptr<const void> admittedLease,const std::vector<MovingFeature>& features,
    bool complete,FeatureCoverage coverage,std::vector<FeatureOwner> owners,size_t budget=256){
    if(!budget||budget>4096||features.size()>budget||owners.size()>budget)return {};
    std::vector<FeatureSegment> records;records.reserve(features.size());
    for(const auto& f:features){auto r=movingSegment(f);if(!r)return {};records.push_back(*r);}
    return FeatureSnapshot::build(view,std::move(admittedLease),std::move(records),complete,coverage,std::move(owners),budget);
}
// Only native Front targets use the authored offset in the actual body
// frame. The capsule stays upright; every actual pose still needs clearance.
// The canonical ActionDefinition/DriveCommand retains the unrotated asset
// offset. Derive this at the local exact frame and every native microstep.
inline Vec2 nativeRelativeOffset(const Anchor& top,Vec2 authored){
    return {top.nz*authored.x+top.nx*authored.z,-top.nx*authored.x+top.nz*authored.z};
}
// Conservative clearance against an obstacle whose entire shape is enclosed by
// radius about its moving center (e.g. actual box half-diagonal). Works for any
// rotation; no assertion of clear if the enclosing disk intersects. Translation
// chord error must be certified by the trajectory owner, not inferred from poses.
inline Availability sweepMovingDisk(const CapsuleProfile& capsule,Vec2 pawnA,Vec2 pawnB,
    Vec2 bodyA,Vec2 bodyB,double radius,double relativeChordError){
    if(!capsule.valid()||!pawnA.finite()||!pawnB.finite()||!bodyA.finite()||!bodyB.finite()||
       !std::isfinite(radius)||radius<0||!std::isfinite(relativeChordError)||relativeChordError<0)
        return Availability::Invalid;
    auto a=pawnA-bodyA,b=pawnB-bodyB;
    const double stem=capsule.halfHeightCm-capsule.radiusCm;
    const double clearance=capsule.radiusCm+radius+relativeChordError;
    if(!a.finite()||!b.finite()||!std::isfinite(clearance)||clearance>1.e7||
       std::abs(a.x)>1.e7||std::abs(a.z)>1.e7||std::abs(b.x)>1.e7||std::abs(b.z)>1.e7)
        return Availability::Invalid;
    const std::array<Vec2,4> q{{a+Vec2{0,-stem},b+Vec2{0,-stem},b+Vec2{0,stem},a+Vec2{0,stem}}};
    double dist=std::numeric_limits<double>::infinity();
    if(detail::insideQuad({0,0},q))dist=0;
    else for(size_t i=0;i<q.size();++i)dist=std::min(dist,detail::pointSegmentDistance({0,0},q[i],q[(i+1)%q.size()]));
    // Overlap of enclosing volumes is uncertainty, not proof of actual collision.
    return dist>clearance?Availability::Valid:Availability::Unavailable;
}
// Exact upright capsule-pair relative sweep, inflated by the certified
// relative trajectory chord error. Both capsule axes remain vertical.
inline Availability sweepMovingCapsule(const CapsuleProfile& capsule,Vec2 pawnA,Vec2 pawnB,
    Vec2 bodyA,Vec2 bodyB,Vec2 half,double relativeChordError){
    auto bounded=[](Vec2 p){return p.finite()&&std::abs(p.x)<=1.e7&&std::abs(p.z)<=1.e7;};
    if(!capsule.valid()||!bounded(pawnA)||!bounded(pawnB)||!bounded(bodyA)||!bounded(bodyB)||
       !bounded(half)||half.x<=0||half.z<half.x||
       !std::isfinite(relativeChordError)||relativeChordError<0)return Availability::Invalid;
    const auto a=pawnA-bodyA,b=pawnB-bodyB;
    const double stem=capsule.halfHeightCm-capsule.radiusCm+half.z-half.x;
    const double clearance=capsule.radiusCm+half.x+relativeChordError;
    if(!bounded(a)||!bounded(b)||!std::isfinite(stem)||stem>1.e7||
       !std::isfinite(clearance)||clearance>1.e7)return Availability::Invalid;
    const auto distance=detail::segmentDistance(a,b,{0,-stem},{0,stem});
    if(!std::isfinite(distance))return Availability::Invalid;
    return distance>clearance?Availability::Valid:Availability::Unavailable;
}
// Shape-specific conservative sweep. The reference rectangle is frozen at
// angleA. Every actual rotated point stays within R * angularExcursion of
// this rectangle, even for nonlinear rotation. The owner certifies excursion
// over the WHOLE interval (not just the difference of endpoint angles).
inline Availability sweepMovingBox(const CapsuleProfile& capsule,Vec2 pawnA,Vec2 pawnB,
    Vec2 bodyA,Vec2 bodyB,Vec2 half,double angleA,double angularExcursion,
    double relativeChordError){
    auto bounded=[](Vec2 p){return p.finite()&&std::abs(p.x)<=1.e7&&std::abs(p.z)<=1.e7;};
    if(!capsule.valid()||!bounded(pawnA)||!bounded(pawnB)||!bounded(bodyA)||!bounded(bodyB)||
       !bounded(half)||half.x<=0||half.z<=0||!std::isfinite(angleA)||
       !std::isfinite(angularExcursion)||angularExcursion<0||
       !std::isfinite(relativeChordError)||relativeChordError<0)return Availability::Invalid;
    const auto a=pawnA-bodyA,b=pawnB-bodyB;
    const double r=std::hypot(half.x,half.z);
    const double clearance=capsule.radiusCm+relativeChordError+r*std::min(angularExcursion,2.);
    const double stem=capsule.halfHeightCm-capsule.radiusCm;
    if(!bounded(a)||!bounded(b)||!std::isfinite(clearance)||clearance>1.e7||stem>1.e7)
        return Availability::Invalid;
    const double c=std::cos(angleA),s=std::sin(angleA);
    auto local=[&](Vec2 p){return Vec2{c*p.x+s*p.z,-s*p.x+c*p.z};};
    const std::array<Vec2,4> q{{local(a+Vec2{0,-stem}),local(b+Vec2{0,-stem}),
                              local(b+Vec2{0,stem}),local(a+Vec2{0,stem})}};
    const std::array<Vec2,4> box{{{-half.x,-half.z},{half.x,-half.z},{half.x,half.z},{-half.x,half.z}}};
    double dist=std::numeric_limits<double>::infinity();
    for(const auto& v:q)if(detail::insideQuad(v,box))dist=0;
    for(const auto& v:box)if(detail::insideQuad(v,q))dist=0;
    for(size_t i=0;i<4;++i)for(size_t k=0;k<4;++k)
        dist=std::min(dist,detail::segmentDistance(q[i],q[(i+1)%4],box[k],box[(k+1)%4]));
    // No false clearance on a possible collision. Tight contact is handled
    // by the actual action/contact policy, not by ignoring an entire body.
    return dist>clearance?Availability::Valid:Availability::Unavailable;
}
}
