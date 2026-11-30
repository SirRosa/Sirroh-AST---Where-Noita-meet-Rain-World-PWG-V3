// Same fixture history and time slicing as native GP-020 probe.
#include "Physics2D/PWGv3Fixture2D.h"
#include "PWGv3Box2D.h"
#include <cstdio>
#include <cstdlib>
namespace P=PWGv3Physics2D;
void Need(bool v,const char* s){if(!v){std::fprintf(stderr,"FAIL %s\n",s);std::exit(2);}}
template<class T> void Check(const char* label,double dt,double start){
    P::ProbeHistory<T> h;Need(h.valid,"history");
    P::Capsule cap{30,86,.1};P::V pos{-1090,86.1};
    double t=start;
    unsigned moving=0;
    while(t<2.2-1e-8){
        double remaining=std::min(dt,2.2-t);
        while(remaining>1e-8){
            if(std::abs(t)<1e-8)t=0;
            if(std::abs(t-2.)<1e-8)t=2.;
            auto slice=P::ProbeAt(h,t,true);
            Need(slice.backend!=nullptr,"slice");
            double step=std::min(remaining,slice.untilBoundary);Need(step>1e-8,"boundary");
            P::MoveRequest r;r.center=pos;r.capsule=cap;r.time=slice.localTime;r.dt=step;r.groundProbe=5;r.allowGroundSnap=true;
            auto floor=slice.backend->Sweep(pos,{0,-5},cap,{},slice.localTime,0);
            r.previousSupport=floor.key;
            auto v=slice.backend->Move(r);
            Need(v.valid&&!v.initialOverlap&&!v.iterationLimit&&v.ground.hit,"lift");
            if(slice.revision==2){Need(v.ground.bodyVelocity.z==15.,"moving body");++moving;}
            pos=v.center;t+=step;remaining-=step;
        }
    }
    Need(moving>0&&std::abs(pos.z-116.1)<.25&&std::abs(pos.x+1090)<.01,"lift stop");
    auto first=P::ProbeAt(h,-1,true),last=P::ProbeAt(h,3,true);
    auto open=first.backend->Sweep({-1369,950},{0,-300},cap,{},0,0);
    auto closed=first.backend->Sweep({-971,950},{0,-300},cap,{},0,0);
    Need(!open.hit&&closed.hit,"narrow positive and negative");
    Need(first.backend->Ray({-125,350},{0,-100},{},0).key==P::Handle{9,1},"old support ray");
    Need(!last.backend->Ray({-125,350},{0,-100},{},0).hit&&!last.backend->IsCurrent({9,1})&&!last.backend->IsCurrent({1,1}),"invalidation");
    Need(last.backend->IsCurrent({2,1})&&last.backend->Ray({330,300},{0,-300},{},0).key==P::Handle{2,1},"adjacent");
    std::printf("%s dt=%.4f start=%.4f moving=%u end_z=%.6f negative_fraction=%.6f PASS\n",label,dt,start,moving,pos.z,closed.fraction);
}
int main(){for(double dt:{1./30,1./60,1./120})for(double t:{-.037,-.011}){
    Check<P::Kinematic>("K",dt,t);Check<P::Box2DQueries>("S",dt,t);
}std::puts("HISTORY_COMPLETE");}
