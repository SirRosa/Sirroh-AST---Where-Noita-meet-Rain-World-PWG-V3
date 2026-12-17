#pragma once
#include <optional>
#include "WorldField/Plan/G6NearbyRoundedStand.h"

namespace pwg::gp060 {
// Geometry evidence for an existing segmented shelf, not an AST action
// admission, pose change, terrain fill, or a replacement for live ground contact.
struct UnevenFootprint {double depth=0,relief=0;CandidateSpawn stand;};
inline std::optional<UnevenFootprint> findUnevenFootprint(
    const traversal::View& v,const traversal::CapsuleProfile& body,const traversal::ClearanceGeometry& terrain,
    traversal::Vec2 front,int inward,double authoredDistance,double cell,std::optional<double> minimumRoundedNormal={}){
    using namespace traversal;
    if(!v.coherent||!v.scope.valid()||!v.receipt||v.profile!=body.revision||!body.valid()||!front.finite()||
       (inward!=1&&inward!=-1)||!std::isfinite(authoredDistance)||authoredDistance<=0.||authoredDistance>150.||
       !std::isfinite(cell)||cell<=0.||cell>10.)return {};
    if(minimumRoundedNormal&&(!std::isfinite(*minimumRoundedNormal)||*minimumRoundedNormal<=0.||*minimumRoundedNormal>1.))return {};
    constexpr double eps=0.001,limit=150.,heightBudget=30.,supportMargin=6.,gap=.05;
    const auto minWidth=2.*body.radiusCm+cell;
    if(minWidth>limit)return {};
    const auto s=[&](double x){return (x-front.x)*inward;};
    const auto xAt=[&](double q){return front.x+q*inward;};
    const double halo=body.radiusCm+cell;
    auto clipped=CandidateClearanceWindow::build(terrain,
        {{std::min(front.x,xAt(limit))-halo,front.z-heightBudget-cell},
         {std::max(front.x,xAt(limit))+halo,front.z+heightBudget+2.*body.halfHeightCm+cell}});
    if(!clipped)return {};
    struct Strip{double from,to,z;CollisionEdge edge;};
    std::vector<Strip> strips;
    double cursor=0.,level=front.z,lo=level,hi=level;
    for(unsigned step=0;step<32&&cursor<limit-eps;++step){
        std::optional<Strip> match;
        for(const auto& edge:clipped->edges()){
            if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x)continue;
            const auto first=std::min(s(edge.a.x),s(edge.b.x)),last=std::max(s(edge.a.x),s(edge.b.x));
            if(std::abs(first-cursor)>eps||last<=cursor+eps||
               std::abs(edge.a.z-level)>(step?cell:eps)+eps||
               std::max(hi,edge.a.z)-std::min(lo,edge.a.z)>heightBudget+eps)continue;
            if(match)return {}; // overlapping/stacked alternative at exact starting seam
            match=Strip{first,std::min(last,limit),edge.a.z,edge};
        }
        if(!match)break;
        const double halfCell=std::min(cell*.25,(match->to-match->from)*.25);
        const auto leading=xAt(match->from+halfCell),trailing=xAt(match->to-halfCell);
        const auto at=[&](double x,double z){return clipped->interior({x,z},v);};
        if(clipped->coverage({{std::min(leading,trailing),match->z-halfCell},
            {std::max(leading,trailing),match->z+halfCell}},v)!=Availability::Valid||
           at(leading,match->z-halfCell)!=Interior::Solid||at(trailing,match->z-halfCell)!=Interior::Solid||
           at(leading,match->z+halfCell)!=Interior::Air||at(trailing,match->z+halfCell)!=Interior::Air)return {};
        if(step){
            const auto left=xAt(cursor-halfCell);
            const auto below=std::min(level,match->z)-halfCell;
            if(at(left,below)!=Interior::Solid||at(leading,below)!=Interior::Solid)return {};
        }
        strips.push_back(*match);
        cursor=match->to;level=match->z;lo=std::min(lo,level);hi=std::max(hi,level);
    }
    if(cursor+eps<minWidth)return {};
    // Small authored end-position tolerance. Both body and swept vertical
    // settle must remain clear; do not pretend the contact sits at front.z.
    // Search the nearer footing first rather than requiring the root
    // motion to climb a second, higher facet at the end of the montage.
    for(const double d:{0.,-2.,-4.,-6.,-8.,-10.,-12.,-14.,-16.,2.,4.,6.,8.,10.}){
        const auto t=authoredDistance+d;
        if(t<supportMargin||t>cursor-supportMargin)continue;
        const auto floor=std::find_if(strips.begin(),strips.end(),[&](const Strip& a){
            return t>=a.from+eps&&t<=a.to-eps;
        });
        if(floor==strips.end())continue;
        const Vec2 p{xAt(t),floor->z+body.halfHeightCm+gap};
        if(clipped->interior({p.x,floor->z-gap},v)!=Interior::Solid)continue;
        if(sweepCapsulePath(v,body,{{{p.x,p.z+2.},0.},{p,0.}},*clipped,1,1024).evidence.status==Availability::Valid)
            return UnevenFootprint{cursor,hi-lo,{p,floor->edge}};
        // A higher adjacent facet may support the rounding of the same
        // capsule. Never count unrelated or disconnected geometry.
        // The native HangUp path still binds foot support at the capsule X.
        // A planner may opt into off-center geometry without replacing that
        // existing selector contract or preventing its later flat candidate.
        if(!minimumRoundedNormal)continue;
        const auto rounded=nearbyRoundedStand(terrain,v,body,p.x,floor->z,*minimumRoundedNormal);
        if(!rounded)continue;
        const auto& edge=rounded->floor;
        const auto part=std::find_if(strips.begin(),strips.end(),[&](const Strip& strip){
            const auto& q=strip.edge;
            return q.a.x==edge.a.x&&q.b.x==edge.b.x&&q.a.z==edge.a.z&&q.b.z==edge.b.z;
        });
        if(part==strips.end())continue;
        const auto center=rounded->capsuleCenter;
        if(sweepCapsulePath(v,body,{{{center.x,center.z+2.},0.},{center,0.}},*clipped,1,1024).evidence.status==Availability::Valid)
            return UnevenFootprint{cursor,hi-lo,*rounded};
    }
    return {};
}
} // namespace pwg::gp060
