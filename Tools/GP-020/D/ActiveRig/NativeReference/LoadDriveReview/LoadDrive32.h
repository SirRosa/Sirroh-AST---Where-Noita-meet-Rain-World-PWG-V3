// REVIEW ONLY: quasi-static vertical reaction estimate for a supported
// native tree. Not a dynamics solution or measured force. Read the one
// existing World and use only existing bounded reciprocal actuators.
#pragma once
#include "MultiSupport32.h"
#include "PartialTreeDrive32.h"
namespace d32::p3 {
struct StaticLoadBody {Key key{};double massKg=0,xCm=0;};
struct StaticLoadEdge {Key key{},parent{},child{};double anchorXCm=0;};
struct StaticFoot {Key key{};double xCm=0;};
struct StaticJointDemand {Key key{};double torqueNm=0;};
struct StaticLoadEstimate {
    double weightN=0,gravityXCm=0,leftN=0,rightN=0,totalAbsTorqueNm=0;
    std::vector<StaticJointDemand> demands;
};
inline std::optional<StaticLoadEstimate> estimateVerticalStatics(
        std::vector<StaticLoadBody> bodies,std::vector<StaticLoadEdge> edges,
        StaticFoot left,StaticFoot right,double gravityMS2){
    if(bodies.size()<2||bodies.size()>23||edges.size()!=bodies.size()-1||
       !std::isfinite(gravityMS2)||gravityMS2<=0||
       !std::isfinite(left.xCm)||!std::isfinite(right.xCm)||left.xCm>=right.xCm||
       left.key==right.key)return {};
    std::sort(bodies.begin(),bodies.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::sort(edges.begin(),edges.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    const auto epoch=bodies.front().key.epoch;std::set<uint64_t> allIds;
    std::map<uint64_t,size_t> by;
    StaticLoadEstimate out;double weightedX=0;
    for(size_t i=0;i<bodies.size();++i){
        auto& b=bodies[i];
        if(!epoch||!b.key.id||b.key.epoch!=epoch||!allIds.insert(b.key.id).second||
           !std::isfinite(b.massKg)||b.massKg<=0||!std::isfinite(b.xCm))return {};
        by.emplace(b.key.id,i);out.weightN+=b.massKg*gravityMS2;
        weightedX+=b.massKg*gravityMS2*b.xCm;
    }
    if(!std::isfinite(out.weightN)||out.weightN<=0||!std::isfinite(weightedX)||
       left.key.epoch!=epoch||right.key.epoch!=epoch||!by.contains(left.key.id)||!by.contains(right.key.id))return {};
    out.gravityXCm=weightedX/out.weightN;
    // At the two chosen observed contact centers, vertical-only reaction
    // must be nonnegative and balance the total weight AND its moment.
    // Other CoP choices or friction might be feasible; refusal is local.
    if(out.gravityXCm<left.xCm||out.gravityXCm>right.xCm)return {};
    out.rightN=out.weightN*(out.gravityXCm-left.xCm)/(right.xCm-left.xCm);
    out.leftN=out.weightN-out.rightN;
    if(!std::isfinite(out.leftN)||!std::isfinite(out.rightN)||out.leftN<0||out.rightN<0)return {};
    std::vector<size_t> roots(bodies.size());
    std::iota(roots.begin(),roots.end(),0);
    auto root=[&](size_t k){while(k!=roots[k])k=roots[k];return k;};
    std::vector<std::vector<std::pair<size_t,size_t>>> adj(bodies.size());
    for(size_t i=0;i<edges.size();++i){
        const auto& e=edges[i];
        if(!e.key.id||e.key.epoch!=epoch||!allIds.insert(e.key.id).second||
           e.parent.epoch!=epoch||e.child.epoch!=epoch||!by.contains(e.parent.id)||
           !by.contains(e.child.id)||e.parent==e.child||!std::isfinite(e.anchorXCm))return {};
        const auto a=by.at(e.parent.id),b=by.at(e.child.id);
        if(root(a)==root(b))return {};
        roots[root(b)]=root(a);adj[a].push_back({b,i});adj[b].push_back({a,i});
    }
    // Cut each actual tree edge; the actuator on the child side must
    // oppose the external moment about that hinge. x*Fz in metres/N.
    // Vertical-only statics neglect inertia, tangential reactions,
    // passive constraints/limits and contact changes, by construction.
    for(size_t i=0;i<edges.size();++i){
        const auto& e=edges[i];std::vector<bool> seen(bodies.size());
        std::vector<size_t> todo{by.at(e.child.id)};seen[todo.front()]=true;
        double moment=0;
        for(size_t j=0;j<todo.size();++j){
            const auto idx=todo[j];const auto& b=bodies[idx];
            moment-=.01*(b.xCm-e.anchorXCm)*b.massKg*gravityMS2;
            if(b.key==left.key)moment+=.01*(left.xCm-e.anchorXCm)*out.leftN;
            if(b.key==right.key)moment+=.01*(right.xCm-e.anchorXCm)*out.rightN;
            for(auto [n,edge]:adj[idx])if(edge!=i&&!seen[n]){seen[n]=true;todo.push_back(n);}
        }
        if(!std::isfinite(moment))return {};
        out.demands.push_back({e.key,-moment});out.totalAbsTorqueNm+=std::abs(moment);
    }
    if(!std::isfinite(out.totalAbsTorqueNm))return {};
    return out;
}
inline std::optional<StaticLoadEstimate> readVerticalStatics(
        const World& w,const Stamp& s,uint64_t confirmed,bool authority,
        const std::vector<SupportMember>& roster,const std::vector<Key>& joints,
        const std::vector<Key>& floors,const MultiSupportPolicy& policy){
    const auto support=readMultiSupport(w,s,s,confirmed,authority,roster,joints,floors,policy);
    if(!support||support->handAssisted||support->handLoadFraction!=0||
       support->otherLoadFraction!=0||support->totalImpulseNs<policy.minTotalImpulseNs||
       support->roles[1].impulseNs<policy.minRoleImpulseNs||
       support->roles[2].impulseNs<policy.minRoleImpulseNs)return {};
    std::vector<StaticLoadBody> bodies;std::vector<StaticLoadEdge> edges;
    StaticFoot left{},right{};
    for(const auto& part:roster){
        const auto b=w.nativeBody(part.key);if(!b2Body_IsValid(b)||!w.bindingValid(part.key)||
            b2Body_GetGravityScale(b)!=1.f)return {};
        const auto c=cm(b2Body_GetWorldCenter(b));
        if(!finite(c))return {};
        bodies.push_back({part.key,b2Body_GetMass(b),c.x});
        if(part.role==SupportRole::LeftFoot)left={part.key,(support->roles[1].leftCm+support->roles[1].rightCm)*.5};
        if(part.role==SupportRole::RightFoot)right={part.key,(support->roles[2].leftCm+support->roles[2].rightCm)*.5};
    }
    // A crossing stance may swap spatial order; maintain the actual keys.
    if(left.xCm>right.xCm)std::swap(left,right);
    auto keyOf=[&](b2BodyId id)->Key{
        for(auto& p:roster)if(B2_ID_EQUALS(w.nativeBody(p.key),id))return p.key;
        return {};
    };
    for(auto key:joints){
        const auto j=w.nativeJoint(key);
        if(!b2Joint_IsValid(j)||!w.bindingValid(key)||b2Joint_GetType(j)!=b2_revoluteJoint)return {};
        const auto a=b2Joint_GetBodyA(j),b=b2Joint_GetBodyB(j);
        const auto x=cm(b2Body_GetWorldPoint(a,b2Joint_GetLocalFrameA(j).p));
        if(!finite(x))return {};
        edges.push_back({key,keyOf(a),keyOf(b),x.x});
    }
    // Exact pinned World constructor sets gravity to (0,-9.81f);
    // this helper is restricted to that World and gravityScale==1.
    return estimateVerticalStatics(bodies,edges,left,right,double(9.81f));
}
struct LoadDriveEstimate {
    std::vector<TreeDriveJoint> adjusted;
    double maxStaticNm=0,drivenStaticNm=0,passiveStaticNm=0;
    unsigned adjustedTargets=0,clippedTargets=0;
};
inline std::optional<LoadDriveEstimate> loadAdjustedTargets(
        const StaticLoadEstimate& load,const std::vector<TreeDriveBody>& bodies,
        const std::vector<TreeDriveJoint>& edges,bool weightByDemand){
    LoadDriveEstimate out;out.adjusted=edges;
    std::set<uint64_t> driven;
    for(auto& edge:out.adjusted){
        auto t=std::find_if(load.demands.begin(),load.demands.end(),[&](const auto& d){return d.key==edge.key;});
        const auto a=std::find_if(bodies.begin(),bodies.end(),[&](auto& b){return b.key==edge.parent;});
        const auto b=std::find_if(bodies.begin(),bodies.end(),[&](auto& b){return b.key==edge.child;});
        if(t==load.demands.end()||a==bodies.end()||b==bodies.end()||!driven.insert(edge.key.id).second||
           !std::isfinite(t->torqueNm)||!std::isfinite(edge.target.kp)||edge.target.kp<=0||
           !std::isfinite(edge.target.angle)||!std::isfinite(edge.lower)||!std::isfinite(edge.upper)||
           edge.lower>edge.upper||edge.target.angle<edge.lower||edge.target.angle>edge.upper||
           std::abs(edge.target.angle)>activeTargetLimit)return {};
        out.maxStaticNm=std::max(out.maxStaticNm,std::abs(t->torqueNm));out.drivenStaticNm+=std::abs(t->torqueNm);
        const double lo=std::max(double(edge.lower),-double(activeTargetLimit));
        const double hi=std::min(double(edge.upper),double(activeTargetLimit));
        if(lo>hi)return {};
        // Encode the bounded static feed-forward through the EXISTING PD
        // target, not a second torque source. Same gains and hard envelope.
        const double desired=double(edge.target.angle)+t->torqueNm/edge.target.kp;
        if(!std::isfinite(desired))return {};
        if(desired<lo||desired>hi)++out.clippedTargets;
        const float corrected=float(std::clamp(desired,lo,hi));
        if(corrected!=edge.target.angle)++out.adjustedTargets;
        edge.target.angle=corrected;
        if(weightByDemand){
            auto tau=motor(edge.relativeAngle,float(b->omega-a->omega),edge.target.angle,
                           edge.target.kp,edge.target.kd,edge.target.maxTorque);
            if(!tau)return {};
            // Allocate by actual absolute requested actuator torque;
            // epsilon is only the strictly-positive weight representation
            // needed by the existing planner, not an extra torque.
            edge.weight=std::max(std::abs(double(*tau)),std::numeric_limits<double>::epsilon());
        }
    }
    for(auto& d:load.demands)if(!driven.contains(d.key.id))out.passiveStaticNm+=std::abs(d.torqueNm);
    if(!std::isfinite(out.drivenStaticNm)||!std::isfinite(out.passiveStaticNm))return {};
    return out;
}
}
