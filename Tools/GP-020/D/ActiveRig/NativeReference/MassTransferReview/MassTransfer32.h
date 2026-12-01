// Review-only extension of massState for offset COM. One existing world.
// Does not grant geometry/contact admission, perform transitions or move a live body.
#pragma once
#include "ProjectedBody32.h"
#include <set>

namespace d32::p3 {
struct MassPartSample{Key key{};Pose pose{};ProjectedMass mass{};};
struct AggregateMass{
    double massKg=0,cxCm=0,czCm=0,vxCmS=0,vzCmS=0,pxKgMS=0,pzKgMS=0;
    double angularKgM2S=0,kineticJ=0;
};
inline std::array<double,2> actualCom(const MassPartSample& p){
    const double c=std::cos(double(p.pose.angle)),s=std::sin(double(p.pose.angle));
    return {p.pose.p.x+c*p.mass.localComCm.x-s*p.mass.localComCm.z,
            p.pose.p.z+s*p.mass.localComCm.x+c*p.mass.localComCm.z};
}
inline std::optional<AggregateMass> aggregateOffsetMass(std::vector<MassPartSample> parts){
    if(parts.empty()||parts.size()>23)return {};
    const auto epoch=parts[0].key.epoch;std::set<uint64_t> seen;
    std::sort(parts.begin(),parts.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    AggregateMass out;
    for(const auto& p:parts){
        if(!epoch||p.key.epoch!=epoch||!p.key.id||!seen.insert(p.key.id).second||
           !validPose(p.pose)||!validProjectedMass(p.mass))return {};
        const auto x=actualCom(p);const double m=p.mass.massKg;
        out.massKg+=m;out.cxCm+=m*x[0];out.czCm+=m*x[1];
        out.vxCmS+=m*p.pose.v.x;out.vzCmS+=m*p.pose.v.z;
    }
    if(!std::isfinite(out.massKg)||out.massKg<=0||out.massKg>500)return {};
    out.cxCm/=out.massKg;out.czCm/=out.massKg;out.pxKgMS=.01*out.vxCmS;out.pzKgMS=.01*out.vzCmS;
    out.vxCmS/=out.massKg;out.vzCmS/=out.massKg;
    for(const auto& p:parts){const auto x=actualCom(p);const auto m=p.mass.massKg;
        const double dx=.01*(x[0]-out.cxCm),dz=.01*(x[1]-out.czCm);
        const double vx=.01*p.pose.v.x,vz=.01*p.pose.v.z,omega=p.pose.omega;
        out.angularKgM2S+=p.mass.inertiaKgM2*omega+m*(dx*vz-dz*vx);
        out.kineticJ+=.5*m*(vx*vx+vz*vz)+.5*p.mass.inertiaKgM2*omega*omega;
    }
    for(double x:{out.cxCm,out.czCm,out.vxCmS,out.vzCmS,out.pxKgMS,out.pzKgMS,out.angularKgM2S,out.kineticJ})
        if(!std::isfinite(x))return {};
    return out;
}
struct LockedCapsuleSample{Key key{};double massKg=0;XZ centerCm{},comVelocityCmS{};double angularVelocityRadS=0;};
// Numerical tolerances only. Never scale body masses to hide mismatch.
inline bool massMatches(double a,double b){return std::isfinite(a)&&std::isfinite(b)&&
    a>0&&b>0&&std::abs(a-b)<=std::max(1e-6,std::abs(b)*1e-7);}
struct OffsetEntryCandidate{std::vector<MassPartSample> parts;AggregateMass total;bool solverAdmission=false;};
inline std::optional<OffsetEntryCandidate> planOffsetEntry(const LockedCapsuleSample& source,
                                                            std::vector<MassPartSample> relative){
    if(!source.key.epoch||!source.key.id||!std::isfinite(source.massKg)||source.massKg<=0||source.massKg>500||
       !finite(source.centerCm)||!finite(source.comVelocityCmS)||source.angularVelocityRadS!=0||
       relative.size()<2||relative.size()>23)return {};
    // Input origins/angles are explicit relative authored candidate. Do not
    // preserve any guessed old velocity or silently reuse retired capsule key.
    for(auto& p:relative){
        if(p.key.epoch!=source.key.epoch||p.key.id<=source.key.id||p.pose.v.x!=0||p.pose.v.z!=0||p.pose.omega!=0)return {};
    }
    auto before=aggregateOffsetMass(relative);if(!before||!massMatches(before->massKg,source.massKg))return {};
    const double dx=source.centerCm.x-before->cxCm,dz=source.centerCm.z-before->czCm;
    for(auto& p:relative){p.pose.p={float(p.pose.p.x+dx),float(p.pose.p.z+dz)};p.pose.v=source.comVelocityCmS;}
    auto after=aggregateOffsetMass(relative);if(!after||std::hypot(after->cxCm-source.centerCm.x,after->czCm-source.centerCm.z)>.001||
       std::hypot(after->vxCmS-source.comVelocityCmS.x,after->vzCmS-source.comVelocityCmS.z)>1e-6||
       std::abs(after->angularKgM2S)>1e-7)return {};
    return OffsetEntryCandidate{std::move(relative),*after,false};
}
struct OffsetRecoveryCandidate{XZ capsuleCenterCm{},comVelocityCmS{};AggregateMass total;bool solverAdmission=false;};
inline std::optional<OffsetRecoveryCandidate> planOffsetRecovery(const std::vector<MassPartSample>& actual,
        double capsuleMassKg,double maxAngularMomentumKgM2S,double maxBodyOmegaRadS){
    // This is ONLY mass/kinematic feasibility. Existing canonical clearance,
    // support, orientation, authority, ownership and history gates remain
    // mandatory; this does not authorize or mutate recovery.
    if(!std::isfinite(maxAngularMomentumKgM2S)||maxAngularMomentumKgM2S<0||maxAngularMomentumKgM2S>1||
       !std::isfinite(maxBodyOmegaRadS)||maxBodyOmegaRadS<0||maxBodyOmegaRadS>.5||
       actual.size()<2)return {};
    for(const auto& p:actual)if(std::abs(double(p.pose.omega))>maxBodyOmegaRadS)return {};
    auto m=aggregateOffsetMass(actual);if(!m||!massMatches(m->massKg,capsuleMassKg)||
       std::abs(m->angularKgM2S)>maxAngularMomentumKgM2S)return {};
    return OffsetRecoveryCandidate{{float(m->cxCm),float(m->czCm)},{float(m->vxCmS),float(m->vzCmS)},*m,false};
}
}
