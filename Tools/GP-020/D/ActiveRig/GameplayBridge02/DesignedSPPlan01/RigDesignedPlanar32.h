// GP-020-RIG DEC001/B: authored SP planar profile, SI units, value-only.
// No Chaos angular settings, no PT access, no world mutation or owner permit.
// All entries are explicit design choices for named actual attachment pairs.
#pragma once
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <cstddef>
namespace d32::p3::designedSP {
struct Vec {
    double x=0,z=0;
    Vec operator+(Vec b)const{return {x+b.x,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,z-b.z};}
    Vec operator*(double k)const{return {x*k,z*k};}
};
inline bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.z);}
inline double norm(Vec v){return std::hypot(v.x,v.z);}
inline double cross(Vec a,Vec b){return a.x*b.z-a.z*b.x;}
inline Vec tangent(Vec v){return {-v.z,v.x};} // +X toward +Z, world -Y
inline constexpr std::array<std::string_view,23> bones={
    "pelvis","spine_01","spine_02","spine_03","spine_04","spine_05",
    "clavicle_l","upperarm_l","lowerarm_l","hand_l","clavicle_r","upperarm_r","lowerarm_r","hand_r",
    "neck_01","head","thigh_l","calf_l","foot_l","thigh_r","calf_r","foot_r","neck_02"};
enum class JointType { LimitedPlanarRevolute };
struct JointRule {
    std::string_view name; int child,parent; JointType type;
    double halfRange,maxTorque,maxWork; // rad, N m, J/tick; drive initially OFF
};
inline constexpr auto R=JointType::LimitedPlanarRevolute;
// Symmetric travel about the captured zero-angle COM/XZ frame. This is
// an initial passive fall profile, not anatomical flexion or a get-up target.
inline constexpr std::array<JointRule,22> rules={{
    {"UserConstraint_0",1,0,R,.24,35,1},{"UserConstraint_1",2,1,R,.24,35,1},
    {"UserConstraint_2",3,2,R,.24,35,1},{"UserConstraint_3",4,3,R,.24,35,1},
    {"UserConstraint_4",5,4,R,.30,35,1},
    {"UserConstraint_5",6,5,R,.35,12,.3},{"UserConstraint_6",7,6,R,1.35,25,.8},
    {"UserConstraint_7",8,7,R,1.45,18,.5},{"UserConstraint_8",9,8,R,.60,5,.15},
    {"clavicle_r",10,5,R,.35,12,.3},{"upperarm_r",11,10,R,1.35,25,.8},
    {"lowerarm_r",12,11,R,1.45,18,.5},{"hand_r",13,12,R,.60,5,.15},
    {"UserConstraint_9",14,5,R,.35,10,.3},
    {"UserConstraint_11",16,0,R,1.20,70,2},{"UserConstraint_12",17,16,R,1.40,50,1.5},
    {"UserConstraint_13",18,17,R,.55,25,.7},{"thigh_r",19,0,R,1.20,70,2},
    {"calf_r",20,19,R,1.40,50,1.5},{"foot_r",21,20,R,.55,25,.7},
    {"UserConstraint",22,14,R,.30,8,.2},{"UserConstraint_10",15,22,R,.40,8,.2}
}};
inline constexpr double anchorMaxM=.005; // new designed profile initial closure; not old mapper tolerance
inline constexpr double linearDamping=.15,angularDamping=.5,friction=.65,restitution=0;
struct BodyInput {int id=-1;std::string bone;Vec center{};double mass=0,inertia=0;bool kinematic=false;};
struct JointInput {int id=-1;std::string name;int child=-1,parent=-1;Vec anchorA{},anchorB{};bool sourceBound=false;};
struct CapsuleInput {Vec center{},velocity{};double mass=0,angle=0,omega=0;};
struct BodyPlan {Vec center{},velocity{};double mass=0,inertia=0,omega=0;};
struct JointPlan {JointRule rule{};Vec anchorA{},anchorB{};double residual=0;};
struct Plan {
    std::array<BodyPlan,23> bodies{};std::array<JointPlan,22> joints{};
    Vec center{},momentum{};double mass=0,scale=0,angularMomentum=0,maxResidual=0;
    // Explicit design: all 253 self pairs suppressed, only verified terrain
    // may become an environment contact. No mask assignment/permission here.
    bool selfCollision=false,terrainOnly=true,drivesEnabled=false;
};
struct Result {bool ok=false;const char* gap="NOT_BUILT";int index=-1;Plan plan{};};
inline Result build(const CapsuleInput& cap,const std::array<BodyInput,23>& b,
                    const std::array<JointInput,22>& j){
    Result out;auto fail=[&](const char* why,int index=-1){out.gap=why;out.index=index;return out;};
    if(!finite(cap.center)||!finite(cap.velocity)||!std::isfinite(cap.mass)||cap.mass<=0||cap.mass>500||
       !std::isfinite(cap.angle)||!std::isfinite(cap.omega)||cap.angle!=0||cap.omega!=0||norm(cap.velocity)>100)
        return fail("CAPSULE_INPUT");
    Plan p;double sourceMass=0;Vec weighted{};
    for(std::size_t i=0;i<b.size();++i){
        const auto& x=b[i];
        if(x.id!=int(i)||x.bone!=bones[i]||!x.kinematic||!finite(x.center)||
           !std::isfinite(x.mass)||x.mass<=0||!std::isfinite(x.inertia)||x.inertia<=0)
            return fail("BODY_IDENTITY_OR_SOURCE",int(i));
        sourceMass+=x.mass;weighted=weighted+x.center*x.mass;
    }
    p.scale=cap.mass/sourceMass;p.center=weighted*(1/sourceMass);
    if(!std::isfinite(p.scale)||p.scale<.5||p.scale>2||!finite(p.center))return fail("MASS_SCALE");
    // Preserve measured body centers and inertia proportions; normalize to
    // the actual capsule mass, not asset mass as a second source of momentum.
    double polar=0;for(std::size_t i=0;i<b.size();++i){
        const auto& x=b[i];auto& y=p.bodies[i];y.center=x.center;y.mass=x.mass*p.scale;y.inertia=x.inertia*p.scale;
        const Vec r=x.center-p.center;polar+=y.inertia+y.mass*cross(r,tangent(r));p.mass+=y.mass;
    }
    const Vec target=cap.velocity*cap.mass;
    // Locked capsule has zero spin. Preserve angular momentum about its
    // center even when measured rig COM differs, without moving any body.
    if(!std::isfinite(polar)||polar<=0)return fail("POLAR_INERTIA");
    const double omega=-cross(p.center-cap.center,target)/polar;
    if(!std::isfinite(omega)||std::abs(omega)>2)return fail("ENTRY_ANGULAR_BUDGET");
    for(auto& x:p.bodies){
        x.omega=omega;x.velocity=cap.velocity+tangent(x.center-p.center)*omega;
        if(!finite(x.velocity)||norm(x.velocity)>100)return fail("ENTRY_VELOCITY");
        const Vec q=x.velocity*x.mass;p.momentum=p.momentum+q;
        p.angularMomentum+=x.inertia*x.omega+cross(x.center-cap.center,q);
    }
    if(!finite(p.momentum)||!std::isfinite(p.angularMomentum)||std::abs(p.mass-cap.mass)>1e-8*cap.mass||
       norm(p.momentum-target)>1e-8*(1+norm(target))||std::abs(p.angularMomentum)>1e-8*(1+norm(target)))
        return fail("MOMENTUM_CLOSURE");
    for(std::size_t i=0;i<j.size();++i){
        const auto& x=j[i];const auto& rule=rules[i];
        if(x.id!=int(i)||x.name!=rule.name||x.child!=rule.child||x.parent!=rule.parent||!x.sourceBound||
           !finite(x.anchorA)||!finite(x.anchorB))return fail("JOINT_IDENTITY_OR_ANCHOR",int(i));
        const auto a=b[rule.child].center+x.anchorA,bb=b[rule.parent].center+x.anchorB;
        const double residual=norm(a-bb);
        if(!std::isfinite(residual)||residual>anchorMaxM)return fail("ANCHOR_CLOSURE",int(i));
        p.joints[i]={rule,x.anchorA,x.anchorB,residual};if(residual>p.maxResidual)p.maxResidual=residual;
    }
    out.ok=true;out.gap="DESIGNED_PLAN_VALUE_ONLY";out.plan=p;return out;
}
} // namespace d32::p3::designedSP
