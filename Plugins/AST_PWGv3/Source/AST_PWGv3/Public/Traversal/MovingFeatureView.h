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
}
