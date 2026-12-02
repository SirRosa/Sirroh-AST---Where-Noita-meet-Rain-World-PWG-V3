// Scoped controller candidate for CP73's existing occupied three-link rig.
// Value state belongs to the existing authority; no clock, solver, pose writes,
// or independent membership. Not the 23-body AST action or MP admission.
// A waypoint is an explicit reviewed target, never inferred from unknown limits.
#pragma once
#include "RigBoundary32.h"

namespace d32::p3 {
enum class RecoveryDrivePhase : uint8_t { Tracking, ReadyForRecoveryReview, TimedOut };
struct RecoveryWaypoint { std::array<DriveTarget,2> targets{}; };
struct RecoveryDriveProgram {
    std::vector<RecoveryWaypoint> waypoints;
    TreeDriveBudget budget{};
    double angleErrorRad=0,relativeOmegaRadS=0,minSupportImpulseNs=0,minNormalZ=0;
    unsigned holdFrames=0,maxFramesPerWaypoint=0;
};
struct RecoveryDriveCursor {
    Stamp expected{};
    RecoveryDriveProgram program;
    Key supportBody{},allowedSupport{};
    unsigned index=0,frames=0,held=0;
    RecoveryDrivePhase phase=RecoveryDrivePhase::Tracking;
};
struct RecoveryDriveProposal {
    Stamp before{};
    RecoveryDriveCursor next{};
    ActiveCommand command{};
    bool applyActive=false;
    bool supported=false,converged=false,withinLimits=true;
    double maxErrorRad=0,maxRelativeOmegaRadS=0;
};
inline bool validRecoveryDriveProgram(const RecoveryDriveProgram& p){
    if(p.waypoints.empty()||p.waypoints.size()>8||!p.holdFrames||
       p.maxFramesPerWaypoint<p.holdFrames||p.maxFramesPerWaypoint>600||
       !std::isfinite(p.angleErrorRad)||p.angleErrorRad<=0||p.angleErrorRad>.25||
       !std::isfinite(p.relativeOmegaRadS)||p.relativeOmegaRadS<=0||p.relativeOmegaRadS>2||
       !std::isfinite(p.minSupportImpulseNs)||p.minSupportImpulseNs<=0||
       !std::isfinite(p.minNormalZ)||p.minNormalZ<=0||p.minNormalZ>1||
       !std::isfinite(p.budget.maxTorqueNm)||p.budget.maxTorqueNm<=0||
       p.budget.maxTorqueNm>2*activeTorqueLimit||
       !std::isfinite(p.budget.maxWorkJ)||p.budget.maxWorkJ<=0||
       p.budget.maxWorkJ>2*activeWorkLimit)return false;
    for(const auto& step:p.waypoints)for(const auto& t:step.targets)
        if(!planImpulse(t,0,0,1.))return false;
    return true;
}
inline bool driveRoster(const State& s,Key body,Key support){
    return validState(s)&&s.owner==Owner::Rig&&
        std::find(s.links.begin(),s.links.end(),body)!=s.links.end()&&support.id&&
        support.epoch==s.stamp.epoch&&
        std::find(s.links.begin(),s.links.end(),support)==s.links.end()&&
        std::find(s.joints.begin(),s.joints.end(),support)==s.joints.end();
}
inline std::optional<RecoveryDriveCursor> beginRecoveryDrive(
    const State& s,Key supportBody,Key allowedSupport,const RecoveryDriveProgram& p,bool authority){
    if(!authority||!driveRoster(s,supportBody,allowedSupport)||!validRecoveryDriveProgram(p))return {};
    return RecoveryDriveCursor{s.stamp,p,supportBody,allowedSupport};
}
// Derive every proposal from the actual current owner/physics state. A
// proposal is not progress until the owner completes exactly one common tick.
// On lost support, issue a passive tick and reset consecutive convergence;
// no artificial anchoring, no impulse into an unsupported body.
inline std::optional<RecoveryDriveProposal> prepareRecoveryDrive(
    const World& w,const State& s,const std::array<Part,3>& actual,uint64_t confirmed,
    const RecoveryDriveCursor& c,bool authority){
    if(!authority||c.phase!=RecoveryDrivePhase::Tracking||c.expected!=s.stamp||
       s.stamp.tick!=w.tick()||s.stamp.revision!=w.rev()||confirmed!=w.tick()||
       s.stamp.tick==UINT64_MAX||!driveRoster(s,c.supportBody,c.allowedSupport)||
       !validRecoveryDriveProgram(c.program)||c.index>=c.program.waypoints.size()||
       c.frames>=c.program.maxFramesPerWaypoint||c.held>=c.program.holdFrames||
       !b2Body_IsValid(w.nativeBody(c.allowedSupport))||!w.bindingValid(c.allowedSupport))return {};
    for(size_t i=0;i<actual.size();++i)
        if(actual[i].key!=s.links[i]||!w.bindingValid(actual[i].key)||
           !validPose(actual[i].pose)||!std::isfinite(actual[i].inertia)||actual[i].inertia<=0)return {};
    // The existing authority provides actual() directly; verify it is not
    // a retained/stale or presentation pose at the current stamp.
    for(const auto& b:actual){
        const auto now=w.pose(b.key);
        if(now.p.x!=b.pose.p.x||now.p.z!=b.pose.p.z||now.v.x!=b.pose.v.x||
           now.v.z!=b.pose.v.z||now.angle!=b.pose.angle||now.omega!=b.pose.omega)return {};
    }
    const auto& p=c.program; const auto& target=p.waypoints[c.index].targets;
    RecoveryDriveProposal out;out.before=s.stamp;out.next=c;out.command={s.stamp,target};
    const auto g=w.ground(c.supportBody);
    out.supported=g.support==c.allowedSupport&&std::isfinite(g.normalImpulse)&&
        g.normalImpulse>=p.minSupportImpulseNs&&std::isfinite(g.nz)&&g.nz>=p.minNormalZ;
    for(size_t i=0;i<2;++i){
        // Match the exact CP73 joint/angle representation. The native solver
        // can transiently overshoot its physical stop; do not widen the
        // reviewed interval or submit an active command the owner must reject.
        const auto joint=w.nativeJoint(s.joints[i]);
        if(!b2Joint_IsValid(joint)||!w.bindingValid(s.joints[i])||
           b2Joint_GetType(joint)!=b2_revoluteJoint||
           !B2_ID_EQUALS(b2Joint_GetBodyA(joint),w.nativeBody(s.links[i]))||
           !B2_ID_EQUALS(b2Joint_GetBodyB(joint),w.nativeBody(s.links[i+1]))||
           !b2RevoluteJoint_IsLimitEnabled(joint))return {};
        const float lo=b2RevoluteJoint_GetLowerLimit(joint),hi=b2RevoluteJoint_GetUpperLimit(joint);
        if(!std::isfinite(lo)||!std::isfinite(hi)||lo>hi||target[i].angle<lo||target[i].angle>hi)return {};
        const float a=std::remainder(actual[i+1].pose.angle-actual[i].pose.angle,6.283185307179586f);
        out.withinLimits&=a>=lo&&a<=hi;
        out.maxErrorRad=std::max(out.maxErrorRad,std::abs(std::remainder(double(target[i].angle)-a,6.283185307179586)));
        out.maxRelativeOmegaRadS=std::max(out.maxRelativeOmegaRadS,
            std::abs(double(actual[i+1].pose.omega)-actual[i].pose.omega));
    }
    out.converged=out.supported&&out.withinLimits&&out.maxErrorRad<=p.angleErrorRad&&
        out.maxRelativeOmegaRadS<=p.relativeOmegaRadS;
    out.applyActive=out.supported&&out.withinLimits;
    ++out.next.frames;
    out.next.held=out.converged?c.held+1:0;
    if(out.next.held==p.holdFrames){
        if(c.index+1==p.waypoints.size()){
            out.next.phase=RecoveryDrivePhase::ReadyForRecoveryReview;
            // Last sampled stance is only a request to check recovery;
            // CP02/authoritative capsule clearance must still run afresh.
        }else{
            ++out.next.index;out.next.frames=0;out.next.held=0;
        }
    }else if(out.next.frames==p.maxFramesPerWaypoint){
        out.next.phase=RecoveryDrivePhase::TimedOut;
        // Do not continue pushing forever against a stalled joint.
    }
    ++out.next.expected.tick;
    return out;
}
// Commit only after the actual common owner reports a completed next frame.
// The controller cannot itself advance or confirm anything. Terminal ready
// is NOT solver admission or an automatically emitted recovery command.
inline bool finishRecoveryDrive(RecoveryDriveCursor& c,const RecoveryDriveProposal& p,
    const State& after,uint64_t confirmed,const World& w){
    if(c.expected!=p.before||c.phase!=RecoveryDrivePhase::Tracking||
       c.index>=c.program.waypoints.size()||p.next.expected!=after.stamp||
       after.stamp.tick!=w.tick()||after.stamp.revision!=w.rev()||confirmed!=w.tick()||
       !driveRoster(after,c.supportBody,c.allowedSupport))return false;
    c=p.next;return true;
}
} // namespace d32::p3
