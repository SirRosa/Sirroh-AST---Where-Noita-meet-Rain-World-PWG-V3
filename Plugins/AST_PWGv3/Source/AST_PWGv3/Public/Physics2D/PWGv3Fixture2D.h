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
inline const Kinematic& SandboxK(){
    static const Kinematic Value=[](){Kinematic k;k.Replace(1,SandboxFixture());return k;}();
    return Value;
}
}
