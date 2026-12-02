// REVIEW ONLY: a transiently out-of-range joint must not starve
// every other branch. Validate the original tree and partition only
// eligible existing edges. No limit widening, new solver or new clock.
#pragma once
#include "TreeActuation32.h"
namespace d32::p3 {
struct PartialDrivePlan {
    std::vector<TreeDriveImpulse> steps;
    std::vector<Key> excluded;
    double torqueNm=0,workUpperJ=0,reactionError=0;
};
inline std::optional<PartialDrivePlan> planPartialTreeDrive(std::vector<TreeDriveBody> bodies,
        std::vector<TreeDriveJoint> joints,const TreeDriveBudget& budget){
    constexpr double pi=3.14159265358979323846;
    if(bodies.size()<2||bodies.size()>23||joints.size()!=bodies.size()-1||
       !std::isfinite(budget.maxTorqueNm)||budget.maxTorqueNm<0||
       !std::isfinite(budget.maxWorkJ)||budget.maxWorkJ<0||
       budget.maxTorqueNm>activeTorqueLimit*joints.size()||
       budget.maxWorkJ>activeWorkLimit*joints.size())return {};
    std::sort(bodies.begin(),bodies.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::sort(joints.begin(),joints.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    const auto epoch=bodies.front().key.epoch;
    std::map<uint64_t,size_t> by;
    std::set<uint64_t> allIds;
    for(size_t i=0;i<bodies.size();++i){
        auto& b=bodies[i];
        if(!epoch||!b.key.id||b.key.epoch!=epoch||!allIds.insert(b.key.id).second||
           !std::isfinite(b.inertia)||b.inertia<=0||!std::isfinite(1/b.inertia)||
           !std::isfinite(b.omega)||std::abs(b.omega)>100)return {};
        by.emplace(b.key.id,i);
    }
    std::vector<size_t> full(bodies.size()),eligible(bodies.size());
    std::iota(full.begin(),full.end(),0);eligible=full;
    auto root=[](const auto& parents,size_t i){while(i!=parents[i])i=parents[i];return i;};
    double totalWeight=0;
    PartialDrivePlan out;
    std::vector<bool> valid;
    for(const auto& j:joints){
        if(!j.key.id||j.key.epoch!=epoch||!allIds.insert(j.key.id).second||
           j.parent.epoch!=epoch||j.child.epoch!=epoch||!by.contains(j.parent.id)||!by.contains(j.child.id)||
           j.parent==j.child||!std::isfinite(j.relativeAngle)||std::abs(j.relativeAngle)>pi+1e-6||
           !std::isfinite(j.lower)||!std::isfinite(j.upper)||j.lower < -pi||j.upper>pi||j.lower>j.upper||
           !std::isfinite(j.weight)||j.weight<=0||
           !std::isfinite(j.target.angle)||j.target.angle<j.lower||j.target.angle>j.upper)return {};
        const auto a=by.at(j.parent.id),b=by.at(j.child.id);
        const auto fa=root(full,a),fb=root(full,b);
        if(fa==fb)return {};
        full[fb]=fa;
        const double inv=1/bodies[a].inertia+1/bodies[b].inertia;
        // A malformed target must never become acceptable by excluding it.
        // This is validation only, no command derived from a clamped angle.
        if(!planImpulse(j.target,0,bodies[b].omega-bodies[a].omega,inv))return {};
        const bool ok=j.relativeAngle>=j.lower&&j.relativeAngle<=j.upper;
        valid.push_back(ok);totalWeight+=j.weight;
        if(!std::isfinite(totalWeight))return {};
        if(ok)eligible[root(eligible,b)]=root(eligible,a);
        else out.excluded.push_back(j.key);
    }
    if(totalWeight<=0)return {};
    // Exactly the previous original share for every admitted edge;
    // excluded shares are lost, never redistributed. Components have
    // disjoint body memberships, so pre-impulse velocities remain valid.
    struct Component {std::vector<TreeDriveBody> bodies;std::vector<TreeDriveJoint> edges;double weight=0;};
    std::map<size_t,Component> components;
    for(size_t i=0;i<bodies.size();++i)components[root(eligible,i)].bodies.push_back(bodies[i]);
    for(size_t i=0;i<joints.size();++i)if(valid[i]){
        const auto& j=joints[i];auto& c=components[root(eligible,by.at(j.parent.id))];
        c.edges.push_back(j);c.weight+=j.weight;
    }
    for(auto& [key,c]:components){
        if(c.edges.empty())continue;
        const double f=c.weight/totalWeight;
        const TreeDriveBudget cap{
            std::min({budget.maxTorqueNm*f,std::max(0.,budget.maxTorqueNm-out.torqueNm),double(activeTorqueLimit)*c.edges.size()}),
            std::min({budget.maxWorkJ*f,std::max(0.,budget.maxWorkJ-out.workUpperJ),double(activeWorkLimit)*c.edges.size()})};
        auto plan=planTreeDrive(c.bodies,c.edges,cap);if(!plan)return {};
        out.steps.insert(out.steps.end(),plan->steps.begin(),plan->steps.end());
        out.torqueNm+=plan->torqueNm;out.workUpperJ+=plan->workUpperJ;out.reactionError+=plan->reactionError;
    }
    if(!std::isfinite(out.torqueNm)||!std::isfinite(out.workUpperJ)||!std::isfinite(out.reactionError)||
       out.torqueNm>budget.maxTorqueNm||out.workUpperJ>budget.maxWorkJ||
       out.steps.size()+out.excluded.size()!=joints.size())return {};
    return out;
}
}
