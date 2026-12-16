#pragma once
#include "Traversal/CapsuleClearance.h"

namespace pwg::gp060 {
struct CandidateSpawn {
    traversal::Vec2 capsuleCenter;
    traversal::CollisionEdge floor;
};
// A search-local view keeps the existing 1024-edge query budget even when
// the terrain contains several rooms. It only discards contours that
// cannot touch the closed search bounds. Occupancy and owner validation
// still come from the same immutable field, including at the window edge.
class CandidateClearanceWindow final:public traversal::ClearanceGeometry {
    const traversal::ClearanceGeometry& source_;
    traversal::Bounds2 bounds_;
    std::vector<traversal::CollisionEdge> edges_;
    CandidateClearanceWindow(const traversal::ClearanceGeometry& source,traversal::Bounds2 bounds)
        :source_(source),bounds_(bounds){}
    bool contains(traversal::Vec2 p)const{
        return p.finite()&&p.x>=bounds_.min.x&&p.x<=bounds_.max.x&&
            p.z>=bounds_.min.z&&p.z<=bounds_.max.z;
    }
public:
    static std::optional<CandidateClearanceWindow> build(const traversal::ClearanceGeometry& terrain,
        traversal::Bounds2 b){
        if(!b.min.finite()||!b.max.finite()||b.min.x>b.max.x||b.min.z>b.max.z||terrain.edges().size()>4096)return {};
        CandidateClearanceWindow out(terrain,b);
        for(const auto& e:terrain.edges()){
            if(!e.a.finite()||!e.b.finite())return {};
            if(std::max(e.a.x,e.b.x)<b.min.x||std::min(e.a.x,e.b.x)>b.max.x||
               std::max(e.a.z,e.b.z)<b.min.z||std::min(e.a.z,e.b.z)>b.max.z)continue;
            if(out.edges_.size()==1024)return {};
            out.edges_.push_back(e);
        }
        return out;
    }
    traversal::Availability coverage(const traversal::Bounds2& b,const traversal::View& v)const override{
        if(!contains(b.min)||!contains(b.max))return traversal::Availability::Unavailable;
        return source_.coverage(b,v);
    }
    traversal::Interior interior(traversal::Vec2 p,const traversal::View& v)const override{
        return contains(p)?source_.interior(p,v):traversal::Interior::Unknown;
    }
    const std::vector<traversal::CollisionEdge>& edges()const override{return edges_;}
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
       maxDistanceCm>1024.) return {};
    if(terrain.edges().size()>1024){
        const double x=maxDistanceCm+body.radiusCm+1.,z=maxDistanceCm+body.halfHeightCm+1.;
        const auto local=CandidateClearanceWindow::build(terrain,{{near.x-x,near.z-z},{near.x+x,near.z+z}});
        return local?findStandingSpawn(view,body,*local,near,maxDistanceCm):std::nullopt;
    }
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
       minDropCm<=0||minDropCm>=maxDropCm||maxDropCm>1600.)return {};
    if(terrain.edges().size()>1024){
        const double x=halfWidthCm+body.radiusCm+1.,z=body.halfHeightCm+1.;
        const auto local=CandidateClearanceWindow::build(terrain,{{mouth.x-x,mouth.z-maxDropCm-z},{mouth.x+x,mouth.z+z}});
        return local?findDescentArrival(view,body,*local,mouth,halfWidthCm,minDropCm,maxDropCm):std::nullopt;
    }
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
