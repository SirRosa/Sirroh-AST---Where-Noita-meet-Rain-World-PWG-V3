// DEC-003 opt-in five-body physical fixture. A flat foot supplies a real
// support polygon; a shoulder-hinged arm can plant against the floor.
// Both exist at entry; there are no temporary anchors or extra worlds.
// All numbers are experimental mechanics, not AST measurements.
#pragma once
#include "ActiveRig32.h"
namespace d32::p3 {
inline constexpr std::array<std::array<size_t,2>,4> supportPairs{{{0,1},{1,2},{3,0},{2,4}}};
inline constexpr std::array<float,4> supportLimits{2.35f,2.35f,1.45f,2.7f};
struct SupportEnterPlan { State after{}; std::array<Part,5> parts{};std::array<Hinge,4> hinges{};};
inline std::optional<SupportEnterPlan> enterSupport(const State& s,const Stamp& expected,bool authority,const Pose& capsule){
    if(!canTransition(s,expected,authority,9)||s.owner!=Owner::Capsule||!validPose(capsule)||
       std::abs(capsule.angle)>.001f||std::abs(capsule.omega)>.001f)return {};
    SupportEnterPlan p;p.after=s;p.after.owner=Owner::Rig;p.after.capsule={};
    ++p.after.stamp.revision;++p.after.stamp.sequence;
    const float h=s.halfHeight,r=s.radius;
    const std::array<float,5> fraction{.20f,.27f,.39f,.07f,.07f};
    const std::array<XZ,5> half{{{r*.38f,h*.225f},{r*.45f,h*.275f},{r*.65f,h*.475f},{r*.90f,h*.0625f},{r*.22f,h*.3375f}}};
    const float foot=half[3].z,shank=2*foot+half[0].z,thigh=shank+half[0].z+half[1].z,torso=thigh+half[1].z+half[2].z;
    const XZ shoulder{half[2].x,half[2].z*.75f};
    const XZ handAnchor{-half[4].x,half[4].z};
    const std::array<XZ,5> loc{{{0,shank},{0,thigh},{0,torso},{0,foot},{shoulder.x-handAnchor.x,torso+shoulder.z-handAnchor.z}}};
    XZ center{};for(size_t i=0;i<5;++i){center.x+=loc[i].x*fraction[i];center.z+=loc[i].z*fraction[i];}
    for(size_t i=0;i<5;++i){
        Key k{s.stamp.epoch,++p.after.high};if(i<3)p.after.links[i]=k;else p.after.supportLinks[i-3]=k;
        const float mass=s.mass*fraction[i];
        p.parts[i]={k,{{capsule.p.x+loc[i].x-center.x,capsule.p.z+loc[i].z-center.z},capsule.v,0,0},half[i],mass,mass*(half[i].x*half[i].x+half[i].z*half[i].z)*.0001f/3};
    }
    const std::array<XZ,4> a{{{0,half[0].z},{0,half[1].z},{0,half[3].z},shoulder}};
    const std::array<XZ,4> b{{{0,-half[1].z},{0,-half[2].z},{0,-half[0].z},handAnchor}};
    for(size_t i=0;i<4;++i){
        Key k{s.stamp.epoch,++p.after.high};if(i<2)p.after.joints[i]=k;else p.after.supportJoints[i-2]=k;
        p.hinges[i]={k,p.parts[supportPairs[i][0]].key,p.parts[supportPairs[i][1]].key,a[i],b[i]};
    }
    return validState(p.after)?std::optional<SupportEnterPlan>(p):std::nullopt;
}
inline std::optional<MassState> supportMassState(const State& s,const std::array<Part,5>& actual){
    if(!validState(s)||s.owner!=Owner::Rig||!supportRig(s))return {};
    const auto keys=bodyKeys(s);
    double mass=0,x=0,z=0,vx=0,vz=0;
    for(size_t i=0;i<5;++i){const auto& b=actual[i];
        if(b.key!=keys[i]||!validPose(b.pose)||!std::isfinite(b.mass)||b.mass<=0||!std::isfinite(b.inertia)||b.inertia<=0)return {};
        mass+=b.mass;x+=b.mass*double(b.pose.p.x);z+=b.mass*double(b.pose.p.z);vx+=b.mass*double(b.pose.v.x);vz+=b.mass*double(b.pose.v.z);
    }
    if(!std::isfinite(mass)||std::abs(mass-s.mass)>.01)return {};
    x/=mass;z/=mass;vx/=mass;vz/=mass;
    double L=0;for(auto& b:actual)L+=b.inertia*double(b.pose.omega)+b.mass*.0001*((b.pose.p.x-x)*(b.pose.v.z-vz)-(b.pose.p.z-z)*(b.pose.v.x-vx));
    if(!std::isfinite(L))return {};
    return MassState{{float(x),float(z)},{float(vx),float(vz)},mass,L};
}
template<class Clearance>
inline std::optional<RecoveryPlan> recoverSupport(const State& s,const Stamp& expected,bool authority,const std::array<Part,5>& actual,double maxL,Clearance&& clear){
    if(!canTransition(s,expected,authority,1)||!std::isfinite(maxL)||maxL<0||maxL>1)return {};
    auto m=supportMassState(s,actual);if(!m||std::abs(m->angular)>maxL)return {};
    for(auto& p:actual)if(std::abs(p.pose.angle)>.25f||std::abs(p.pose.omega)>.5f)return {};
    if(!clear(s.stamp,m->center,s.radius,s.halfHeight,bodyKeys(s)))return {};
    RecoveryPlan p;p.before=p.after=s;p.after.owner=Owner::Capsule;p.after.links={};p.after.joints={};p.after.supportLinks={};p.after.supportJoints={};
    p.after.capsule={s.stamp.epoch,++p.after.high};++p.after.stamp.sequence;++p.after.stamp.revision;
    p.capsulePose={m->center,m->velocity,0,0};p.angularMomentum=m->angular;
    return validState(p.after)?std::optional<RecoveryPlan>(p):std::nullopt;
}
// Test-only contact-derived ankle controller. Uses the loaded external
// manifold and geometry, not an imaginary pin or force on the COM.
struct BalanceInput {
    float mass=0,heightM=0,dxM=0,vxMps=0,contactMinM=0,contactMaxM=0,copM=0,gravity=0;
};
struct BalancePlan {float torque=0,desiredCopM=0;};
inline std::optional<BalancePlan> planBalance(const BalanceInput& x){
    if(!std::isfinite(x.mass)||x.mass<=0||x.mass>500||!std::isfinite(x.heightM)||x.heightM<.2f||
       !std::isfinite(x.dxM)||!std::isfinite(x.vxMps)||!std::isfinite(x.contactMinM)||!std::isfinite(x.contactMaxM)||
       !std::isfinite(x.copM)||x.contactMinM>x.contactMaxM||x.copM<x.contactMinM-.0001f||x.copM>x.contactMaxM+.0001f||
       !std::isfinite(x.gravity)||x.gravity<=0)return {};
    // Linear inverted-pendulum capture point, plus position feedback.
    // COM displacement, relative to the ankle, plus bounded velocity
    // damping; gravity-induced moment is included in target CoP.
    const double omega=std::sqrt(double(x.gravity)/x.heightM);
    const double demand=2*double(x.dxM)+2*double(x.vxMps)/omega;
    const float cop=float(std::clamp(demand,double(x.contactMinM),double(x.contactMaxM)));
    const float torque=std::clamp(x.mass*x.gravity*cop,-140.f,140.f);
    return BalancePlan{torque,cop};
}
inline std::optional<PlannedImpulse> boundedAnkleImpulse(float torque,double relativeOmega,double invInertia){
    if(!std::isfinite(torque)||std::abs(torque)>140||!std::isfinite(relativeOmega)||std::abs(relativeOmega)>100||
       !std::isfinite(invInertia)||invInertia<=0)return {};
    constexpr double work=5;
    const double v=std::abs(relativeOmega);
    const double maxJ=2*work/(v+std::sqrt(v*v+2*invInertia*work));
    const float j=float(std::copysign(std::min(std::abs(double(torque))*activeDt,maxJ),torque));
    return PlannedImpulse{j,float(v*std::abs(double(j))+.5*double(j)*j*invInertia)};
}
struct SupportCommand {Stamp completed{};std::array<DriveTarget,4> targets{};bool contactBalance=false;};
struct SupportSample {std::array<float,4> torques{},workBounds{};float reactionError=0;bool balanceLoaded=false;float requestedAnkleNm=0,actualCopM=0,desiredCopM=0,contactMinM=0,contactMaxM=0;};
}
