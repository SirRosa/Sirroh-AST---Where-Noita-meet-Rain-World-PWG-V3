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
}
