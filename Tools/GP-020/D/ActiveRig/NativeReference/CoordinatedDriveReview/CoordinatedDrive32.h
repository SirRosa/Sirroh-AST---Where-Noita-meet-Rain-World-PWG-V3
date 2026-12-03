// REVIEW ONLY: concurrent internal impulse schedule. Same common tick,
// torque/work ceilings and target validity, different energy accounting.
// Apply ONE resultant angular impulse per body, never sequential pair
// impulses from this plan. No solver/world/clock or production admission.
#pragma once
#include "PartialTreeDrive32.h"
namespace d32::p3 {
struct ResultantImpulse {Key key{};float impulse=0;double omegaAfter=0;};
struct CoordinatedDrivePlan {
    std::vector<TreeDriveImpulse> steps;
    std::vector<ResultantImpulse> bodyImpulses;
    std::vector<Key> excluded;
    double torqueNm=0,workUpperJ=0,roundingWorkJ=0,reactionError=0;
};
inline std::optional<CoordinatedDrivePlan> planCoordinatedDrive(
        std::vector<TreeDriveBody> bodies,std::vector<TreeDriveJoint> joints,const TreeDriveBudget& budget){
    // Reuse existing validation and excluded interval policy; no torque
    // requested, no state writes. Validate budget separately with original
    // maximum allowed limits, not the zero-budget structural probe.
    if(!std::isfinite(budget.maxTorqueNm)||budget.maxTorqueNm<0||
       !std::isfinite(budget.maxWorkJ)||budget.maxWorkJ<0||
       budget.maxTorqueNm>double(activeTorqueLimit)*joints.size()||
       budget.maxWorkJ>double(activeWorkLimit)*joints.size())return {};
    const auto validated=planPartialTreeDrive(bodies,joints,{0,0});
    if(!validated)return {};
    std::sort(bodies.begin(),bodies.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::sort(joints.begin(),joints.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    std::map<uint64_t,size_t> by;
    for(size_t i=0;i<bodies.size();++i)by.emplace(bodies[i].key.id,i);
    std::vector<size_t> roots(bodies.size());std::iota(roots.begin(),roots.end(),0);
    auto root=[&](size_t k){while(k!=roots[k])k=roots[k];return k;};
    struct Edge {size_t a,b;TreeDriveJoint joint;double requested;};
    std::vector<Edge> edges;double allWeight=0;
    for(auto& j:joints){
        allWeight+=j.weight;
        if(std::find(validated->excluded.begin(),validated->excluded.end(),j.key)!=validated->excluded.end())continue;
        auto a=by.at(j.parent.id),b=by.at(j.child.id);
        auto tau=motor(j.relativeAngle,float(bodies[b].omega-bodies[a].omega),
                       j.target.angle,j.target.kp,j.target.kd,j.target.maxTorque);
        if(!tau)return {};
        roots[root(b)]=root(a);
        edges.push_back({a,b,j,double(*tau)*activeDt});
    }
    if(!std::isfinite(allWeight)||allWeight<=0)return {};
    struct Component {std::vector<size_t> bodies,edges;double weight=0;};
    std::map<size_t,Component> components;
    for(size_t i=0;i<bodies.size();++i)components[root(i)].bodies.push_back(i);
    for(size_t i=0;i<edges.size();++i){
        auto& c=components[root(edges[i].a)];c.edges.push_back(i);c.weight+=edges[i].joint.weight;
    }
    CoordinatedDrivePlan out;out.excluded=validated->excluded;
    for(auto& [key,c]:components){
        if(c.edges.empty())continue;
        // An excluded joint's original weight is LOST. Independent
        // components retain their prior shares, never reallocate across them.
        const double f=c.weight/allWeight;
        const double tc=std::min(budget.maxTorqueNm*f,std::max(0.,budget.maxTorqueNm-out.torqueNm));
        const double wc=std::min(budget.maxWorkJ*f,std::max(0.,budget.maxWorkJ-out.workUpperJ));
        auto evaluate=[&](double scale)->std::optional<CoordinatedDrivePlan>{
            CoordinatedDrivePlan candidate;
            std::vector<double> net(bodies.size(),0),J(edges.size(),0),omega(bodies.size(),0);
            for(auto i:c.edges){
                const auto& e=edges[i];
                const double j=std::copysign(double(capDown(std::abs(e.requested)*scale)),e.requested);
                J[i]=j;net[e.a]-=j;net[e.b]+=j;
            }
            // Ideal simultaneous linear impulse path: omega(s)=omega0+s*net/I.
            // Absolute actuator work <= |J|*(|relative omega0|+.5*|delta relative omega|).
            // This integrates a triangle inequality, not signed/net work cancellation.
            for(auto i:c.bodies){
                const auto& b=bodies[i];omega[i]=b.omega+net[i]/b.inertia;
                if(!std::isfinite(omega[i])||std::abs(omega[i])>100)return {};
            }
            for(auto i:c.edges){
                const auto& e=edges[i];const auto& a=bodies[e.a];const auto& b=bodies[e.b];
                const double j=J[i],v=b.omega-a.omega,dv=net[e.b]/b.inertia-net[e.a]/a.inertia;
                const double torque=std::abs(j)/activeDt;
                const double work=std::abs(j)*(std::abs(v)+.5*std::abs(dv));
                // Preserve the prior isolated pair upper bound as an additional
                // INDIVIDUAL guard, even when shared-body impulses cancel.
                const double isolated=std::abs(j*v)+.5*j*j*(1/a.inertia+1/b.inertia);
                if(!std::isfinite(work)||!std::isfinite(isolated)||torque>e.joint.target.maxTorque||
                   std::max(work,isolated)>e.joint.target.maxWork)return {};
                candidate.torqueNm+=torque;candidate.workUpperJ+=work;
                candidate.steps.push_back({e.joint.key,e.joint.parent,e.joint.child,float(j),
                    torque,work,e.joint.target.maxTorque,e.joint.target.maxWork});
            }
            // Net angular impulse is applied once per body as a native float.
            // Bound the additional absolute work from rounding the ideal
            // resultant, as a separate final correction; do not hide it.
            double signedReaction=0;
            for(auto i:c.bodies){
                const auto& b=bodies[i];const float applied=float(net[i]);
                const double residual=double(applied)-net[i];
                const double after=b.omega+double(applied)/b.inertia;
                const double extra=std::abs(residual*omega[i])+.5*residual*residual/b.inertia;
                if(!std::isfinite(after)||std::abs(after)>100||!std::isfinite(extra))return {};
                candidate.roundingWorkJ+=extra;signedReaction+=applied;
                candidate.bodyImpulses.push_back({b.key,applied,after});
            }
            candidate.reactionError=std::abs(signedReaction);
            candidate.workUpperJ+=candidate.roundingWorkJ;
            if(!std::isfinite(candidate.torqueNm)||!std::isfinite(candidate.workUpperJ)||
               candidate.torqueNm>tc||candidate.workUpperJ>wc||
               candidate.reactionError>1e-6)return {};
            return candidate;
        };
        // Proportional demand scaling, preserving signs and no increased
        // individual torque. Keep only a fully revalidated feasible sample;
        // do not claim exact optimum under float rounding.
        auto best=evaluate(1.);
        if(!best){
            double lo=0,hi=1;best=evaluate(0);
            if(!best)return {};
            for(int i=0;i<48;++i){
                double mid=(lo+hi)*.5;auto probe=evaluate(mid);
                if(probe){lo=mid;best=std::move(probe);}else hi=mid;
            }
        }
        out.torqueNm+=best->torqueNm;out.workUpperJ+=best->workUpperJ;
        out.roundingWorkJ+=best->roundingWorkJ;out.reactionError+=best->reactionError;
        out.steps.insert(out.steps.end(),best->steps.begin(),best->steps.end());
        out.bodyImpulses.insert(out.bodyImpulses.end(),best->bodyImpulses.begin(),best->bodyImpulses.end());
    }
    if(out.steps.size()+out.excluded.size()!=joints.size()||out.torqueNm>budget.maxTorqueNm||
       out.workUpperJ>budget.maxWorkJ||out.reactionError>1e-6)return {};
    return out;
}
}
