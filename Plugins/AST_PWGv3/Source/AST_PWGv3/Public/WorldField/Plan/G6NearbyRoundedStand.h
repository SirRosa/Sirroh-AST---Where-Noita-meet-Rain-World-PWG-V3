#pragma once
#include <optional>
#include "WorldField/Plan/G6CandidateSpawn.h"

namespace pwg::gp060 {
// Sample a rounded capsule resting on the actual higher adjacent contour.
// The input column already has its own upward terrain beneath it; this
// fallback is not used to pretend an open gap is a standing surface.
inline std::optional<CandidateSpawn> nearbyRoundedStand(
    const traversal::ClearanceGeometry& terrain,const traversal::View& view,
    const traversal::CapsuleProfile& body,double x,double originalFloor,double minimumNormalZ=.9){
    using namespace traversal;
    if(!view.coherent||!view.scope.valid()||!view.receipt||view.profile!=body.revision||
       !body.valid()||!std::isfinite(minimumNormalZ)||minimumNormalZ<=0.||minimumNormalZ>1.||!std::isfinite(x)||!std::isfinite(originalFloor)||
       terrain.interior({x,originalFloor-.05},view)!=Interior::Solid)return {};
    constexpr double relief=30.,gap=.05;
    const double r=body.radiusCm,maxDx=r*std::sqrt(1.-minimumNormalZ*minimumNormalZ);
    const auto window=CandidateClearanceWindow::build(terrain,
        {{x-r-1.,originalFloor-1.},{x+r+1.,originalFloor+relief+2.*body.halfHeightCm+2.}});
    if(!window)return {};
    std::optional<CandidateSpawn> answer;
    for(const auto& e:window->edges()){
        if(e.a.z!=e.b.z||e.a.x-e.b.x<.02||e.a.z<=originalFloor||e.a.z-originalFloor>relief)continue;
        const double closest=std::clamp(x,e.b.x,e.a.x),dx=std::abs(closest-x);
        if(dx>maxDx)continue;
        const auto inside=std::clamp(closest,e.b.x+.01,e.a.x-.01);
        // Split at every contour crossing of the baseline. Both ends being
        // solid alone would let the capsule borrow support over a shallow gap.
        const double lo=std::min(x,inside),hi=std::max(x,inside),base=originalFloor-gap;
        std::vector<double> cuts{lo,hi};
        for(const auto& boundary:window->edges()){
            const auto a=boundary.a,b=boundary.b;
            if(a.z==b.z||base<std::min(a.z,b.z)||base>std::max(a.z,b.z))continue;
            const double hit=a.x+(b.x-a.x)*(base-a.z)/(b.z-a.z);
            if(hit>lo&&hit<hi)cuts.push_back(hit);
        }
        std::sort(cuts.begin(),cuts.end());
        bool connected=true;
        for(size_t i=1;i<cuts.size();++i)
            if(window->interior({(cuts[i-1]+cuts[i])*.5,base},view)!=Interior::Solid){connected=false;break;}
        if(!connected||window->interior({inside,base},view)!=Interior::Solid||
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
