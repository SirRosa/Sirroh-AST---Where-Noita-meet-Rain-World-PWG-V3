#pragma once
#include "WorldField/Plan/G6CandidateSpawn.h"

namespace pwg::gp060 {
// Sample a rounded capsule resting on the actual higher adjacent contour.
// The input column already has its own upward terrain beneath it; this
// fallback is not used to pretend an open gap is a standing surface.
inline std::optional<CandidateSpawn> nearbyRoundedStand(
    const traversal::ClearanceGeometry& terrain,const traversal::View& view,
    const traversal::CapsuleProfile& body,double x,double originalFloor){
    using namespace traversal;
    if(!view.coherent||!view.scope.valid()||!view.receipt||view.profile!=body.revision||
       !body.valid()||!std::isfinite(x)||!std::isfinite(originalFloor)||
       terrain.interior({x,originalFloor-.05},view)!=Interior::Solid)return {};
    constexpr double normal=.9,relief=30.,gap=.05;
    const double r=body.radiusCm,maxDx=r*std::sqrt(1.-normal*normal);
    const auto window=CandidateClearanceWindow::build(terrain,
        {{x-r-1.,originalFloor-1.},{x+r+1.,originalFloor+relief+2.*body.halfHeightCm+2.}});
    if(!window)return {};
    std::optional<CandidateSpawn> answer;
    for(const auto& e:window->edges()){
        if(e.a.z!=e.b.z||e.a.x-e.b.x<.02||e.a.z<=originalFloor||e.a.z-originalFloor>relief)continue;
        const double closest=std::clamp(x,e.b.x,e.a.x),dx=std::abs(closest-x);
        if(dx>maxDx)continue;
        const auto inside=std::clamp(closest,e.b.x+.01,e.a.x-.01);
        if(window->interior({inside,originalFloor-gap},view)!=Interior::Solid||
           window->interior({inside,e.a.z-gap},view)!=Interior::Solid||
           window->interior({inside,e.a.z+gap},view)!=Interior::Air)continue;
        const double cap=std::sqrt(r*r-dx*dx);
        const Vec2 p{x,e.a.z+body.halfHeightCm-r+cap+gap};
        if(answer&&p.z>=answer->capsuleCenter.z)continue;
        if(sweepCapsulePath(view,body,{{p,0.}},*window,1,1024).evidence.status==Availability::Valid)
            answer=CandidateSpawn{p,e};
    }
    return answer;
}
} // namespace pwg::gp060
