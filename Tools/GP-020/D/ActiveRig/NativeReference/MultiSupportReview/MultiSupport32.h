// Read-only hand/foot support witness for one existing authority World.
// Static flat floor only. No grip, fake support, pose write, solver or clock.
// Caller must supply the complete authority-owned roster; this helper checks
// actual native endpoints/tree and contact identities, not owner registration.
#pragma once
#include "MassTransfer32.h"
#include <map>
#include <set>
namespace d32::p3 {
enum class SupportRole : uint8_t { Other, LeftFoot, RightFoot, LeftHand, RightHand };
struct SupportMember { Key key{}; SupportRole role=SupportRole::Other; };
struct MultiSupportPolicy {
    double minRoleImpulseNs=0,minTotalImpulseNs=0,maxPointRelativeSpeedCmS=0;
    double maxHandLoadFraction=0,maxOtherLoadFraction=0,minFootMarginCm=0;
};
struct RoleSupport {
    double impulseNs=0,leftCm=0,rightCm=0,maxRelativeSpeedCmS=0;
    unsigned points=0;
    void append(double x,double impulse,double speed){
        if(!points)leftCm=rightCm=x;
        else{leftCm=std::min(leftCm,x);rightCm=std::max(rightCm,x);}
        ++points;impulseNs+=impulse;maxRelativeSpeedCmS=std::max(maxRelativeSpeedCmS,speed);
    }
};
struct MultiSupportWitness {
    Stamp stamp{};
    AggregateMass mass{};
    std::array<RoleSupport,5> roles{};
    double totalImpulseNs=0,handLoadFraction=0,otherLoadFraction=0,footMarginCm=0;
    bool handAssisted=false,feetOnlyReady=false,solverAdmission=false;
};
inline bool validMultiSupportPolicy(const MultiSupportPolicy& p){
    for(double x:{p.minRoleImpulseNs,p.minTotalImpulseNs,p.maxPointRelativeSpeedCmS,
                  p.maxHandLoadFraction,p.maxOtherLoadFraction,p.minFootMarginCm})
        if(!std::isfinite(x)||x<0)return false;
    return p.minRoleImpulseNs>0&&p.minTotalImpulseNs>0&&
        p.maxHandLoadFraction<=1&&p.maxOtherLoadFraction<=1;
}
inline std::optional<MultiSupportWitness> readMultiSupport(const World& w,const Stamp& current,
    const Stamp& expected,uint64_t confirmed,bool authority,std::vector<SupportMember> roster,
    const std::vector<Key>& joints,const std::vector<Key>& approvedFloors,const MultiSupportPolicy& p){
    if(!authority||current!=expected||!current.epoch||!current.player||!current.pawnGeneration||
       !current.tick||current.tick!=confirmed||current.tick!=w.tick()||current.revision!=w.rev()||
       roster.size()<4||roster.size()>23||joints.size()!=roster.size()-1||
       approvedFloors.empty()||approvedFloors.size()>23||!validMultiSupportPolicy(p))return {};
    std::sort(roster.begin(),roster.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::set<uint64_t> allIds;
    std::array<unsigned,5> roleCounts{};
    std::vector<b2BodyId> bodies,floors;
    std::vector<MassPartSample> samples;
    for(const auto& part:roster){
        const auto key=part.key;const auto role=static_cast<unsigned>(part.role);
        if(!key.id||key.epoch!=current.epoch||role>=roleCounts.size()||!allIds.insert(key.id).second)return {};
        if(++roleCounts[role]>1&&role!=0)return {};
        const auto id=w.nativeBody(key);
        if(!b2Body_IsValid(id)||!w.bindingValid(key)||b2Body_GetType(id)!=b2_dynamicBody)return {};
        const auto pose=w.pose(key);const auto m=b2Body_GetMassData(id);
        if(!validPose(pose))return {};
        bodies.push_back(id);samples.push_back({key,pose,{m.mass,cm(m.center),m.rotationalInertia}});
    }
    for(unsigned i=1;i<5;++i)if(roleCounts[i]!=1)return {};
    auto mass=aggregateOffsetMass(samples);if(!mass)return {};
    auto bodyIndex=[&](b2BodyId id)->size_t{
        for(size_t i=0;i<bodies.size();++i)if(B2_ID_EQUALS(bodies[i],id))return i;
        return bodies.size();
    };
    // Connected tree proof for supplied roster. No invented constraint
    // endpoints, aliases or caller-declared links without actual native joint.
    std::vector<size_t> parents(bodies.size());for(size_t i=0;i<parents.size();++i)parents[i]=i;
    auto root=[&](size_t i){while(i!=parents[i])i=parents[i];return i;};
    for(auto key:joints){
        if(!key.id||key.epoch!=current.epoch||!allIds.insert(key.id).second)return {};
        const auto j=w.nativeJoint(key);
        if(!b2Joint_IsValid(j)||!w.bindingValid(key)||b2Joint_GetType(j)!=b2_revoluteJoint)return {};
        const auto a=bodyIndex(b2Joint_GetBodyA(j)),b=bodyIndex(b2Joint_GetBodyB(j));
        if(a==b||a==bodies.size()||b==bodies.size()||root(a)==root(b))return {};
        parents[root(b)]=root(a);
    }
    for(auto key:approvedFloors){
        if(!key.id||key.epoch!=current.epoch||!allIds.insert(key.id).second)return {};
        const auto id=w.nativeBody(key);
        if(!b2Body_IsValid(id)||!w.bindingValid(key)||b2Body_GetType(id)!=b2_staticBody)return {};
        floors.push_back(id);
    }
    MultiSupportWitness out;out.stamp=current;out.mass=*mass;
    for(size_t b=0;b<bodies.size();++b){
        const auto id=bodies[b];const int n=b2Body_GetContactCapacity(id);
        if(n<0||n>256)return {};
        std::vector<b2ContactData> data(n);
        if(n)data.resize(b2Body_GetContactData(id,data.data(),n));
        for(const auto& c:data){
            const auto a=b2Shape_GetBody(c.shapeIdA),o=b2Shape_GetBody(c.shapeIdB);
            const bool first=B2_ID_EQUALS(a,id);
            if(!first&&!B2_ID_EQUALS(o,id))return {};
            const auto other=first?o:a;
            if(bodyIndex(other)!=bodies.size())continue; // internal reaction, never external support
            const auto normal=first?b2Neg(c.manifold.normal):c.manifold.normal;
            if(!std::isfinite(normal.x)||!std::isfinite(normal.y))return {};
            for(int i=0;i<c.manifold.pointCount;++i){
                const auto point=c.manifold.points[i];
                if(!std::isfinite(point.separation)||!std::isfinite(point.totalNormalImpulse))return {};
                if(point.separation>.005f||point.totalNormalImpulse<=0)continue;
                // Refuse loaded foreign contact rather than silently treating
                // wall, unknown body, another character or dynamic support as floor.
                if(std::none_of(floors.begin(),floors.end(),[&](auto f){return B2_ID_EQUALS(f,other);})||
                   std::abs(normal.x)>.01f||normal.y<.999f)return {};
                const auto pos=b2OffsetPos(b2Body_GetWorldCenter(other),first?point.anchorB:point.anchorA);
                const auto v=b2Sub(b2Body_GetWorldPointVelocity(id,pos),b2Body_GetWorldPointVelocity(other,pos));
                const auto x=cm(pos);const double speed=100.*std::hypot(double(v.x),v.y);
                if(!finite(x)||!std::isfinite(speed))return {};
                out.roles[static_cast<unsigned>(roster[b].role)].append(x.x,point.totalNormalImpulse*normal.y,speed);
            }
        }
    }
    for(const auto& role:out.roles)out.totalImpulseNs+=role.impulseNs;
    if(!std::isfinite(out.totalImpulseNs))return {};
    if(out.totalImpulseNs<=0)return out;
    const auto& left=out.roles[1];const auto& right=out.roles[2];
    out.handLoadFraction=(out.roles[3].impulseNs+out.roles[4].impulseNs)/out.totalImpulseNs;
    out.otherLoadFraction=out.roles[0].impulseNs/out.totalImpulseNs;
    out.handAssisted=out.roles[3].impulseNs>=p.minRoleImpulseNs||out.roles[4].impulseNs>=p.minRoleImpulseNs;
    if(left.impulseNs>=p.minRoleImpulseNs&&right.impulseNs>=p.minRoleImpulseNs){
        const double lo=std::min(left.leftCm,right.leftCm),hi=std::max(left.rightCm,right.rightCm);
        out.footMarginCm=std::min(out.mass.cxCm-lo,hi-out.mass.cxCm);
        out.feetOnlyReady=hi>lo&&out.totalImpulseNs>=p.minTotalImpulseNs&&
            out.handLoadFraction<=p.maxHandLoadFraction&&out.otherLoadFraction<=p.maxOtherLoadFraction&&
            out.footMarginCm>=p.minFootMarginCm&&
            std::max(left.maxRelativeSpeedCmS,right.maxRelativeSpeedCmS)<=p.maxPointRelativeSpeedCmS;
    }
    // Only a support-stage witness; CP02 angular/energy/clearance and the
    // authority's atomic transition remain independently mandatory.
    return out;
}
}
