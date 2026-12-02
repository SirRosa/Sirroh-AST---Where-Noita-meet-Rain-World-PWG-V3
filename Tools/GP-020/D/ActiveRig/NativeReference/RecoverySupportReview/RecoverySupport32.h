// Review-only recovery candidate for the existing authority-owned World.
// No new clock, contact solver, pose write, membership or history mutation.
// Ground() reports a previous-step manifold load estimate, NOT a fresh
// substep force measurement. This is a conservative two-foot policy, not
// complete support feasibility or authorization to activate the full RIG.
#pragma once
#include "MassTransfer32.h"
#include <array>
#include <set>
namespace d32::p3 {
struct RecoveryStanceBody { Key key{}; double targetRad=0; };
struct RecoverySupportPolicy {
    double maxAngleErrorRad=0,maxOmegaRadS=0,maxAngularMomentum=0;
    double maxRelativeSpeedCmS=0,maxSupportVelocityDeltaCmS=0,maxSupportHeightDeltaCm=0;
    double minNormalZ=0,minFootImpulseNs=0,minVerticalImpulseNs=0,maxVerticalImpulseNs=0,minComMarginCm=0;
    // Explicit recovery envelope; zero permits only exact zero residual.
    double maxPartRelativeSpeedCmS=0,maxDiscardedKineticJ=0;
};
struct RecoverySupportCandidate {
    Stamp stamp{};
    OffsetRecoveryCandidate mass;
    std::array<ContactView,2> contacts{};
    double verticalImpulseEstimateNs=0,comMarginCm=0;
    double maxPartRelativeSpeedCmS=0,discardedKineticJ=0;
    bool solverAdmission=false;
};
inline bool validRecoveryPolicy(const RecoverySupportPolicy& p) {
    for(double v:{p.maxAngleErrorRad,p.maxOmegaRadS,p.maxAngularMomentum,p.maxRelativeSpeedCmS,
                  p.maxSupportVelocityDeltaCmS,p.maxSupportHeightDeltaCm,p.minNormalZ,p.minFootImpulseNs,
                  p.minVerticalImpulseNs,p.maxVerticalImpulseNs,p.minComMarginCm,
                  p.maxPartRelativeSpeedCmS,p.maxDiscardedKineticJ})
        if(!std::isfinite(v)||v<0)return false;
    return p.maxAngleErrorRad<=3.14159265358979323846&&p.maxOmegaRadS<=.5&&p.maxAngularMomentum<=1&&
        p.minNormalZ>0&&p.minNormalZ<=1&&p.minFootImpulseNs>0&&p.minVerticalImpulseNs>0&&
        p.maxVerticalImpulseNs>=p.minVerticalImpulseNs;
}
// Caller is D9's existing common authority at a confirmed, topology-stable
// frame and supplies the EXACT current rig membership and reviewed stance.
// Clearance must check canonical occupancy AND foreign bodies, excluding
// ONLY the provided rig keys, at this same stamp; a true return is not a
// substitute for the authority's final atomic transition/receipt validation.
template<class Clearance>
inline std::optional<RecoverySupportCandidate> planSupportedRecovery(
        const World& w,const Stamp& current,const Stamp& expected,uint64_t confirmedTick,bool authority,
        std::vector<RecoveryStanceBody> stance,std::array<Key,2> feet,
        const std::vector<Key>& approvedSupports,double capsuleMassKg,float radiusCm,float halfHeightCm,
        const RecoverySupportPolicy& policy,Clearance&& clear) {
    if(!authority||current!=expected||!current.epoch||!current.player||!current.pawnGeneration||
       !current.tick||current.tick!=confirmedTick||current.tick!=w.tick()||current.revision!=w.rev()||
       !validRecoveryPolicy(policy)||stance.size()<2||stance.size()>23||feet[0]==feet[1]||
       approvedSupports.empty()||approvedSupports.size()>23||!std::isfinite(radiusCm)||
       !std::isfinite(halfHeightCm)||radiusCm<10||halfHeightCm<radiusCm+10||halfHeightCm>200)return {};
    std::sort(stance.begin(),stance.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::vector<Key> keys; std::set<uint64_t> ids;
    std::vector<MassPartSample> samples;
    for(const auto& part:stance){
        auto key=part.key;
        if(!key.id||key.epoch!=current.epoch||!ids.insert(key.id).second||!std::isfinite(part.targetRad)||
           std::abs(part.targetRad)>4*3.14159265358979323846)return {};
        const auto id=w.nativeBody(key);
        if(!b2Body_IsValid(id)||!w.bindingValid(key)||b2Body_GetType(id)!=b2_dynamicBody)return {};
        const auto pose=w.pose(key);
        if(!validPose(pose)||std::abs(std::remainder(double(pose.angle)-part.targetRad,2*3.14159265358979323846))>
            policy.maxAngleErrorRad)return {};
        const auto m=b2Body_GetMassData(id);
        keys.push_back(key);samples.push_back({key,pose,{m.mass,cm(m.center),m.rotationalInertia}});
    }
    auto member=[&](Key k){return k.epoch==current.epoch&&ids.contains(k.id);};
    if(!member(feet[0])||!member(feet[1]))return {};
    std::set<uint64_t> supportIds;
    for(auto k:approvedSupports){
        if(!k.id||k.epoch!=current.epoch||member(k)||!supportIds.insert(k.id).second||
           !b2Body_IsValid(w.nativeBody(k))||!w.bindingValid(k))return {};
    }
    auto mass=planOffsetRecovery(samples,capsuleMassKg,policy.maxAngularMomentum,policy.maxOmegaRadS);
    if(!mass)return {};
    RecoverySupportCandidate out{current,*mass};
    for(size_t i=0;i<feet.size();++i){
        const auto c=w.ground(feet[i]);
        if(c.support.epoch!=current.epoch||!supportIds.contains(c.support.id)||
           !finite(c.point)||!finite(c.pointVelocity)||!std::isfinite(c.nx)||!std::isfinite(c.nz)||
           std::abs(std::hypot(c.nx,c.nz)-1.f)>1e-3f||c.nz<policy.minNormalZ||
           !std::isfinite(c.normalImpulse)||c.normalImpulse<policy.minFootImpulseNs)return {};
        const auto footVelocity=w.pointVelocity(feet[i],c.point);
        if(!finite(footVelocity)||std::hypot(double(footVelocity.x)-c.pointVelocity.x,
             double(footVelocity.z)-c.pointVelocity.z)>policy.maxRelativeSpeedCmS)return {};
        out.contacts[i]=c;
        out.verticalImpulseEstimateNs+=double(c.normalImpulse)*c.nz;
    }
    const auto& a=out.contacts[0];const auto& b=out.contacts[1];
    if(out.verticalImpulseEstimateNs<policy.minVerticalImpulseNs||
       out.verticalImpulseEstimateNs>policy.maxVerticalImpulseNs||
       std::abs(double(a.point.z)-b.point.z)>policy.maxSupportHeightDeltaCm||
       std::hypot(double(a.pointVelocity.x)-b.pointVelocity.x,double(a.pointVelocity.z)-b.pointVelocity.z)>
            policy.maxSupportVelocityDeltaCmS)return {};
    // Use both actual load-weighted contact positions, NOT bone origins.
    // COM projection inside the interval is a conservative static criterion;
    // it does not assert dynamic stability under arbitrary disturbances.
    const double lo=std::min(a.point.x,b.point.x),hi=std::max(a.point.x,b.point.x);
    out.comMarginCm=std::min(mass->total.cxCm-lo,hi-mass->total.cxCm);
    if(out.comMarginCm<policy.minComMarginCm||hi<=lo)return {};
    const double ax=mass->total.vxCmS-a.pointVelocity.x,az=mass->total.vzCmS-a.pointVelocity.z;
    const double bx=mass->total.vxCmS-b.pointVelocity.x,bz=mass->total.vzCmS-b.pointVelocity.z;
    if(std::max(std::hypot(ax,az),std::hypot(bx,bz))>policy.maxRelativeSpeedCmS)return {};
    // Capsule retains the mass-weighted COM velocity and discards residual
    // translation/spin. Sum nonnegative terms directly instead of subtracting
    // large nearly equal energies. Equal/opposite limb motion must not cancel
    // in the aggregate and accidentally become a valid recovery.
    for(const auto& part:samples){
        const double dx=.01*(double(part.pose.v.x)-mass->total.vxCmS);
        const double dz=.01*(double(part.pose.v.z)-mass->total.vzCmS);
        const double omega=part.pose.omega;
        const double relativeEnergy=.5*part.mass.massKg*(dx*dx+dz*dz)+
            .5*part.mass.inertiaKgM2*omega*omega;
        if(!std::isfinite(relativeEnergy))return {};
        out.discardedKineticJ+=relativeEnergy;
        for(const auto& c:out.contacts){
            const double speed=std::hypot(double(part.pose.v.x)-c.pointVelocity.x,
                                          double(part.pose.v.z)-c.pointVelocity.z);
            if(!std::isfinite(speed))return {};
            out.maxPartRelativeSpeedCmS=std::max(out.maxPartRelativeSpeedCmS,speed);
        }
    }
    if(!std::isfinite(out.discardedKineticJ)||
       out.discardedKineticJ>policy.maxDiscardedKineticJ||
       out.maxPartRelativeSpeedCmS>policy.maxPartRelativeSpeedCmS)return {};
    if(!clear(w,current,mass->capsuleCenterCm,radiusCm,halfHeightCm,keys)||
       w.tick()!=current.tick||w.rev()!=current.revision)return {};
    return out;
}
} // namespace d32::p3
