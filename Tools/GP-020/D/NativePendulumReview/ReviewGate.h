// Portable review oracle only. No UE/AST lifecycle or runtime integration.
#pragma once
#include "AuthorityReceipt32.h"
#include "CrateProjection32.h"
#include <string>
namespace pendulum_review {
using namespace d32;
enum class Role { Root, Trigger, Other };
enum class Collision { None, Query, Physics };
enum class Pawn { Ignore, Overlap, Block };
struct Actor {
    std::string path, parent, exactClass;
    bool movementRep=false, nativeIntent=false;
    bool operator==(const Actor&) const=default;
};
struct Part {
    std::string actor, path, exactClass, templateId;
    Role role=Role::Other;
    Collision collision=Collision::None;
    Pawn pawn=Pawn::Ignore;
    bool simulate=false;
    bool operator==(const Part&) const=default;
};
struct Manifest {
    std::vector<Actor> actors;
    std::vector<Part> parts;
    bool operator==(const Manifest&) const=default;
};
inline bool closure(const Manifest& trusted,const Manifest& observed){
    // Exact independently collected canonical path/class/template inventory. Missing
    // evidence is rejection, not an empty approved closure. Fixtures are not assets.
    if(trusted!=observed||observed.actors.empty()||observed.actors.size()>128||observed.parts.size()>512)return false;
    std::set<std::string> actors,parts;
    size_t rootActors=0,roots=0,triggers=0;
    for(const auto& a:observed.actors){
        if(a.path.empty()||a.exactClass.empty()||a.movementRep||a.nativeIntent||!actors.insert(a.path).second)return false;
        if(a.parent.empty())++rootActors;
        else if(a.parent==a.path||!actors.contains(a.parent))return false; // parent-first, no cycles
    }
    if(rootActors!=1||!observed.actors.front().parent.empty())return false;
    const auto& root=observed.actors.front().path;
    std::set<std::string> triggerNames;
    for(const auto& p:observed.parts){
        if(!actors.contains(p.actor)||p.path.empty()||p.exactClass.empty()||p.templateId.empty()||
           !parts.insert(p.actor+"/"+p.path).second||p.simulate||p.collision==Collision::Physics)return false;
        if(p.role==Role::Root){
            ++roots;if(p.actor!=root||p.path!="PullPushObject"||p.collision!=Collision::Query||p.pawn!=Pawn::Ignore)return false;
        }else if(p.role==Role::Trigger){
            ++triggers;
            if(p.actor!=root||p.collision!=Collision::Query||p.pawn!=Pawn::Overlap||
               (p.path!="ObjeBackTrigger"&&p.path!="ObjeFrontTrigger"&&p.path!="ObjeLeftTrigger"&&p.path!="ObjeRightTrigger")||
               !triggerNames.insert(p.path).second)return false;
        }else if(p.collision==Collision::Query&&p.pawn!=Pawn::Ignore)return false;
    }
    return roots==1&&triggers==4;
}
struct Physical {
    float mass=0, inertia=0, linearDamping=0, angularDamping=0;
    XZ localCOM{}; // metres; mass data center is relative to body origin
};
inline bool near(float a,float b,float tolerance){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=tolerance;}
inline bool samePhysical(const Physical& a,const Physical& b){
    return a.mass>0&&a.inertia>0&&b.mass>0&&b.inertia>0&&
        near(a.mass,b.mass,.001f)&&near(a.inertia,b.inertia,.001f)&&
        near(a.localCOM.x,b.localCOM.x,.00001f)&&near(a.localCOM.z,b.localCOM.z,.00001f)&&
        near(a.linearDamping,b.linearDamping,.00001f)&&near(a.angularDamping,b.angularDamping,.00001f);
}
inline std::optional<Physical> readPhysical(const World& world,Key k){
    auto b=world.nativeBody(k);if(!b2Body_IsValid(b)||b2Body_GetType(b)!=b2_dynamicBody)return {};
    const auto m=b2Body_GetMassData(b);
    return Physical{m.mass,m.rotationalInertia,b2Body_GetLinearDamping(b),b2Body_GetAngularDamping(b),{m.center.x,m.center.y}};
}
// Existing v1 reconstruction cannot reproduce custom mass data or damping.
// This independently checks the live solver representation against the exact
// descriptor that World::box reconstructs; never treats authored mass as live reference.
inline bool representableV1(const World& world,Key key,XZ half,float mass){
    if(!finite(half)||half.x<1||half.z<1||!std::isfinite(mass)||mass<=0)return false;
    auto actual=readPhysical(world,key);const float inertia=mass*(half.x*half.x+half.z*half.z)*.0001f/3.f;
    return actual&&samePhysical(*actual,{mass,inertia,0,0,{}});
}
struct Identity {
    Key anchor{},rod{},bob{},hingeA{},hingeB{};
    bool operator==(const Identity&)const=default;
};
struct Frame {
    uint64_t epoch=0,frame=0,revision=0,sequence=0;
    Identity identity{};
    Pose rod{},bob{};
};
inline bool samePose(const Pose& a,const Pose& b){
    return a.p.x==b.p.x&&a.p.z==b.p.z&&a.v.x==b.v.x&&a.v.z==b.v.z&&a.angle==b.angle&&a.omega==b.omega;
}
inline bool validIdentity(const Identity& i,uint64_t epoch){
    std::set<uint64_t> ids;
    for(Key k:{i.anchor,i.rod,i.bob,i.hingeA,i.hingeB})if(k.epoch!=epoch||!k.id||!ids.insert(k.id).second)return false;
    return true;
}
enum class Result { Rejected, Accepted, Duplicate };
// Logical publication only: actual UE multi-component transform transaction,
// overlap deferral and solver-removal barrier remain unimplemented.
class PairGate {
    Identity trusted;
    uint64_t epoch;
    bool active=false,retired=false;
    std::optional<Frame> pair;
public:
    PairGate(Identity i,uint64_t e):trusted(i),epoch(e){}
    bool activate(const Manifest& expected,const Manifest& authority,const Manifest& client,
                  bool approvedClassAndGraph,bool approvedReference,bool installedCompleteSolver){
        if(active||retired||!epoch||!validIdentity(trusted,epoch)||!approvedClassAndGraph||
           !approvedReference||!installedCompleteSolver||!closure(expected,authority)||!closure(expected,client))return false;
        active=true;return true;
    }
    Result publish(const Frame& f){
        if(!active||retired||f.epoch!=epoch||f.identity!=trusted||!f.revision||!f.sequence||
           !topology::motion(f.rod)||!topology::motion(f.bob))return Result::Rejected;
        if(pair){
            if(f.sequence==pair->sequence&&f.frame==pair->frame&&f.revision==pair->revision&&
               samePose(f.rod,pair->rod)&&samePose(f.bob,pair->bob))return Result::Duplicate;
            if(f.sequence<=pair->sequence||f.frame<=pair->frame||f.revision!=pair->revision)return Result::Rejected;
        }
        pair=f;return Result::Accepted;
    }
    std::optional<Frame> sample(Key support,uint64_t requestedEpoch,uint64_t frame,uint64_t rev)const{
        if(!active||retired||!pair||support!=trusted.bob||requestedEpoch!=epoch||pair->frame!=frame||pair->revision!=rev)return {};
        return pair;
    }
    Result anchorLost(Key k,uint64_t tick,uint64_t rev,bool authoritative){
        if(!authoritative||k!=trusted.anchor)return Result::Rejected;
        if(retired)return lossTick==tick&&lossRevision==rev?Result::Duplicate:Result::Rejected;
        if(!active||!pair||tick<=pair->frame||rev<=pair->revision)return Result::Rejected;
        active=false;retired=true;pair.reset();lossTick=tick;lossRevision=rev;return Result::Accepted;
    }
    // Never let a retired assembly resume on receipt of delayed pair or duplicate
    // admission. A new approved identity/epoch and owner barrier are required.
private:
    uint64_t lossTick=0,lossRevision=0;
};
}
