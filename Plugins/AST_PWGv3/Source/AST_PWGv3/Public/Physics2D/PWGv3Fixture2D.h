// GP-020-A authored contour fixture (cm). No procedural world or actor per edge.
#pragma once
#include "Physics2D/PWGv3Physics2D.h"
namespace PWGv3Physics2D {
inline std::vector<Segment> SandboxFixture(){
    std::vector<Segment> out;
    auto s=[&](uint64_t id,V a,V b){Segment q;q.key={id,1};q.a=a;q.b=b;out.push_back(q);};
    // Long initial flat runway for measured gait. Walkable 30 degree slope,
    // raised plateau, step down/drop, wall and ceiling with clear route.
    s(1,{-1600,0},{200,0});
    s(2,{200,0},{460,150});
    s(3,{460,150},{760,150});
    s(4,{760,150},{760,0});
    s(5,{760,0},{1050,0});
    s(6,{1050,0},{1050,350});
    s(7,{-1600,0},{-1600,350});
    s(8,{1050,350},{760,350});
    // A disconnected traversal probe / moving test support above initial runway.
    s(9,{-200,300},{-50,300});out.back().kind=BodyKind::Kinematic;
    // Moving support uses a bounded horizontal motion in later authority snapshot;
    // initial immutable fixture deliberately stationary until mutation/replay wired.
    return out;
}
// Optional bounded MP experiment. The base runway lifts exactly 30 cm in
// 2 s (15 cm/s), then stops. Event is scheduled by the local server only.
// History is immutable and retained for the session; no general terrain
// mutation or moving-world rollback is claimed.
constexpr double LiftDuration=2.0,LiftSpeed=15.0;
inline std::vector<Segment> ProbeFixture(int phase){
    auto g=SandboxFixture();
    auto add=[&](uint64_t id,V a,V b){Segment q;q.key={id,1};q.a=a;q.b=b;g.push_back(q);};
    // Actual capsule clearance test geometry, above gameplay route, not a
    // separate fake solver: width 62 versus 58 cm, actual width 60 cm.
    add(10,{-1400,500},{-1400,850});add(11,{-1338,500},{-1338,850});
    add(12,{-1000,500},{-1000,850});add(13,{-942,500},{-942,850});
    if(phase>=2){
        g.erase(std::remove_if(g.begin(),g.end(),[](const Segment&s){return s.key.id==9;}),g.end());
        auto& floor=g.front();floor.key.revision=phase;
        if(phase==2){floor.kind=BodyKind::Kinematic;floor.velocity={0,LiftSpeed};}
        else{floor.a.z=floor.b.z=LiftDuration*LiftSpeed;}
    }
    return g;
}
template<class T> struct ProbeHistory{
    T First,Moving,Stopped;
    bool valid=false;
    ProbeHistory(){
        if(!First.Replace(1,ProbeFixture(1)))return;
        Moving=First;if(!Moving.Replace(2,ProbeFixture(2)))return;
        Stopped=Moving;if(!Stopped.Replace(3,ProbeFixture(3)))return;
        valid=true;
    }
};
struct GeometrySlice{
    const IBackend* backend=nullptr;
    double localTime=0,untilBoundary=1e9;
    int revision=1;
};
template<class T> GeometrySlice ProbeAt(const ProbeHistory<T>& H,double elapsed,bool scheduled){
    if(!H.valid)return {};
    if(!scheduled)return {&H.First,0,1e9,1};
    if(elapsed<0)return {&H.First,0,-elapsed,1};
    if(elapsed<LiftDuration)return {&H.Moving,elapsed,LiftDuration-elapsed,2};
    return {&H.Stopped,0,1e9,3};
}
inline const Kinematic& SandboxK(){
    static const Kinematic Value=[](){Kinematic k;k.Replace(1,SandboxFixture());return k;}();
    return Value;
}
}
