// REVIEW ONLY: extend accepted pair impulse math to a budgeted tree.
// Requires actual reviewed topology/inertia/relative angles/limits/budget.
// No solver, clock, contact, network admission, asset mutation or pose writes.
// Native active authority guard and history barrier remain in RigBoundary.
#pragma once
#include "ActiveRig32.h"
#include <map>
#include <numeric>
#include <set>
#include <vector>

namespace d32::p3 {
struct TreeDriveBody {Key key{}; double inertia=0,omega=0;};
struct TreeDriveJoint {Key key{},parent{},child{};float relativeAngle=0,lower=0,upper=0;DriveTarget target{};double weight=0;};
struct TreeDriveBudget {double maxTorqueNm=0,maxWorkJ=0;};
struct TreeDriveImpulse {Key joint{},parent{},child{};float impulse=0;double torqueNm=0,workUpperJ=0,torqueAllocationNm=0,workAllocationJ=0;};
struct TreeDrivePlan {std::vector<TreeDriveImpulse> steps;std::vector<TreeDriveBody> after;double torqueNm=0,workUpperJ=0,reactionError=0;};
struct TreeDriveEvidence {double nativeAbsWorkJ=0,nativeNetWorkJ=0,planWorkUpperJ=0,nativeReaction=0,plannedOmegaMaxError=0;};
inline float capDown(double x) {
    auto f=float(x);
    return double(f)>x?std::nextafter(f,0.f):f;
}
inline std::optional<TreeDrivePlan> planTreeDrive(std::vector<TreeDriveBody> bodies,
        std::vector<TreeDriveJoint> joints,const TreeDriveBudget& budget) {
    constexpr double pi=3.14159265358979323846;
    if(bodies.size()<2||bodies.size()>23||joints.size()!=bodies.size()-1||
       !std::isfinite(budget.maxTorqueNm)||budget.maxTorqueNm<0||
       !std::isfinite(budget.maxWorkJ)||budget.maxWorkJ<0||
       budget.maxTorqueNm>double(activeTorqueLimit)*joints.size()||
       budget.maxWorkJ>double(activeWorkLimit)*joints.size())return {};
    const auto epoch=bodies.front().key.epoch;
    std::sort(bodies.begin(),bodies.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::sort(joints.begin(),joints.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::map<uint64_t,size_t> by;
    std::set<uint64_t> allIds;
    for(size_t i=0;i<bodies.size();++i){
        auto& b=bodies[i];
        if(!epoch||!b.key.id||b.key.epoch!=epoch||!allIds.insert(b.key.id).second||
           !std::isfinite(b.inertia)||b.inertia<=0||!std::isfinite(1/b.inertia)||
           !std::isfinite(b.omega)||std::abs(b.omega)>100)return {};
        by.emplace(b.key.id,i);
    }
    std::vector<size_t> roots(bodies.size());
    std::iota(roots.begin(),roots.end(),0);
    auto root=[&](size_t k){while(roots[k]!=k)k=roots[k];return k;};
    double sumWeight=0;
    for(const auto& j:joints){
        if(!j.key.id||j.key.epoch!=epoch||!allIds.insert(j.key.id).second||
           j.parent.epoch!=epoch||j.child.epoch!=epoch||!by.contains(j.parent.id)||!by.contains(j.child.id)||
           j.parent==j.child||!std::isfinite(j.relativeAngle)||!std::isfinite(j.lower)||!std::isfinite(j.upper)||
           j.lower < -pi||j.upper>pi||j.lower>j.upper||j.relativeAngle<j.lower||j.relativeAngle>j.upper||
           !std::isfinite(j.weight)||j.weight<=0||
           !std::isfinite(j.target.angle)||j.target.angle<j.lower||j.target.angle>j.upper)return {};
        size_t a=by.at(j.parent.id),b=by.at(j.child.id);
        if(root(a)==root(b))return {}; // cycle/duplicate undirected edge
        roots[root(b)]=root(a);
        // Validate the ORIGINAL target/envelope before applying any cap.
        // Never allow an oversized or malformed command to become valid by allocation.
        if(!planImpulse(j.target,j.relativeAngle,bodies[b].omega-bodies[a].omega,
                        1/bodies[a].inertia+1/bodies[b].inertia))return {};
        sumWeight+=j.weight;
        if(!std::isfinite(sumWeight))return {};
    }
    if(sumWeight<=0)return {};
    TreeDrivePlan out;out.after=bodies;
    for(const auto& j:joints){
        auto& a=out.after[by.at(j.parent.id)];auto& b=out.after[by.at(j.child.id)];
        auto t=j.target;
        // Explicit caller-provided weights, no automatic support selection.
        // Budget is allocated once and unused shares are not redistributed.
        const double f=j.weight/sumWeight;
        const double tc=std::min({double(t.maxTorque),budget.maxTorqueNm*f,
                                 std::max(0.,budget.maxTorqueNm-out.torqueNm)});
        const double wc=std::min({double(t.maxWork),budget.maxWorkJ*f,
                                 std::max(0.,budget.maxWorkJ-out.workUpperJ)});
        t.maxTorque=capDown(tc);t.maxWork=capDown(wc);
        const double v=b.omega-a.omega,inv=1/a.inertia+1/b.inertia;
        auto pair=planImpulse(t,j.relativeAngle,v,inv);if(!pair)return {};
        float J=pair->impulse;
        auto torque=[&](){return std::abs(double(J))/activeDt;};
        auto work=[&](){return std::abs(double(J)*v)+.5*double(J)*double(J)*inv;};
        // Float impulse rounding must not cause the proved cap to be exceeded.
        for(int i=0;i<8&&(torque()>tc||work()>wc||
                           out.torqueNm+torque()>budget.maxTorqueNm||
                           out.workUpperJ+work()>budget.maxWorkJ);++i)J=std::nextafter(J,0.f);
        const double T=torque(),W=work();
        if(!std::isfinite(T)||!std::isfinite(W)||T>tc||W>wc||
           out.torqueNm+T>budget.maxTorqueNm||out.workUpperJ+W>budget.maxWorkJ)return {};
        out.steps.push_back({j.key,j.parent,j.child,J,T,W,tc,wc});
        out.torqueNm+=T;out.workUpperJ+=W;
        a.omega-=double(J)/a.inertia;b.omega+=double(J)/b.inertia;
        if(!std::isfinite(a.omega)||!std::isfinite(b.omega)||std::abs(a.omega)>100||std::abs(b.omega)>100)return {};
    }
    double reaction=0;
    for(size_t i=0;i<bodies.size();++i)reaction+=bodies[i].inertia*(out.after[i].omega-bodies[i].omega);
    if(!std::isfinite(reaction))return {};
    out.reactionError=std::abs(reaction);
    return out;
}
} // namespace d32::p3
