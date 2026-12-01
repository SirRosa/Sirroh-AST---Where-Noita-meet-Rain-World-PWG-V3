// GP-020-RIG: portable authority-only active action. SI angular impulses;
// no pose writes, secondary clock/world or unversioned predicted replay.
#pragma once
#include "RigPlan32.h"

namespace d32::p3 {
struct DriveTarget {
    float angle=0,kp=0,kd=0,maxTorque=0,maxWork=0; // rad, Nm/rad, Nms/rad, Nm, joules/tick
};
// Explicit authority-only fixture action envelope. Ordinary animation drive is unchanged.
enum class DriveEnvelope : uint8_t { Animation, GetUp };
struct ActiveCommand {
    Stamp completed{}; // actual epoch, tick, topology rev, player, generation, transition seq
    std::array<DriveTarget,2> targets{};
    DriveEnvelope envelope=DriveEnvelope::Animation;
};
struct ActiveSample {
    std::array<float,2> impulses{},torques{},workBounds{};
    float reactionError=0; // absolute total angular momentum change, kg m^2/s, before solver
};
inline constexpr double activeDt=1.0/60.0;
inline constexpr float activeTargetLimit=.9f,activeTorqueLimit=120.f,activeWorkLimit=3.f;
// Short get-up fixture: 80 kg * 9.81 m/s² * ~0.5 m lever ≈ 392 Nm.
// This is an experimental maximum, NOT an AST/native actuator descriptor.
inline constexpr float getUpTargetLimit=1.05f,getUpTorqueLimit=400.f,getUpWorkLimit=12.f;
// Sampled from the authored animation (not from the solved presentation).
// X/Z direction vectors are in one measured, facing-normalized frame. Bind
// offsets remove the actual skeleton's rest orientation. Y is not simulated.
struct AnimationTargets {std::array<float,2> angles{};std::array<bool,2> clamped{};};
inline std::optional<AnimationTargets> projectAnimation(const std::array<XZ,3>& bind,
    const std::array<XZ,3>& sample,const std::array<float,2>& rigRest={}) {
    constexpr double turn=6.283185307179586;
    std::array<double,3> delta{};
    for(size_t i=0;i<3;++i){
        if(!finite(bind[i])||!finite(sample[i])||std::hypot(bind[i].x,bind[i].z)<.001f||
           std::hypot(sample[i].x,sample[i].z)<.001f)return {};
        // A positive solver angle rotates the +Z link axis toward -X.
        delta[i]=std::remainder(std::atan2(-double(sample[i].x),sample[i].z)-
                                std::atan2(-double(bind[i].x),bind[i].z),turn);
    }
    AnimationTargets out;
    for(size_t i=0;i<2;++i){
        if(!std::isfinite(rigRest[i])||std::abs(rigRest[i])>activeTargetLimit)return {};
        const double desired=std::remainder(delta[i+1]-delta[i]+rigRest[i],turn);
        out.angles[i]=float(std::clamp(desired,-double(activeTargetLimit),double(activeTargetLimit)));
        out.clamped[i]=std::abs(desired)>activeTargetLimit;
    }
    return out;
}
struct PlannedImpulse {float impulse=0,workBound=0;};
inline std::optional<PlannedImpulse> planImpulse(const DriveTarget& t,float relativeAngle,
    double relativeOmega,double invInertia,DriveEnvelope envelope=DriveEnvelope::Animation) {
    if(envelope!=DriveEnvelope::Animation&&envelope!=DriveEnvelope::GetUp)return {};
    const bool rise=envelope==DriveEnvelope::GetUp;
    if(!std::isfinite(t.angle)||std::abs(t.angle)>(rise?getUpTargetLimit:activeTargetLimit)||
       !std::isfinite(t.maxTorque)||t.maxTorque<0||t.maxTorque>(rise?getUpTorqueLimit:activeTorqueLimit)||
       !std::isfinite(t.maxWork)||t.maxWork<0||t.maxWork>(rise?getUpWorkLimit:activeWorkLimit)||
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
