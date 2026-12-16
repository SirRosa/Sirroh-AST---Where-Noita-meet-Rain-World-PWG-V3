#pragma once
#include "Traversal/CapsuleClearance.h"

namespace pwg::gp060 {
struct CandidateSpawn {
    traversal::Vec2 capsuleCenter;
    traversal::CollisionEdge floor;
};
// Derive a standing point from actual terrain, not a texture, guessed floor
// or a second solver. Caller supplies its local candidate clearance adapter
// and real AST capsule profile. No spawn is applied here.
inline std::optional<CandidateSpawn> findStandingSpawn(const traversal::View& view,
    const traversal::CapsuleProfile& body,const traversal::ClearanceGeometry& terrain,
    traversal::Vec2 near,double maxDistanceCm) {
    using namespace traversal;
    if(!view.coherent||!view.scope.valid()||!view.receipt||view.profile!=body.revision||
       !body.valid()||!near.finite()||!std::isfinite(maxDistanceCm)||maxDistanceCm<=0||
       maxDistanceCm>1024.||terrain.edges().size()>1024) return {};
    std::optional<CandidateSpawn> winner;
    double best=maxDistanceCm*maxDistanceCm;
    constexpr double gapCm=.05;
    for(const auto& edge:terrain.edges()) {
        // Canonical contour has solid on the left. A right-to-left horizontal
        // run therefore has air above; a ceiling cannot win.
        if(!edge.a.finite()||!edge.b.finite()||edge.a.z!=edge.b.z||
           edge.a.x-edge.b.x<2.*body.radiusCm) continue;
        const Vec2 p{std::clamp(near.x,edge.b.x+body.radiusCm,edge.a.x-body.radiusCm),
            edge.a.z+body.halfHeightCm+gapCm};
        const auto dist=dot(p-near,p-near);
        if(dist>best|| (winner&&dist==best&&
           (p.x>winner->capsuleCenter.x||(p.x==winner->capsuleCenter.x&&p.z>=winner->capsuleCenter.z)))) continue;
        const std::vector<PathPoint> path{{p,0.}};
        if(sweepCapsulePath(view,body,path,terrain,1,1024).evidence.status!=Availability::Valid) continue;
        winner=CandidateSpawn{p,edge};best=dist;
    }
    return winner;
}
// Select an already-connected landing in the actual field, not a new
// floating shelf. Fail closed if there is no clear drop for this body.
inline std::optional<CandidateSpawn> findDescentArrival(const traversal::View& view,
    const traversal::CapsuleProfile& body,const traversal::ClearanceGeometry& terrain,
    traversal::Vec2 mouth,double halfWidthCm,double minDropCm,double maxDropCm) {
    using namespace traversal;
    if(!view.coherent||!view.scope.valid()||!view.receipt||view.profile!=body.revision||
       !body.valid()||!mouth.finite()||!std::isfinite(halfWidthCm)||halfWidthCm<=body.radiusCm||
       halfWidthCm>512.||!std::isfinite(minDropCm)||!std::isfinite(maxDropCm)||
       minDropCm<=0||minDropCm>=maxDropCm||maxDropCm>1600.||terrain.edges().size()>1024)return {};
    std::vector<CandidateSpawn> possibilities;
    for(const auto& e:terrain.edges()){
        if(!e.a.finite()||!e.b.finite()||e.a.z!=e.b.z||e.a.x-e.b.x<2.*body.radiusCm)continue;
        const double lo=std::max(e.b.x+body.radiusCm,mouth.x-halfWidthCm+body.radiusCm);
        const double hi=std::min(e.a.x-body.radiusCm,mouth.x+halfWidthCm-body.radiusCm);
        if(lo>hi)continue;
        const Vec2 p{std::clamp(mouth.x,lo,hi),e.a.z+body.halfHeightCm+.05};
        const auto drop=mouth.z-p.z;
        if(drop<minDropCm||drop>maxDropCm)continue;
        possibilities.push_back({p,e});
    }
    std::sort(possibilities.begin(),possibilities.end(),[&](const auto& a,const auto& b){
        if(a.capsuleCenter.z!=b.capsuleCenter.z)return a.capsuleCenter.z>b.capsuleCenter.z;
        return std::abs(a.capsuleCenter.x-mouth.x)<std::abs(b.capsuleCenter.x-mouth.x);
    });
    for(size_t i=0;i<std::min(possibilities.size(),size_t(16));++i){
        const auto& candidate=possibilities[i];
        const std::vector<PathPoint> path{{{candidate.capsuleCenter.x,mouth.z},0.},{candidate.capsuleCenter,0.}};
        if(sweepCapsulePath(view,body,path,terrain,1,1024).evidence.status==Availability::Valid)return candidate;
    }
    return {};
}
}
