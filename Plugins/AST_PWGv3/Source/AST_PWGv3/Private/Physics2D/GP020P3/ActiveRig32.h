// GP-020-RIG: portable authority-only active action. SI angular impulses;
// no pose writes, secondary clock/world or unversioned predicted replay.
#pragma once
#include "RigPlan32.h"

namespace d32::p3 {
struct DriveTarget {
    float angle=0,kp=0,kd=0,maxTorque=0,maxWork=0; // rad, Nm/rad, Nms/rad, Nm, joules/tick
};
struct ActiveCommand {
    Stamp completed{}; // actual epoch, tick, topology rev, player, generation, transition seq
    std::array<DriveTarget,2> targets{};
};
struct ActiveSample {
    std::array<float,2> impulses{},torques{},workBounds{};
    float reactionError=0; // absolute total angular momentum change, kg m^2/s, before solver
};
inline constexpr double activeDt=1.0/60.0;
inline constexpr float activeTargetLimit=.9f,activeTorqueLimit=120.f,activeWorkLimit=3.f;
struct PlannedImpulse {float impulse=0,workBound=0;};
inline std::optional<PlannedImpulse> planImpulse(const DriveTarget& t,float relativeAngle,
    double relativeOmega,double invInertia) {
    if(!std::isfinite(t.angle)||std::abs(t.angle)>activeTargetLimit||
       !std::isfinite(t.maxTorque)||t.maxTorque<0||t.maxTorque>activeTorqueLimit||
       !std::isfinite(t.maxWork)||t.maxWork<0||t.maxWork>activeWorkLimit||
       !std::isfinite(relativeOmega)||std::abs(relativeOmega)>100||
       !std::isfinite(invInertia)||invInertia<=0)return {};
    auto tau=motor(relativeAngle,float(relativeOmega),t.angle,t.kp,t.kd,t.maxTorque);
    if(!tau)return {};
    // Exact conservative bound on absolute actuator energy transfer for an
    // instantaneous internal angular impulse: |J*wrel| + .5*J^2*(1/Ia+1/Ib).
    const double v=std::abs(relativeOmega),work=t.maxWork;
    const double denom=v+std::sqrt(v*v+2*invInertia*work);
    const double maxJ=denom>0?2*work/denom:0;
    const float j=float(std::copysign(std::min(std::abs(double(*tau))*activeDt,maxJ),*tau));
    return PlannedImpulse{j,float(v*std::abs(double(j))+.5*double(j)*j*invInertia)};
}
}
