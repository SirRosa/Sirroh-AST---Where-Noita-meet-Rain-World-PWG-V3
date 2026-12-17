#pragma once
#include <optional>
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "WorldField/Plan/G6BasinAuthoredClimb.h"
#include "WorldField/Plan/G6NearbyRoundedStand.h"
#include <queue>

namespace pwg::gp060 {
enum class BasinMove : unsigned char { Walk, Jump, Drop, AuthoredClimb };
struct BasinLeg {traversal::Vec2 from,to;BasinMove move;};
struct NaturalBasinRoute {
    std::vector<BasinLeg> descent,returnLeg;
    traversal::Vec2 cave;
};
struct NaturalBasinRouteStats {size_t standing=0,reachableFromStart=0,returnsToStart=0;double greatestReversibleRoofedDepth=0.;size_t authoredClimbs=0;};
// Uses only existing owned collision. Returns a two-way geometric witness,
// never a native PASS, authored AST command or reason to edit the mask.
inline std::optional<NaturalBasinRoute> findNaturalBasinRoute(
    const traversal::ClearanceGeometry& geometry,const traversal::View& view,
    const traversal::CapsuleProfile& body,traversal::Vec2 spawn,traversal::Bounds2 area,
    double minimumDepth,NaturalBasinRouteStats* stats=nullptr,
    const traversal::BoundFieldTraversal* bound=nullptr,
    const std::vector<BasinAuthoredClimb>& authored={},
    const traversal::FieldTraversalView* completeField=nullptr,bool considerRoundedStands=false){
    namespace T=pwg::traversal;
    if(stats)*stats={};
    if(!view.coherent||!body.valid()||!spawn.finite()||!area.min.finite()||!area.max.finite()||
       area.min.x>=area.max.x||area.min.z>=area.max.z||
       !std::isfinite(minimumDepth)||minimumDepth<=0.||geometry.edges().size()>2559||authored.size()>32||
       (!authored.empty()&&(!bound||bound->view().scope!=view.scope||
           bound->view().tick!=view.tick||bound->view().receipt!=view.receipt||bound->view().profile!=view.profile||
           (&bound->geometry()!=&geometry&&(!completeField||completeField!=&geometry||
             !completeField->sameImmutableField(bound->geometry()))))))return {};
    const auto pathClear=[&](const std::vector<T::PathPoint>& path){
        if(path.empty())return false;
        auto lo=path.front().center,hi=lo;double err=0.;
        for(const auto& p:path){
            lo.x=std::min(lo.x,p.center.x);lo.z=std::min(lo.z,p.center.z);
            hi.x=std::max(hi.x,p.center.x);hi.z=std::max(hi.z,p.center.z);
            err=std::max(err,p.errorToNextCm);
        }
        const double x=body.radiusCm+1.+err,z=body.halfHeightCm+1.+err;
        const auto local=CandidateClearanceWindow::build(geometry,{{lo.x-x,lo.z-z},{hi.x+x,hi.z+z}});
        return local&&T::sweepCapsulePath(view,body,path,*local).evidence.status==T::Availability::Valid;
    };
    if(!pathClear({{spawn,0.}}))return {};
    std::vector<T::Vec2> nodes{spawn};
    for(const auto& edge:geometry.edges()){
        if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x||edge.a.z<area.min.z||edge.a.z>area.max.z)continue;
        const auto lo=std::max(area.min.x,edge.b.x+1.),hi=std::min(area.max.x,edge.a.x-1.);
        for(auto x=lo;x<=hi;x+=20.){
            T::Vec2 p{x,edge.a.z+body.halfHeightCm+.05};
            if(!pathClear({{p,0.}})){
                if(!considerRoundedStands)continue;
                const auto supported=nearbyRoundedStand(geometry,view,body,x,edge.a.z);
                if(!supported)continue;
                p=supported->capsuleCenter;
            }
            if(nodes.size()>=512)return {};
            nodes.push_back(p);
        }
    }
    std::vector<std::pair<size_t,size_t>> admissibleClimbs;
    const auto insert=[&](T::Vec2 p)->std::optional<size_t>{
        if(!p.finite()||p.x<area.min.x||p.x>area.max.x||p.z<area.min.z||p.z>area.max.z||
           !pathClear({{p,0.}}))return {};
        for(size_t i=0;i<nodes.size();++i)
            if(std::hypot(nodes[i].x-p.x,nodes[i].z-p.z)<.001)return i;
        if(nodes.size()>=512)return {};
        nodes.push_back(p);return nodes.size()-1;
    };
    for(const auto& climb:authored){
        if(!climb.usable(*bound,body))continue;
        const auto from=insert(climb.from()),to=insert(climb.to());
        if(from&&to&&*from!=*to)admissibleClimbs.emplace_back(*from,*to);
    }
    const auto segment=[&](T::Vec2 a,T::Vec2 b)->std::optional<BasinMove>{
        constexpr double gravity=981.,up=500.,speed=260.;
        const auto dz=b.z-a.z,dx=b.x-a.x;
        if(std::abs(dx)<=22.&&std::abs(dz)<=20.){
            const auto v=std::max(a.z,b.z);
            if(pathClear({{a,0.},{{a.x,v},0.},{{b.x,v},0.},{b,0.}}))return BasinMove::Walk;
        }
        if(std::abs(dx)>300.||dz>up*up/(2.*gravity)||dz< -200.)return {};
        const auto at=T::Vec2{a.x,a.z+.5},bt=T::Vec2{b.x,b.z+.5};
        if(!pathClear({{a,0.},{at,0.}})||!pathClear({{bt,0.},{b,0.}}))return {};
        const auto arc=[&](double v,double time){
            if(time<=0.||std::abs(dx)>speed*time)return false;
            const int count=std::max(2,int(std::ceil(time*60.)));
            const double dt=time/count,error=gravity*dt*dt/8.;
            std::vector<T::PathPoint> trace;trace.reserve(size_t(count)+1);
            for(int i=0;i<count;++i){
                const double t=dt*i;trace.push_back({{at.x+dx*t/time,at.z+v*t-gravity*t*t/2.},error});
            }
            trace.push_back({bt,0.});
            return pathClear(trace);
        };
        if(dz< -10.&&arc(0.,std::sqrt(-2.*dz/gravity)))return BasinMove::Drop;
        if(dz>=-100.&&arc(up,(up+std::sqrt(up*up-2.*gravity*dz))/gravity))return BasinMove::Jump;
        return {};
    };
    using Link=std::pair<size_t,BasinMove>;
    std::vector<std::vector<Link>> forward(nodes.size()),reverse(nodes.size());
    for(size_t a=0;a<nodes.size();++a)for(size_t b=0;b<nodes.size();++b){
        if(a==b)continue;
        if(const auto m=segment(nodes[a],nodes[b])){
            forward[a].push_back({b,*m});reverse[b].push_back({a,*m});
        }
    }
    for(const auto& [a,b]:admissibleClimbs){
        forward[a].push_back({b,BasinMove::AuthoredClimb});
        reverse[b].push_back({a,BasinMove::AuthoredClimb});
    }
    const auto search=[&](const auto& links){
        std::vector<std::optional<Link>> parent(nodes.size());
        parent[0]=Link{0,BasinMove::Walk};
        std::queue<size_t> open;open.push(0);
        while(!open.empty()){
            const auto a=open.front();open.pop();
            for(auto [b,m]:links[a])if(!parent[b]){parent[b]=Link{a,m};open.push(b);}
        }
        return parent;
    };
    const auto outward=search(forward),inward=search(reverse);
    if(stats){
        stats->standing=nodes.size();
        stats->authoredClimbs=admissibleClimbs.size();
        stats->reachableFromStart=std::count_if(outward.begin(),outward.end(),[](const auto& x){return bool(x);});
        stats->returnsToStart=std::count_if(inward.begin(),inward.end(),[](const auto& x){return bool(x);});
    }
    size_t use=0;
    for(size_t i=1;i<nodes.size();++i){
        const auto depth=spawn.z-nodes[i].z;
        if(!outward[i]||!inward[i]||depth<=0.)continue;
        bool roof=false;
        for(double dz=body.halfHeightCm+30.;dz<=body.halfHeightCm+280.;dz+=10.)
            if(geometry.interior({nodes[i].x,nodes[i].z+dz},view)==T::Interior::Solid){roof=true;break;}
        if(roof&&stats)stats->greatestReversibleRoofedDepth=std::max(stats->greatestReversibleRoofedDepth,depth);
        if(roof&&depth>=minimumDepth&&nodes[i].z<nodes[use].z)use=i;
    }
    if(!use)return {};
    NaturalBasinRoute good;good.cave=nodes[use];
    for(size_t i=use;i;){const auto [from,m]=*outward[i];good.descent.push_back({nodes[from],nodes[i],m});i=from;}
    std::reverse(good.descent.begin(),good.descent.end());
    for(size_t i=use;i;){const auto [to,m]=*inward[i];good.returnLeg.push_back({nodes[i],nodes[to],m});i=to;}
    return good;
}
} // namespace pwg::gp060
