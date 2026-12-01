// P3 portable transition candidate. No UObject, no second solver, no global clock writes.
#pragma once
#include "../GP020D32/World32.h"
#include <optional>
#include <limits>
#include <array>

namespace d32::p3 {
enum class Owner : uint8_t { Capsule, Rig };
// Test geometry only: no inferred AST dimensions or mass fractions.
enum class EntryProfile : uint8_t { LegacyFixture, StandingFixture, GetUpFixture };
inline constexpr float getUpJointLimit=2.35f;
struct Stamp {
    uint64_t epoch=0,tick=0,revision=0,player=0,pawnGeneration=0,sequence=0;
    bool operator==(const Stamp&) const=default;
};
struct State {
    Stamp stamp{};
    Owner owner=Owner::Capsule;
    Key capsule{};
    std::array<Key,3> links{};
    std::array<Key,2> joints{};
    uint64_t high=0;
    float radius=0,halfHeight=0,mass=0;
    // Opt-in support fixture only. Legacy three-link public layout retained.
    std::array<Key,2> supportLinks{},supportJoints{}; // foot, arm; ankle, shoulder
    bool operator==(const State&) const=default;
};
inline bool supportRig(const State& s){return s.supportLinks!=std::array<Key,2>{}||s.supportJoints!=std::array<Key,2>{};}
inline std::vector<Key> bodyKeys(const State& s){std::vector<Key> k(s.links.begin(),s.links.end());if(supportRig(s))k.insert(k.end(),s.supportLinks.begin(),s.supportLinks.end());return k;}
inline std::vector<Key> jointKeys(const State& s){std::vector<Key> k(s.joints.begin(),s.joints.end());if(supportRig(s))k.insert(k.end(),s.supportJoints.begin(),s.supportJoints.end());return k;}
struct Part {
    Key key{}; Pose pose{}; XZ half{}; float mass=0,inertia=0;
};
struct Hinge { Key key{},a{},b{}; XZ localA{},localB{}; };
struct EnterPlan {
    State before{},after{};
    std::array<Part,3> parts{};
    std::array<Hinge,2> hinges{};
};
struct RecoveryPlan { State before{},after{}; Pose capsulePose{}; double angularMomentum=0; };
inline bool validPose(const Pose& p) {
    return finite(p.p)&&finite(p.v)&&std::isfinite(p.angle)&&std::isfinite(p.omega)
        && std::hypot(p.v.x,p.v.z)<=10000 && std::abs(p.omega)<=100;
}
inline bool validState(const State& s) {
    if(!s.stamp.epoch||!s.stamp.player||!s.stamp.pawnGeneration||!s.stamp.revision||
       !std::isfinite(s.mass)||!std::isfinite(s.radius)||!std::isfinite(s.halfHeight)||
       s.mass<=0||s.mass>500||s.radius<10||s.halfHeight<s.radius+10||s.halfHeight>200) return false;
    auto validKey=[&](Key k){return k.epoch==s.stamp.epoch&&k.id>0&&k.id<=s.high;};
    if(s.owner==Owner::Capsule)
        return validKey(s.capsule)&&s.links==std::array<Key,3>{}&&s.joints==std::array<Key,2>{}&&!supportRig(s);
    if(s.owner!=Owner::Rig||s.capsule!=Key{})return false;
    std::array<Key,5> all{s.links[0],s.links[1],s.links[2],s.joints[0],s.joints[1]};
    for(size_t i=0;i<all.size();++i)
        if(!validKey(all[i])||(i&&all[i].id<=all[i-1].id))return false;
    if(supportRig(s)){
        const std::array<Key,9> complete{s.links[0],s.links[1],s.links[2],s.supportLinks[0],s.supportLinks[1],s.joints[0],s.joints[1],s.supportJoints[0],s.supportJoints[1]};
        for(size_t i=0;i<complete.size();++i)
            if(!validKey(complete[i])||(i&&complete[i].id<=complete[i-1].id))return false;
    }
    return true;
}
inline bool canTransition(const State& s,const Stamp& expected,bool authority,uint64_t ids) {
    const auto max=std::numeric_limits<uint64_t>::max();
    return authority&&validState(s)&&s.stamp==expected&&s.high<=max-ids&&
        s.stamp.sequence<max&&s.stamp.revision<max;
}
inline std::optional<EnterPlan> enter(const State& s,const Stamp& expected,bool authority,const Pose& capsule,EntryProfile profile=EntryProfile::LegacyFixture) {
    if(!canTransition(s,expected,authority,5)||s.owner!=Owner::Capsule||!validPose(capsule)||
       std::abs(capsule.angle)>.001f||std::abs(capsule.omega)>.001f)return {};
    EnterPlan p; p.before=p.after=s; p.after.owner=Owner::Rig;p.after.capsule={};
    ++p.after.stamp.revision;++p.after.stamp.sequence;
    if(profile!=EntryProfile::LegacyFixture&&profile!=EntryProfile::StandingFixture&&profile!=EntryProfile::GetUpFixture)return {};
    const bool standing=profile==EntryProfile::StandingFixture;
    const bool getUp=profile==EntryProfile::GetUpFixture;
    // Symmetric candidate spans the capsule height with its COM at capsule center.
    // Legacy compact fixture remains byte-for-byte equivalent in its geometry.
    // Get-up candidate replaces the original symmetric lower/trunk/upper
    // approximation with shank, thigh and combined torso/head. Knee/hip
    // flexion supplies leverage while preserving total mass and entry COM.
    // These are mechanically motivated portable test proportions, not AST measurements.
    const std::array<float,3> fraction=getUp?std::array<float,3>{.18f,.24f,.58f}:standing?std::array<float,3>{.30f,.40f,.30f}:std::array<float,3>{.35f,.50f,.15f};
    const std::array<float,3> hh=getUp?std::array<float,3>{s.halfHeight*.225f,s.halfHeight*.275f,s.halfHeight*.50f}:standing?std::array<float,3>{s.halfHeight*.35f,s.halfHeight*.30f,s.halfHeight*.35f}:std::array<float,3>{s.halfHeight*.21f,s.halfHeight*.28f,s.halfHeight*.18f};
    const std::array<float,3> hw=getUp?std::array<float,3>{s.radius*.38f,s.radius*.45f,s.radius*.65f}:standing?std::array<float,3>{s.radius*.55f,s.radius*.75f,s.radius*.55f}:std::array<float,3>{s.radius*.65f,s.radius*.75f,s.radius*.55f};
    std::array<float,3> z{0,hh[0]+hh[1],hh[0]+2*hh[1]+hh[2]};
    float center=0;for(size_t i=0;i<3;++i)center+=z[i]*fraction[i];
    for(size_t i=0;i<3;++i){
        Key k{s.stamp.epoch,++p.after.high};p.after.links[i]=k;
        const float mass=s.mass*fraction[i];
        // Centered rectangle inertia in SI; initial shared linear velocity, zero angular.
        const float inertia=mass*(hw[i]*hw[i]+hh[i]*hh[i])*.0001f/3.f;
        p.parts[i]={k,{{capsule.p.x,capsule.p.z+z[i]-center},capsule.v,0,0},{hw[i],hh[i]},mass,inertia};
    }
    for(size_t i=0;i<2;++i){
        Key k{s.stamp.epoch,++p.after.high};p.after.joints[i]=k;
        p.hinges[i]={k,p.parts[i].key,p.parts[i+1].key,{0,hh[i]},{0,-hh[i+1]}};
    }
    return validState(p.after)?std::optional<EnterPlan>(p):std::nullopt;
}
struct MassState { XZ center{},velocity{}; double mass=0,angular=0; };
inline std::optional<MassState> massState(const State& s,const std::array<Part,3>& actual) {
    if(!validState(s)||s.owner!=Owner::Rig||supportRig(s))return {};
    double mass=0,x=0,z=0,vx=0,vz=0;
    for(size_t i=0;i<3;++i){
        const auto& b=actual[i];
        if(b.key!=s.links[i]||!validPose(b.pose)||!std::isfinite(b.mass)||b.mass<=0||
           !std::isfinite(b.inertia)||b.inertia<=0)return {};
        mass+=b.mass;x+=b.mass*double(b.pose.p.x);z+=b.mass*double(b.pose.p.z);
        vx+=b.mass*double(b.pose.v.x);vz+=b.mass*double(b.pose.v.z);
    }
    if(!std::isfinite(mass)||std::abs(mass-s.mass)>.01)return {};
    x/=mass;z/=mass;vx/=mass;vz/=mass;
    double L=0;
    for(const auto& b:actual){
        L+=b.inertia*double(b.pose.omega)+b.mass*.0001*
            ((b.pose.p.x-x)*(b.pose.v.z-vz)-(b.pose.p.z-z)*(b.pose.v.x-vx));
    }
    if(!std::isfinite(L))return {};
    return MassState{{float(x),float(z)},{float(vx),float(vz)},mass,L};
}
// Clearance must use current authoritative collision revision, excluding ONLY
// these three rig bodies, not the floor, another pawn or a dynamic prop.
// The locked capsule cannot preserve arbitrary L: require a settled upright
// rig before recovery. Never move the candidate center to an arbitrary free spot.
template<class Clearance>
inline std::optional<RecoveryPlan> recover(const State& s,const Stamp& expected,bool authority,
    const std::array<Part,3>& actual,double maxAngularMomentum,Clearance&& clear) {
    if(!canTransition(s,expected,authority,1)||s.owner!=Owner::Rig||
       !std::isfinite(maxAngularMomentum)||maxAngularMomentum<0||maxAngularMomentum>1)return {};
    auto m=massState(s,actual);if(!m||std::abs(m->angular)>maxAngularMomentum)return {};
    for(const auto& p:actual)if(std::abs(p.pose.angle)>.25f||std::abs(p.pose.omega)>.5f)return {};
    if(!clear(s.stamp,m->center,s.radius,s.halfHeight,s.links))return {};
    RecoveryPlan p;p.before=p.after=s;p.after.owner=Owner::Capsule;p.after.links={};p.after.joints={};
    p.after.capsule={s.stamp.epoch,++p.after.high};++p.after.stamp.sequence;++p.after.stamp.revision;
    p.capsulePose={m->center,m->velocity,0,0};p.angularMomentum=m->angular;
    return validState(p.after)?std::optional<RecoveryPlan>(p):std::nullopt;
}
// Equal and opposite pair torques (N m). Caller applies to actual bodies within
// the common microstep; no extra solver step, pose or velocity override.
inline std::optional<float> motor(float angle,float omega,float target,float kp,float kd,float cap) {
    if(!std::isfinite(angle)||!std::isfinite(omega)||!std::isfinite(target)||
       !std::isfinite(kp)||!std::isfinite(kd)||!std::isfinite(cap)||
       kp<0||kd<0||cap<0||cap>500||kp>5000||kd>500||std::abs(omega)>100)return {};
    const double e=std::remainder(double(target)-angle,6.283185307179586);
    return float(std::clamp(kp*e-kd*double(omega),-double(cap),double(cap)));
}
} // namespace d32::p3
