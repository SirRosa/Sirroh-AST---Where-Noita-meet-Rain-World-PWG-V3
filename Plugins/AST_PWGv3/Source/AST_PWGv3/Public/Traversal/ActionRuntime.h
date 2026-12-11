// Replayable action transaction: selection is captured once, presentation is separate.
#pragma once
#include "Traversal/MontageTimeline.h"
#include "Traversal/TraversalDrive.h"

namespace pwg::traversal {
enum class RootVelocitySpace:uint8_t {SupportRelative,World};
struct ActionDefinition {
    uint64_t id=0,revision=0,asset=0,assetRevision=0,profile=0;
    double length=0;
    RootVelocitySpace velocitySpace=RootVelocitySpace::SupportRelative;
    std::array<DriveMode,PhaseCount> modes{};
    std::array<Role,PhaseCount> supportRoles{};
    std::array<DriveLimits,PhaseCount> limits{};
    std::array<Vec2,PhaseCount> gripOffsets{};
    bool valid()const{
        if(!id||!revision||!asset||!assetRevision||!profile||!std::isfinite(length)||length<=0||
           unsigned(velocitySpace)>unsigned(RootVelocitySpace::World))return false;
        for(unsigned i=0;i<PhaseCount;++i)if(unsigned(modes[i])>unsigned(DriveMode::Grip)||
            unsigned(supportRoles[i])>=RoleCount||!gripOffsets[i].finite()||
            (modes[i]!=DriveMode::None&&!limits[i].valid()))return false;
        return true;
    }
};
struct ActionState {
    State ticket;
    ActionDefinition definition;
    ClipSample clip;
    bool suspended=false;
};
enum class ActionStatus:uint8_t {Ready,AwaitAuthority,Ended,Rejected,Ignored};
struct ActionStep {
    ActionStatus status=ActionStatus::Rejected;
    ActionState next;
    Decision decision;
    DriveRequest drive;
    bool recover=true; // caller clears traversal motor/owned grip before ordinary D5 physics
};
inline bool matchingClip(const ActionDefinition& def,const Plan& plan,const ClipSample& clip,const View& v){
    return def.valid()&&clip.valid()&&clip.scope==v.scope&&clip.action==plan.sequence&&
        clip.simTick==v.tick&&clip.asset==def.asset&&clip.assetRevision==def.assetRevision&&
        clip.length==def.length&&def.profile==v.profile&&plan.profile==v.profile;
}
// Invoke only after server request authentication/capability/range checks.
// Selection must be a captured chooser result, never rerun MotionMatch on replay.
inline ActionStep beginAction(const Plan& plan,const ActionDefinition& def,const ClipSample& clip,
                              const View& view,const Provider& provider){
    ActionStep out;
    if(!matchingClip(def,plan,clip,view)||clip.phase!=ClipPhase::Playing)return out;
    out.decision=begin(plan,view,provider);
    if(out.decision.outcome==Outcome::AwaitView){out.status=ActionStatus::AwaitAuthority;return out;}
    if(out.decision.outcome!=Outcome::Proceed)return out;
    out.next={out.decision.next,def,clip,false};
    // Admission sets pose/time only. First physical interval is submitted by advanceAction.
    out.drive=prepareDrive(out.decision,view,def.modes[0],def.supportRoles[0],{},def.gripOffsets[0],def.limits[0]);
    if(out.drive.status!=DriveStatus::Ready&&out.drive.status!=DriveStatus::Neutral)return out;
    out.status=ActionStatus::Ready;out.recover=false;return out;
}
// Root evaluator consumes exactly the two captured samples and this decision.
// It returns support-relative velocity, WITHOUT adding carry/detach velocity.
// A section/cycle discontinuity requires an EXPLICIT no-motion transition.
// Natural loops needing displacement must be split into contiguous ranges by
// the caller; missing ranges suspend instead of silently dropping root motion.
template<class RootEvaluator>
ActionStep advanceAction(const ActionState& old,const View& view,Phase phase,bool finish,
                         const ClipSample& clip,const Provider& provider,RootEvaluator&& evaluate,
                         bool noMotionTransition=false){
    ActionStep out;out.next=old;
    if(old.suspended){out.status=ActionStatus::AwaitAuthority;return out;}
    // A denied physical interval must not publish the proposed clip/phase.
    // Preserve the last accepted position but stamp the contiguous suspended tick.
    auto suspend=[&](){
        out.next=old;out.status=ActionStatus::AwaitAuthority;
        if(old.ticket.lastTick!=UINT64_MAX&&view.tick==old.ticket.lastTick+1){
            out.next.ticket.lastTick=view.tick;out.next.ticket.held=0;
            out.next.clip.simTick=view.tick;out.next.clip.phase=ClipPhase::Suspended;
            out.next.suspended=true;
        }
    };
    if(!old.ticket.active){out.status=ActionStatus::Ignored;out.recover=false;return out;}
    if(!old.clip.valid()||!(old.clip.scope==old.ticket.plan.scope)||old.clip.action!=old.ticket.plan.sequence||
       old.clip.asset!=old.definition.asset||old.clip.assetRevision!=old.definition.assetRevision||
       old.clip.length!=old.definition.length||old.clip.simTick!=old.ticket.lastTick)return out;
    if(!matchingClip(old.definition,old.ticket.plan,clip,view)||
       (finish&&clip.phase!=ClipPhase::Finished)||(!finish&&!visible(clip.phase)))return out;
    out.decision=advance(old.ticket,view,phase,finish,provider);
    switch(out.decision.outcome){
    case Outcome::AwaitView:
        suspend();return out;
    case Outcome::Abort:case Outcome::Complete:
        out.next.ticket=out.decision.next;out.next.clip=clip;out.next.clip.phase=ClipPhase::Finished;
        out.status=ActionStatus::Ended;return out;
    case Outcome::Ignored:out.status=ActionStatus::Ignored;out.recover=false;return out;
    case Outcome::Proceed:break;
    default:return out;
    }
    const unsigned p=unsigned(phase);
    Vec2 relativeVelocity;
    const bool continuous=clip.section==old.clip.section&&clip.cycle==old.clip.cycle;
    if((!continuous&&!noMotionTransition)||(continuous&&noMotionTransition)){
        suspend();return out;
    }
    if(continuous&&old.definition.modes[p]!=DriveMode::None&&
       !evaluate(old.clip,clip,out.decision,relativeVelocity)){
        suspend();return out;
    }
    out.drive=prepareDrive(out.decision,view,old.definition.modes[p],old.definition.supportRoles[p],
        relativeVelocity,old.definition.gripOffsets[p],old.definition.limits[p]);
    if(out.drive.status!=DriveStatus::Ready&&out.drive.status!=DriveStatus::Neutral){
        suspend();return out;
    }
    out.next.ticket=out.decision.next;out.next.clip=clip;out.status=ActionStatus::Ready;out.recover=false;
    return out;
}
// Store ActionState + accepted command with D5's bounded NP history. Presentation
// serials/instance IDs never belong here. A missing historical view requires D5
// correction/resync: copying restored ActionState clears suspension only when
// its exact geometry and command history are available. No standalone RPC codec.
}
