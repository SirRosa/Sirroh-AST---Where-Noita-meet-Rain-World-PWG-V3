// Application command at the existing D5 owner boundary. Not a wire/solver codec.
#pragma once
#include "Traversal/TargetTicket.h"
#include <algorithm>

namespace pwg::traversal {
struct Vec2 {
    double x=0,z=0;
    bool finite()const{return std::isfinite(x)&&std::isfinite(z);}
    Vec2 operator+(Vec2 b)const{return {x+b.x,z+b.z};}
    Vec2 operator-(Vec2 b)const{return {x-b.x,z-b.z};}
    Vec2 operator*(double s)const{return {x*s,z*s};}
};
inline double dot(Vec2 a,Vec2 b){return a.x*b.x+a.z*b.z;}
enum class DriveMode:uint8_t {None,Free,Supported,Grip};
struct DriveLimits {
    double maxSpeedCmS=0,maxForceKgCmS2=0,maxGripErrorCm=0,gripGainPerS=0;
    bool valid()const{return std::isfinite(maxSpeedCmS)&&maxSpeedCmS>0&&
        std::isfinite(maxForceKgCmS2)&&maxForceKgCmS2>0&&
        std::isfinite(maxGripErrorCm)&&maxGripErrorCm>=0&&
        std::isfinite(gripGainPerS)&&gripGainPerS>=0;}
};
struct DriveCommand {
    Scope scope;
    uint64_t action=0,tick=0,receipt=0,profile=0;
    DriveMode mode=DriveMode::None;
    Role supportRole=Role::Support;
    Ref support;
    Anchor anchor;
    Vec2 relativeVelocity; // cm/s; no based-motion velocity added here
    Vec2 gripOffset;       // permitted capsule center offset from this anchor, domain X/Z
    DriveLimits limits;   // trusted action profile, NEVER client-authored limits
};
enum class DriveStatus:uint8_t {Ready,Neutral,Invalid,Unavailable,GripLost};
struct DriveRequest {DriveStatus status=DriveStatus::Invalid;DriveCommand command;};
inline DriveRequest prepareDrive(const Decision& d,const View& v,DriveMode mode,Role support,
                                 Vec2 relativeVelocity,Vec2 gripOffset,const DriveLimits& limits){
    DriveRequest out;
    if(d.outcome!=Outcome::Proceed){
        out.status=d.outcome==Outcome::AwaitView?DriveStatus::Unavailable:DriveStatus::Neutral;
        return out; // deliberately contains no old command
    }
    if(!d.next.active||!d.next.plan.valid()||!v.coherent||!v.receipt||
       !(d.next.plan.scope==v.scope)||d.next.lastTick!=v.tick||d.next.plan.profile!=v.profile||
       unsigned(mode)>unsigned(DriveMode::Grip)||!relativeVelocity.finite()||!gripOffset.finite())return out;
    if(mode==DriveMode::None){out.status=DriveStatus::Neutral;return out;}
    if(!limits.valid())return out;
    auto& c=out.command;
    c.scope=v.scope;c.action=d.next.plan.sequence;c.tick=v.tick;c.receipt=v.receipt;c.profile=v.profile;
    c.mode=mode;c.relativeVelocity=relativeVelocity;c.gripOffset=gripOffset;c.limits=limits;
    if(mode==DriveMode::Supported||mode==DriveMode::Grip){
        const unsigned r=unsigned(support);
        if(r>=RoleCount||!(d.resolved&(1u<<r))||!d.anchors[r].valid()||
           (mode==DriveMode::Grip&&!(d.next.held&(1u<<r)))){out.command={};return out;}
        c.supportRole=support;c.support=d.next.plan.targets[r];c.anchor=d.anchors[r];
    }
    out.status=DriveStatus::Ready;return out;
}
// Solver-side input, captured at the exact same historical tick. inverseMass
// is the 2x2 effective point mass INCLUDING support angular inertia. A dynamic
// support receives -impulse at its anchor, once, in the same solver island.
struct DriveBodyState {
    Scope scope;uint64_t tick=0,receipt=0,profile=0;
    Vec2 capsuleCenter,relativePointVelocity;
    double inverseMassXX=0,inverseMassXZ=0,inverseMassZZ=0;
    double dtSeconds=0,remainingImpulseKgCmS=0;
};
struct DriveImpulse {
    DriveStatus status=DriveStatus::Invalid;
    Vec2 impulse;double spentImpulseKgCmS=0;
};
inline DriveImpulse solveDrive(const DriveCommand& c,const DriveBodyState& s){
    DriveImpulse out;
    if(c.mode==DriveMode::None){out.status=DriveStatus::Neutral;return out;}
    if(!c.scope.valid()||!(c.scope==s.scope)||!c.action||!c.receipt||c.receipt!=s.receipt||
       c.tick!=s.tick||!c.profile||c.profile!=s.profile||!c.limits.valid()||
       unsigned(c.mode)>unsigned(DriveMode::Grip)||!c.relativeVelocity.finite()||
       !c.gripOffset.finite()||!s.capsuleCenter.finite()||!s.relativePointVelocity.finite()||
       !std::isfinite(s.dtSeconds)||s.dtSeconds<=0||!std::isfinite(s.remainingImpulseKgCmS)||
       s.remainingImpulseKgCmS<0)return out;
    if(c.mode!=DriveMode::Free&&(!c.support.valid()||!c.anchor.valid()))return out;
    const double xx=s.inverseMassXX,xz=s.inverseMassXZ,zz=s.inverseMassZZ;
    const double det=xx*zz-xz*xz;
    if(!std::isfinite(xx)||!std::isfinite(xz)||!std::isfinite(zz)||
       !std::isfinite(det)||xx<=0||zz<=0||det<=0)return out;
    Vec2 target=c.relativeVelocity;
    if(c.mode==DriveMode::Grip){
        const Vec2 error=Vec2{c.anchor.x,c.anchor.z}+c.gripOffset-s.capsuleCenter;
        const double distance=std::hypot(error.x,error.z);
        if(!std::isfinite(distance))return out;
        if(distance>c.limits.maxGripErrorCm){out.status=DriveStatus::GripLost;return out;}
        target=target+error*c.limits.gripGainPerS;
    }
    const double speed=std::hypot(target.x,target.z);
    if(!std::isfinite(speed))return out;
    if(speed>c.limits.maxSpeedCmS)target=target*(c.limits.maxSpeedCmS/speed);
    const Vec2 dv=target-s.relativePointVelocity;
    Vec2 impulse{(zz*dv.x-xz*dv.z)/det,(xx*dv.z-xz*dv.x)/det};
    const double wanted=std::hypot(impulse.x,impulse.z);
    const double forceBudget=c.limits.maxForceKgCmS2*s.dtSeconds;
    if(!impulse.finite()||!std::isfinite(wanted)||!std::isfinite(forceBudget))return out;
    const double budget=std::min(forceBudget,s.remainingImpulseKgCmS);
    if(wanted>budget&&wanted>0)impulse=impulse*(budget/wanted);
    out.status=DriveStatus::Ready;out.impulse=impulse;
    out.spentImpulseKgCmS=std::min(wanted,budget);return out;
}
// D5 must debit spentImpulse from a per-domain-tick budget across substeps;
// evaluate each substep with its own dt, apply equal/opposite reaction, and run
// ordinary contacts. Supported mode must replace (not stack onto) its locomotion
// motor/friction budget. Free mode uses the configured air drive only. There is
// no transform assignment, artificial gravity cancellation or release velocity.
}
