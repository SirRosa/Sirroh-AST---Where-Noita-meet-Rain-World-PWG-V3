// GP-020-D: isolated Box2D 3.2 portable contract prototype. No UE/AST dependency.
// Single precision, SI solver, application X/Z centimeters. One authoritative world.
#pragma once
#include <box2d/box2d.h>
#include <box2d/math_functions.h>
#include "BeamEntryRay32.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <vector>
#include <array>
#include <optional>
#include <cstring>
#include "Traversal/ActionRuntime.h"
#include "Traversal/MovingFeatureView.h"

namespace d32 {
struct XZ {float x=0,z=0;};
inline b2Vec2 meters(XZ p){return {p.x*.01f,p.z*.01f};}
inline XZ cm(b2Vec2 p){return {p.x*100.f,p.y*100.f};}
inline bool finite(XZ p){return std::isfinite(p.x)&&std::isfinite(p.z);}
inline float dot(b2Vec2 a,b2Vec2 b){return a.x*b.x+a.y*b.y;}
inline float cross(b2Vec2 a,b2Vec2 b){return a.x*b.y-a.y*b.x;}
// CP782: ordinary ride platform, not the legacy RagdollLevel trap.
namespace ride32 {
inline constexpr XZ half{150.f,5.f}, initial{-200.f,40.f};
inline constexpr float speed=40.f, turn=450.f, acceleration=60.f;
inline bool poseValid(XZ p,XZ v){return finite(p)&&finite(v)&&std::abs(p.x)<=470.f&&std::abs(p.z-initial.z)<.01f&&std::abs(v.x)<=speed+.01f&&std::abs(v.z)<.01f;}
inline float nextV(XZ p,XZ v){const float target=p.x>=turn?-speed:p.x<=-turn?speed:v.x<0?-speed:speed;return std::clamp(target,v.x-acceleration/60.f,v.x+acceleration/60.f);}
}
struct Key{uint64_t epoch=0,id=0;bool operator==(const Key&)const=default;};
struct Record{
    Key key{};b2BodyId body=b2_nullBodyId;b2ShapeId shape=b2_nullShapeId;b2JointId joint=b2_nullJointId;
    Key a{},b{}; // joints' app endpoints
};
struct Event{
    uint64_t frame=0,a=0,b=0; // coalesced contact BEGIN pair once per application frame
    bool operator==(const Event&)const=default;
    bool operator<(const Event& x)const{return std::tie(frame,a,b)<std::tie(x.frame,x.a,x.b);}
};
namespace terrain::j3::traversalwire {class NativeFrontStep;class NativeGripCutoverProof;}
// Local capability minted exclusively by the independently validated
// native owner step. Not part of RPC, topology wire or POI generation.
class NativePOIMotorBinding final {
    friend class terrain::j3::traversalwire::NativeFrontStep;
    friend class terrain::j3::traversalwire::NativeGripCutoverProof;
    pwg::traversal::Scope scope_;
    pwg::traversal::Ref ref_;
    uint64_t action_,tick_,receipt_,profile_;
    Key body_;
    XZ point_,half_;
    NativePOIMotorBinding(const pwg::traversal::DriveCommand& d,Key body,XZ point,XZ half):
        scope_(d.scope),ref_(d.support),action_(d.action),tick_(d.tick),receipt_(d.receipt),
        profile_(d.profile),body_(body),point_(point),half_(half){}
public:
    bool matches(const pwg::traversal::DriveCommand& d,Key body,XZ point,uint64_t domainTick)const{
        return scope_==d.scope&&action_==d.action&&tick_==domainTick&&receipt_==d.receipt&&
            profile_==d.profile&&body_==body&&point_.x==point.x&&point_.z==point.z&&
            std::tie(ref_.source,ref_.owner,ref_.generation,ref_.feature,ref_.bundle,ref_.parameter)==
            std::tie(d.support.source,d.support.owner,d.support.generation,d.support.feature,d.support.bundle,d.support.parameter);
    }
    bool shape(double hx,double hz)const{
        return std::abs(half_.x-hx)<=.001&&std::abs(half_.z-hz)<=.001;
    }
    bool operator==(const NativePOIMotorBinding& b)const{
        return scope_==b.scope_&&action_==b.action_&&tick_==b.tick_&&receipt_==b.receipt_&&
            profile_==b.profile_&&body_==b.body_&&point_.x==b.point_.x&&point_.z==b.point_.z&&
            half_.x==b.half_.x&&half_.z==b.half_.z&&
            std::tie(ref_.source,ref_.owner,ref_.generation,ref_.feature,ref_.bundle,ref_.parameter)==
            std::tie(b.ref_.source,b.ref_.owner,b.ref_.generation,b.ref_.feature,b.ref_.bundle,b.ref_.parameter);
    }
};
struct NativeTraversalDrive {
    pwg::traversal::DriveCommand command; Key support{}; XZ localAnchor{};
    std::optional<NativePOIMotorBinding> poi{};
};
// Internal owner input, NOT a client-authored command or wire descriptor.
// Every tick stores the accepted selection/phase and exact resolved drive.
namespace tr=pwg::traversal;
inline bool sameRef(const tr::Ref& a,const tr::Ref& b){
    return std::tie(a.source,a.owner,a.generation,a.feature,a.bundle,a.parameter)==
           std::tie(b.source,b.owner,b.generation,b.feature,b.bundle,b.parameter);
}
inline bool sameAnchor(const tr::Anchor& a,const tr::Anchor& b){
    return std::tie(a.x,a.z,a.nx,a.nz,a.vx,a.vz)==std::tie(b.x,b.z,b.nx,b.nz,b.vx,b.vz);
}
inline bool sameLimits(const tr::DriveLimits& a,const tr::DriveLimits& b){
    return std::tie(a.maxSpeedCmS,a.maxForceKgCmS2,a.maxGripErrorCm,a.gripGainPerS)==
           std::tie(b.maxSpeedCmS,b.maxForceKgCmS2,b.maxGripErrorCm,b.gripGainPerS);
}
inline bool sameVec(tr::Vec2 a,tr::Vec2 b){return a.x==b.x&&a.z==b.z;}
inline bool sameAction(const tr::ActionState& a,const tr::ActionState& b){
    const auto& p=a.ticket.plan;const auto& q=b.ticket.plan;
    if(!(p.scope==q.scope)||std::tie(p.sequence,p.startTick,p.expiresTick,p.profile,p.required,p.grips,p.predecessor)!=
       std::tie(q.sequence,q.startTick,q.expiresTick,q.profile,q.required,q.grips,q.predecessor)||
       std::tie(a.ticket.phase,a.ticket.lastTick,a.ticket.held,a.ticket.active,a.suspended)!=
       std::tie(b.ticket.phase,b.ticket.lastTick,b.ticket.held,b.ticket.active,b.suspended))return false;
    for(unsigned i=0;i<tr::RoleCount;++i)if(!sameRef(p.targets[i],q.targets[i]))return false;
    const auto& d=a.definition;const auto& e=b.definition;
    if(std::tie(d.id,d.revision,d.asset,d.assetRevision,d.profile,d.length,d.velocitySpace,d.modes,d.supportRoles)!=
       std::tie(e.id,e.revision,e.asset,e.assetRevision,e.profile,e.length,e.velocitySpace,e.modes,e.supportRoles))return false;
    for(unsigned i=0;i<tr::PhaseCount;++i)if(!sameLimits(d.limits[i],e.limits[i])||!sameVec(d.gripOffsets[i],e.gripOffsets[i]))return false;
    const auto& x=a.clip;const auto& y=b.clip;
    return tr::sameClip(x,y)&&std::tie(x.section,x.cycle,x.simTick,x.position,x.length,x.rate,x.blendSeconds,x.phase)==
           std::tie(y.section,y.cycle,y.simTick,y.position,y.length,y.rate,y.blendSeconds,y.phase);
}
inline bool sameDrive(const NativeTraversalDrive& a,const NativeTraversalDrive& b){
    const auto& x=a.command;const auto& y=b.command;
    return a.poi==b.poi&&a.support==b.support&&a.localAnchor.x==b.localAnchor.x&&a.localAnchor.z==b.localAnchor.z&&x.scope==y.scope&&
        std::tie(x.action,x.tick,x.receipt,x.profile,x.mode,x.supportRole)==std::tie(y.action,y.tick,y.receipt,y.profile,y.mode,y.supportRole)&&
        sameRef(x.support,y.support)&&sameAnchor(x.anchor,y.anchor)&&sameVec(x.relativeVelocity,y.relativeVelocity)&&
        sameVec(x.gripOffset,y.gripOffset)&&sameLimits(x.limits,y.limits);
}
struct AcceptedTraversalFrame {
    tr::ActionState state;
    std::optional<NativeTraversalDrive> drive;
    bool operator==(const AcceptedTraversalFrame& o)const{
        return sameAction(state,o.state)&&bool(drive)==bool(o.drive)&&(!drive||sameDrive(*drive,*o.drive));
    }
};
inline bool validActionState(const tr::ActionState& a,Key pawn,uint64_t tick){
    const auto& t=a.ticket;const auto& p=t.plan;
    if(!tick||!p.valid()||bool(p.predecessor)!=tr::nativeExplicitSuccessorAsset(a.definition.asset)||p.scope.domainEpoch!=pawn.epoch||p.startTick>tick||t.lastTick!=tick||
       unsigned(t.phase)>=tr::PhaseCount||!tr::matchingClip(a.definition,p,a.clip,{p.scope,tick,p.profile,1,true}))return false;
    if(t.active){
        if(tick>=p.expiresTick)return false;
        return a.suspended?(!t.held&&a.clip.phase==tr::ClipPhase::Suspended):
            (t.held==p.grips[unsigned(t.phase)]&&tr::visible(a.clip.phase));
    }
    return !t.held&&!a.suspended&&a.clip.phase==tr::ClipPhase::Finished;
}
inline bool validAcceptedTraversal(const AcceptedTraversalFrame& f,Key pawn,uint64_t tick){
    const auto& a=f.state;const auto& t=a.ticket;const auto& p=t.plan;
    if(!validActionState(a,pawn,tick))return false;
    const unsigned phase=unsigned(t.phase);
    if(!t.active||a.suspended||a.definition.modes[phase]==tr::DriveMode::None)return !f.drive;
    if(!f.drive)return false;
    const auto& n=*f.drive;const auto& d=n.command;
    if(!(d.scope==p.scope)||d.tick!=tick||d.action!=p.sequence||d.profile!=p.profile||!d.receipt||
       d.mode!=a.definition.modes[phase]||d.supportRole!=a.definition.supportRoles[phase]||
       !sameLimits(d.limits,a.definition.limits[phase])||!sameVec(d.gripOffset,a.definition.gripOffsets[phase])||
       !d.relativeVelocity.finite()||!finite(n.localAnchor))return false;
    if(d.support.source==tr::Source::POI){
        if(!n.poi||(a.definition.asset!=1&&a.definition.asset!=2)||
           !n.poi->matches(d,n.support,n.localAnchor,tick))return false;
    }else if(n.poi)return false;
    if(d.mode==tr::DriveMode::Free)return n.support==Key{};
    const unsigned role=unsigned(d.supportRole);
    return role<tr::RoleCount&&(p.required[phase]&tr::bit(d.supportRole))&&
        (d.mode!=tr::DriveMode::Grip||(t.held&tr::bit(d.supportRole)))&&
        sameRef(d.support,p.targets[role])&&d.anchor.valid()&&n.support.epoch==pawn.epoch&&n.support.id&&n.support!=pawn;
}
// Only the authority owner may generate this deterministic recovery frame.
inline AcceptedTraversalFrame abortTraversal(const tr::ActionState& prior,uint64_t tick){
    AcceptedTraversalFrame out;out.state=prior;
    out.state.ticket.active=false;out.state.ticket.held=0;out.state.ticket.lastTick=tick;
    out.state.clip.simTick=tick;out.state.clip.phase=tr::ClipPhase::Finished;out.state.suspended=false;
    return out;
}
// Scoped AST continuation: one atomic accepted command replaces the
// existing held static Front ledge with its authored climb-up action.
// No generic active sequence replacement, history rewrite, or teleport.
// The existing authority/AP dependency admission independently validates
// the entire new plan and immutable definition against the exact lease.
// Type5 retains its immutable authored offset and rear anchor. This only
// classifies the exact rear-held contract, never converts it to asset94.
inline bool canonicalVault5Plan(const tr::Plan& p,const tr::ActionDefinition& d){
    constexpr auto front=tr::bit(tr::Role::Front),source=tr::bit(tr::Role::Support);
    const auto& rear=p.targets[0];const auto& approach=p.targets[3];
    return d.asset==5&&d.id/2==5&&d.valid()&&p.valid()&&p.profile==d.profile&&
        d.profile==d.revision&&!p.predecessor&&
        p.required==std::array<uint8_t,tr::PhaseCount>{uint8_t(front|source),front,0,0}&&
        p.grips==std::array<uint8_t,tr::PhaseCount>{0,front,0,0}&&
        d.modes==std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}&&
        d.supportRoles[0]==tr::Role::Support&&d.supportRoles[1]==tr::Role::Front&&
        rear.valid()&&approach.valid()&&rear.source==tr::Source::Terrain&&approach.source==tr::Source::Terrain&&
        rear.owner==approach.owner&&rear.generation==approach.generation&&rear.feature==approach.feature&&rear.bundle==approach.bundle&&
        ((rear.parameter==0&&approach.parameter==1)||(rear.parameter==1&&approach.parameter==0))&&
        !p.targets[1].valid()&&!p.targets[2].valid();
}
inline bool canonicalVault5Terminal(const tr::ActionState& s){
    const auto& t=s.ticket;const auto& p=t.plan;
    return canonicalVault5Plan(p,s.definition)&&t.active&&!s.suspended&&
        t.phase==tr::Phase::Attached&&t.held==tr::bit(tr::Role::Front)&&
        s.clip.position==s.definition.length&&s.clip.section==1&&s.clip.rate==1.&&
        t.lastTick>=p.startTick&&t.lastTick<p.expiresTick&&tr::visible(s.clip.phase)&&
        tr::matchingClip(s.definition,p,s.clip,{p.scope,t.lastTick,p.profile,1,true});
}
inline bool permitsHangUpSuccessor(const tr::ActionState& old,const tr::Plan& p,const tr::ActionDefinition& def,uint64_t tick){
    const auto& t=old.ticket;const auto& a=t.plan;const auto& prior=old.definition;
    const auto front=tr::bit(tr::Role::Front);
    const auto asset=prior.asset;
    const uint64_t expected=(canonicalVault5Terminal(old)||asset==1||asset==2||asset==94||asset==78||tr::nativeVerticalHopDestinationStyle(asset)==0||asset==80||asset==81||asset==86)?25:
        (asset==3||asset==4||asset==95||asset==79||asset==82||asset==83||asset==87||tr::nativeVerticalHopDestinationStyle(asset)==1)?26:0;
    if(!expected||def.asset!=expected||prior.id/2!=asset||def.id/2!=expected||
       prior.id%2!=def.id%2||!t.active||old.suspended||t.phase!=tr::Phase::Attached||t.held!=front||
       prior.modes[unsigned(t.phase)]!=tr::DriveMode::Grip||
       prior.supportRoles[unsigned(t.phase)]!=tr::Role::Front||
       t.lastTick==UINT64_MAX||tick!=t.lastTick+1||tick>=a.expiresTick||
       !p.valid()||!def.valid()||p.predecessor||p.scope!=a.scope||p.sequence<=a.sequence||p.startTick!=tick||p.profile!=def.profile||
       a.targets[0].source!=tr::Source::Terrain||!sameRef(p.targets[0],a.targets[0]))return false;
    for(unsigned i=0;i<tr::PhaseCount;++i)
        if(p.required[i]!=front||p.grips[i]!=0||def.modes[i]!=tr::DriveMode::Supported||
           def.supportRoles[i]!=tr::Role::Front)return false;
    for(unsigned i=1;i<tr::RoleCount;++i)if(p.targets[i].valid())return false;
    return true;
}
// Distinct vertical braced Hop successor. Geometry and actual source/target
// support/clearance are independently authenticated by the existing owner.
// The exact predecessor is explicit, so a denied offer never forces sequence reuse.
// Immutable compatibility can be checked before ACK without inventing a
// future attached pose or action state. Start still needs the actual held
// state and exact contiguous tick, plus the owner's geometry/clearance.
inline bool compatibleBracedHopPlans(const tr::Plan& a,const tr::ActionDefinition& prior,
                                    const tr::Plan& p,const tr::ActionDefinition& def){
    constexpr auto front=tr::bit(tr::Role::Front),source=tr::bit(tr::Role::Support);
    constexpr auto attached=unsigned(tr::Phase::Attached);
    const auto asset=prior.asset;
    const auto& oldFront=a.targets[unsigned(tr::Role::Front)];
    const auto& newFront=p.targets[unsigned(tr::Role::Front)];
    const auto& newSource=p.targets[unsigned(tr::Role::Support)];
    const bool back=tr::nativeBackHopAsset(def.asset);
    const bool sourceBraced=canonicalVault5Plan(a,prior)||asset==1||asset==2||asset==94||asset==78||tr::nativeVerticalHopDestinationStyle(asset)==0||asset==80||asset==81||asset==86;
    const bool sourceFree=asset==3||asset==4||asset==95||asset==79||asset==82||asset==83||asset==87||tr::nativeVerticalHopDestinationStyle(asset)==1;
    // Opposite-side BackHop is a distinct authenticated successor; the
    // original vertical Hop keeps its same-side, exact source-style contract.
    if(!(back?(sourceBraced||sourceFree):(tr::nativeVerticalHopSourceStyle(def.asset)==0?sourceBraced:tr::nativeVerticalHopSourceStyle(def.asset)==1&&sourceFree))||
       !tr::nativeLedgeHopAsset(def.asset)||!a.valid()||!prior.valid()||!p.valid()||!def.valid()||
       prior.id/2!=asset||def.id/2!=def.asset||((prior.id%2==def.id%2)==back)||
       a.profile!=prior.profile||bool(a.predecessor)!=tr::nativeExplicitSuccessorAsset(asset)||
       a.required[attached]!=front||a.grips[attached]!=front||
       prior.modes[attached]!=tr::DriveMode::Grip||prior.supportRoles[attached]!=tr::Role::Front||
       p.scope!=a.scope||p.predecessor!=a.sequence||p.sequence<=a.sequence||
       p.startTick<=a.startTick||p.startTick>=a.expiresTick||p.profile!=def.profile||
       !oldFront.valid()||oldFront.source!=tr::Source::Terrain||newFront.source!=tr::Source::Terrain||
       !sameRef(newSource,oldFront)||sameRef(newFront,oldFront)||newFront.bundle!=oldFront.bundle)return false;
    if(p.targets[unsigned(tr::Role::Back)].valid()||p.targets[unsigned(tr::Role::Landing)].valid())return false;
    return p.required==std::array<uint8_t,tr::PhaseCount>{uint8_t(front|source),front,0,0}&&
        p.grips==std::array<uint8_t,tr::PhaseCount>{0,front,0,0}&&
        def.modes==std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}&&
        def.supportRoles[0]==tr::Role::Front&&def.supportRoles[1]==tr::Role::Front;
}
inline bool permitsBracedHopSuccessor(const tr::ActionState& old,const tr::Plan& p,const tr::ActionDefinition& def,uint64_t tick){
    const auto& t=old.ticket;
    return t.active&&!old.suspended&&t.phase==tr::Phase::Attached&&t.held==tr::bit(tr::Role::Front)&&
        t.lastTick!=UINT64_MAX&&tick==t.lastTick+1&&p.startTick==tick&&
        (old.definition.asset!=5||canonicalVault5Terminal(old))&&
        compatibleBracedHopPlans(t.plan,old.definition,p,def);
}
// Vertical success may replace only the exact active supported wall run.
// This does not certify target height, notify timing or physical clearance;
// the shared native owner must prove those on the actual scheduled frame.
inline bool compatibleVerticalSuccessPlans(const tr::Plan& a,const tr::ActionDefinition& prior,
                                    const tr::Plan& p,const tr::ActionDefinition& def){
    constexpr auto front=tr::bit(tr::Role::Front),source=tr::bit(tr::Role::Support);
    if(!tr::nativeVerticalStartAsset(prior.asset)||!tr::nativeVerticalSuccessAsset(def.asset)||
       !a.valid()||!prior.valid()||!p.valid()||!def.valid()||a.predecessor||
       prior.id/2!=prior.asset||def.id/2!=def.asset||prior.id%2!=def.id%2||
       a.profile!=prior.profile||p.profile!=def.profile||p.scope!=a.scope||
       p.predecessor!=a.sequence||p.sequence<=a.sequence||p.startTick<=a.startTick||p.startTick>=a.expiresTick||
       a.targets[0].source!=tr::Source::Terrain||p.targets[0].source!=tr::Source::Terrain||
       !sameRef(p.targets[unsigned(tr::Role::Support)],a.targets[0])||sameRef(p.targets[0],a.targets[0])||
       p.targets[0].bundle!=a.targets[0].bundle)return false;
    for(unsigned i=0;i<tr::PhaseCount;++i)
        if(a.required[i]!=front||a.grips[i]||prior.modes[i]!=tr::DriveMode::Supported||prior.supportRoles[i]!=tr::Role::Front)return false;
    if(p.targets[unsigned(tr::Role::Back)].valid()||p.targets[unsigned(tr::Role::Landing)].valid())return false;
    return p.required==std::array<uint8_t,tr::PhaseCount>{uint8_t(front|source),front,0,0}&&
        p.grips==std::array<uint8_t,tr::PhaseCount>{0,front,0,0}&&
        def.modes==std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}&&
        def.supportRoles[0]==tr::Role::Front&&def.supportRoles[1]==tr::Role::Front;
}
inline bool permitsVerticalSuccessor(const tr::ActionState& old,const tr::Plan& p,const tr::ActionDefinition& def,uint64_t tick){
    const auto& t=old.ticket;
    return t.active&&!old.suspended&&(t.phase==tr::Phase::Transfer||t.phase==tr::Phase::Recovery)&&!t.held&&
        t.lastTick!=UINT64_MAX&&tick==t.lastTick+1&&p.startTick==tick&&
        compatibleVerticalSuccessPlans(t.plan,old.definition,p,def);
}
inline bool continuesTraversal(const tr::ActionState& old,const tr::ActionState& next){
    if(!old.ticket.active)return !next.ticket.active||
        ((next.definition.asset!=25&&next.definition.asset!=26&&!tr::nativeExplicitSuccessorAsset(next.definition.asset))&&next.ticket.plan.sequence>old.ticket.plan.sequence);
    if(next.ticket.plan.sequence!=old.ticket.plan.sequence)
        return next.ticket.active&&!next.suspended&&next.ticket.phase==tr::Phase::Approach&&!next.ticket.held&&
            next.clip.phase==tr::ClipPhase::Playing&&next.ticket.lastTick==next.ticket.plan.startTick&&
            (permitsHangUpSuccessor(old,next.ticket.plan,next.definition,next.ticket.lastTick)||
             permitsBracedHopSuccessor(old,next.ticket.plan,next.definition,next.ticket.lastTick)||
             permitsVerticalSuccessor(old,next.ticket.plan,next.definition,next.ticket.lastTick));
    if(old.ticket.lastTick==UINT64_MAX||next.ticket.lastTick!=old.ticket.lastTick+1||
       unsigned(next.ticket.phase)<unsigned(old.ticket.phase)||
       unsigned(next.ticket.phase)>unsigned(old.ticket.phase)+1||
       (old.suspended&&next.ticket.active&&!next.suspended))return false;
    // The existing history is the sole owner of accepted immutable definition
    // and targets. Rebind is a separate verified cutover operation, not a tick.
    auto normalized=next;normalized.ticket.phase=old.ticket.phase;
    normalized.ticket.lastTick=old.ticket.lastTick;normalized.ticket.held=old.ticket.held;
    normalized.ticket.active=old.ticket.active;normalized.clip=old.clip;normalized.suspended=old.suspended;
    return sameAction(old,normalized);
}
// CP102: opt-in native continuous step state; stored in owner history with Intent.
// Anchor coordinates are SI metres; keys are application IDs, never native handles.
struct ContinuousStepState {
    Key lower{},upper{};
    uint64_t geometry=0;
    float start=0,edge=0,base=0,rise=0,dir=0,lowerX=0,upperX=0,speedLimit=0,half=0,lowerHeight=0;
    uint16_t ticks=0;
    uint8_t kind=0,curvePower=0,stance=0; // 0 ascent, 1 loaded notch, 2 descent, 3 shallow dip, 4 bump; stance 0 source/1 target
    uint8_t phase=0; // 0 idle, 1 approach/lift, 2 await actual contact
    bool operator==(const ContinuousStepState&)const=default;
};
// Separate virtual-leg witness: never used as native ContactView.
struct ContinuousFootPlan {
    Key stance{},other{};
    XZ stancePoint{},otherPoint{};
    float progress=0;
    bool onTarget=false;
    uint8_t kind=0,phase=0;
};
struct Intent{Key pawn{};float relativeSpeedCm=0,groundForce=700,airForce=100,mu=1.1f;bool active=false,jumpHeld=false,jumpThisFrame=false;float jumpCm=0;std::optional<NativeTraversalDrive> traversal;bool traversalGripLost=false;std::optional<tr::ActionState> action;ContinuousStepState step{};};
struct Command{
    enum Type{Drive,Remove,StaticBox,Jump,DynamicCircle,ResizePawnCapsule,Traversal} type=Drive;Key key{};
    float value=0;XZ p{},half{};bool active=true;XZ velocity{};float mass=0,gravity=1;NativeTraversalDrive traversal{};
    std::optional<tr::ActionState> action;uint64_t domainTick=0;
};
struct ContactView{Key support{};XZ point{},pointVelocity{};float nz=0,normalImpulse=0;float nx=0;};
struct DriveSample{float impulse=0,budget=0,supportLoad=0,relativeBefore=0,relativeAfter=0;Key support{},pawn{};bool gripLost=false;XZ stepCorrection{};float stepLiftImpulse=0;uint8_t stepPhase=0;Key stepStance{};XZ stepStancePoint{};}; // impulse: N*s (signed for traction), budget: N
struct PairContact{float minSepCm=0,impulse=0;int points=0;};
struct PairSample{Key a{},b{};PairContact contact{};float peakSpeedB=0;};
struct Pose{XZ p{},v{};float angle=0,omega=0;};
// Authority-validated capsule admission descriptor; no native handles on the wire.
struct PawnAdmission{Key key{};XZ position{},velocity{};float radius=0,halfHeight=0,mass=0;};
class World;
namespace terrain::j3 {class JoinAdmission;}
// Only the J3 canonical-field owner-side preflight can create this synchronous
// permit. Ordinary Session/Coordinator join still rejects one-sided chains.
class TerrainJoinPermit final{
    friend class World;
    friend class terrain::j3::JoinAdmission;
    const World* world_;
    const uint64_t frame_,revision_,high_;
    const PawnAdmission admission_;
    TerrainJoinPermit(const World& world,uint64_t frame,uint64_t revision,uint64_t high,const PawnAdmission& a):
        world_(&world),frame_(frame),revision_(revision),high_(high),admission_(a){}
public:
    TerrainJoinPermit(const TerrainJoinPermit&)=delete;
    TerrainJoinPermit& operator=(const TerrainJoinPermit&)=delete;
};
struct Query{bool hit=false;XZ point{},normal{};float fraction=0;};
inline Query castPair(const b2ShapeProxy& a,const b2ShapeProxy& b,b2Transform xa,b2Transform xb,XZ delta){
    b2ShapeCastPairInput in{};in.proxyA=a;in.proxyB=b;in.transform=b2InvMulTransforms(xa,xb);
    in.translationB=b2InvRotateVector(xa.q,meters(delta));in.maxFraction=1;
    auto h=b2CastShape(&in);if(!h.hit)return {};
    auto n=b2RotateVector(xa.q,h.normal);return {true,cm(b2TransformPoint(xa,h.point)),{n.x,n.y},h.fraction};
}
inline XZ distancePoint(const b2ShapeProxy& a,const b2ShapeProxy& b,b2Transform xa,b2Transform xb){
    b2DistanceInput in{};in.proxyA=a;in.proxyB=b;in.transform=b2InvMulTransforms(xa,xb);in.useRadii=true;
    b2SimplexCache cache{};auto h=b2ComputeShapeDistance(&in,&cache,nullptr,0);
    return cm(b2TransformPoint(xa,h.pointA));
}
namespace p3 { class RigBoundary; class DesignedRigBoundary; class RigPolicyBoundary; }
namespace terrain { class Boundary; class JointBoundary; }
namespace topology { class AuthorityReceipt; }
class World{
    friend class Session; // attached membership boundary only
    friend class topology::AuthorityReceipt;
    friend class terrain::JointBoundary;
    friend class terrain::Boundary; // isolated GP030 consumer candidate
    friend class p3::RigBoundary; // offline same-world boundary candidate
    friend class p3::DesignedRigBoundary; // separate authored SP occupation; no legacy fixture changes
    friend class p3::RigPolicyBoundary; // RIG scoped disabled probe and read-only capture
    static constexpr size_t maxRecords=2048,maxPending=8192;
    b2WorldId w=b2_nullWorldId;uint64_t epoch,frame=0,revision=0,high=0,confirmed=0;
    bool poisoned=false;int refresh;
    const bool continuousSteps;
    const size_t recordCapacity_;
    std::vector<Record> records;std::vector<Event> pending;
    Key ridePlatform{};
    std::vector<Intent> intents;
    struct Entry{
        uint64_t epoch=0,frame=0,revision=0,high=0;std::vector<Intent> intents;
        std::vector<uint8_t> image;std::vector<Record> records;std::vector<Event> pending;
        size_t bytes()const{return sizeof(Entry)+image.capacity()+records.capacity()*sizeof(Record)+pending.capacity()*sizeof(Event)+intents.capacity()*sizeof(Intent);}
    };
    std::deque<Entry> history;size_t bytes=0,limit,maxFrames;
    Record* find(Key k){if(k.epoch!=epoch||!k.id)return nullptr;auto it=std::find_if(records.begin(),records.end(),[&](const Record& r){return r.key==k;});return it==records.end()?nullptr:&*it;}
    const Record* find(Key k)const{return const_cast<World*>(this)->find(k);}
    bool newKey(Key k)const{return k.epoch==epoch&&k.id>high&&records.size()<recordCapacity_;}
    void rebind(){
        for(auto& r:records){
            if(B2_IS_NON_NULL(r.body)){if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape))throw std::runtime_error("invalid restored body/shape");b2Body_SetUserData(r.body,&r);b2Shape_SetUserData(r.shape,&r);}
            else{if(!b2Joint_IsValid(r.joint))throw std::runtime_error("invalid restored joint");b2Joint_SetUserData(r.joint,&r);}
        }
    }
    void add(Record r){high=r.key.id;records.push_back(r);++revision;rebind();}
    bool validGeom(XZ p,XZ h,float mass)const{return finite(p)&&finite(h)&&h.x>0&&h.z>0&&std::isfinite(mass)&&mass>=0;}
    void collect(){
        auto ev=b2World_GetContactEvents(w);
        for(int i=0;i<ev.beginCount;++i){
            const auto& e=ev.beginEvents[i];if(!b2Shape_IsValid(e.shapeIdA)||!b2Shape_IsValid(e.shapeIdB))continue;
            auto* a=static_cast<Record*>(b2Shape_GetUserData(e.shapeIdA));auto* b=static_cast<Record*>(b2Shape_GetUserData(e.shapeIdB));
            if(!a||!b)continue;Event x{frame+1,std::min(a->key.id,b->key.id),std::max(a->key.id,b->key.id)};
            if(x.frame<=confirmed||std::find(pending.begin(),pending.end(),x)!=pending.end())continue;
            if(pending.size()>=maxPending){poisoned=true;throw std::runtime_error("unconfirmed event capacity exhausted");}
            pending.push_back(x);
        }
    }
    // The Attached retirement path may destroy only an independent pawn
    // capsule, never a body carrying a native joint. Check the actual
    // native joint count/endpoints as well as the tracked app endpoints.
    bool detachedPawnForRetirement(Key k)const{
        const auto* r=find(k);
        if(poisoned||!r||!b2Body_IsValid(r->body)||!b2Shape_IsValid(r->shape)||
           b2Body_GetType(r->body)!=b2_dynamicBody||b2Shape_GetType(r->shape)!=b2_capsuleShape||
           !bindingValid(k)||std::count_if(intents.begin(),intents.end(),[&](const auto& i){return i.pawn==k;})!=1)return false;
        int joints=0;
        for(const auto& record:records){
            if(B2_IS_NULL(record.joint))continue;
            ++joints;
            if(!b2Joint_IsValid(record.joint)||record.a==k||record.b==k||
               B2_ID_EQUALS(b2Joint_GetBodyA(record.joint),r->body)||
               B2_ID_EQUALS(b2Joint_GetBodyB(record.joint),r->body))return false;
        }
        return joints==b2World_GetCounters(w).jointCount;
    }
    bool remove(Key k){
        auto* r=find(k);if(!r)return false;auto copy=*r;
        if(B2_IS_NON_NULL(copy.body)){
            b2DestroyBody(copy.body);
            std::erase_if(records,[&](const Record& x){return x.key==k||x.a==k||x.b==k;});
            std::erase_if(intents,[&](const Intent& i){return i.pawn==k;});
        }else{b2DestroyJoint(copy.joint);std::erase_if(records,[&](const Record& x){return x.key==k;});}
        ++revision;rebind();return true;
    }
    // Authority-observed stance, replayed as one frame command. Keep the
    // same independent pawn, stable key, feet and mass; no arbitrary shape.
    bool validStance(const Command& c)const{
        if(!detachedPawnForRetirement(c.key)||!finite(c.half)||!std::isfinite(c.value)||
           c.half.x<1||c.half.z-c.half.x<1||c.value-c.half.x<1||c.value>1000||
           std::abs(c.half.z-c.value)<.01f)return false;
        const auto* rec=find(c.key);
        const auto cap=b2Shape_GetCapsule(rec->shape);
        const float radius=cap.radius*100.f;
        const float half=(cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1)))*100.f;
        return std::abs(radius-c.half.x)<.01f&&std::abs(half-c.half.z)<.01f&&
            b2Body_IsEnabled(rec->body)&&b2Body_GetMass(rec->body)>0&&revision<std::numeric_limits<uint64_t>::max();
    }
    bool resizeStance(const Command& c){
        if(!validStance(c))return false;
        auto* rec=find(c.key);
        const float mass=b2Body_GetMass(rec->body);
        const auto oldPos=b2Body_GetPosition(rec->body);
        const auto vel=b2Body_GetLinearVelocity(rec->body);
        const float r=c.half.x*.01f,h=(c.value-c.half.x)*.01f;
        const b2Capsule cap{{0,-h},{0,h},r};
        b2Shape_SetCapsule(rec->shape,&cap);
        b2Shape_SetDensity(rec->shape,mass/(4*r*h+3.14159265358979323846f*r*r),true);
        b2Body_SetTransform(rec->body,{oldPos.x,oldPos.y+(c.value-c.half.z)*.01f},b2MakeRot(0));
        b2Body_SetLinearVelocity(rec->body,vel);
        ++revision;
        return bindingValid(c.key)&&std::abs(b2Body_GetMass(rec->body)-mass)<.01f;
    }
    struct Support{Key key{};b2BodyId body=b2_nullBodyId;b2Vec2 point{},normal{};float impulse=0;};
    Support support(b2BodyId pawn)const{
        int count=b2Body_GetContactCapacity(pawn);std::vector<b2ContactData> cs(count);
        if(count)cs.resize(b2Body_GetContactData(pawn,cs.data(),count));
        Support best{};
        // A single walkable manifold remains the preferred support. In a
        // narrow notch the capsule can rest on two steep lower-cap contacts:
        // neither normal is walkable individually, yet their real impulses
        // balance gravity. Treat that combined static support as ground, not
        // a new collision, pose adjustment, wall climb or dynamic attachment.
        std::vector<Support> notch;
        auto* pr=static_cast<Record*>(b2Body_GetUserData(pawn));
        const bool capsule=pr&&b2Shape_IsValid(pr->shape)&&b2Shape_GetType(pr->shape)==b2_capsuleShape;
        const float lowerCap=capsule?b2Body_GetWorldPoint(pawn,b2Shape_GetCapsule(pr->shape).center1).y:0.f;
        for(auto& c:cs){
            bool a=B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdA),pawn);
            auto other=b2Shape_GetBody(a?c.shapeIdB:c.shapeIdA);
            auto* r=static_cast<Record*>(b2Body_GetUserData(other));if(!r)continue;
            auto n=a?b2Neg(c.manifold.normal):c.manifold.normal;
            const bool single=n.y>=.7f;
            const bool corner=capsule&&!single&&n.y>=.1f&&std::abs(n.x)>.1f&&b2Body_GetType(other)==b2_staticBody;
            if(!single&&!corner)continue;
            float total=0; b2Vec2 weighted{};
            for(int i=0;i<c.manifold.pointCount;++i){
                auto p=c.manifold.points[i];
                // Previous-step total actual impulse includes warm start; use as conservative load estimate, not new impulse.
                if(p.separation>.005f||p.totalNormalImpulse<=0)continue;
                auto q=b2OffsetPos(b2Body_GetWorldCenter(other),a?p.anchorB:p.anchorA);
                if(corner&&q.y>lowerCap+.005f)continue;
                total+=p.totalNormalImpulse;weighted=b2Add(weighted,b2MulSV(p.totalNormalImpulse,q));
            }
            if(total<=0)continue;
            const Support candidate{r->key,other,b2MulSV(1.f/total,weighted),n,total};
            if(single){
                if(total>best.impulse||(total==best.impulse&&r->key.id<best.key.id))best=candidate;
            }else notch.push_back(candidate);
        }
        if(B2_IS_NON_NULL(best.body)||notch.size()<2)return best;
        // Stable key order makes the resultant independent of contact list
        // order. Only opposing, upward, actually loaded static contacts count.
        std::sort(notch.begin(),notch.end(),[](const Support& a,const Support& b){
            return std::tie(a.key.id,a.normal.x,a.normal.y,a.point.x,a.point.y,a.impulse)<
                   std::tie(b.key.id,b.normal.x,b.normal.y,b.point.x,b.point.y,b.impulse);
        });
        b2Vec2 load{};bool left=false,right=false;Support anchor{};float strongest=0;
        for(const auto& s:notch){
            left|=s.normal.x>0;right|=s.normal.x<0;
            load=b2Add(load,b2MulSV(s.impulse,s.normal));
            const float up=s.impulse*s.normal.y;
            if(up>strongest){strongest=up;anchor=s;}
        }
        const float magnitude=b2Length(load);
        if(!left||!right||!std::isfinite(magnitude)||magnitude<=0||load.y/magnitude<.7f)return {};
        anchor.normal=b2MulSV(1.f/magnitude,load);
        anchor.impulse=magnitude;
        return anchor;
    }
    Intent* intentFor(Key k){auto it=std::find_if(intents.begin(),intents.end(),[&](const Intent& i){return i.pawn==k;});return it==intents.end()?nullptr:&*it;}
    // Ordinary walking step-up/down: native contact + ray admission,
    // a bounded whole-capsule path and real support before ordinary solve.
    // The correction is local to this native owner's microstep; no new
    // collision shape, solver, fake floor, jump command or external tick.
    // 40 cm remains the provisional knee height of the standing capsule.
    struct StepRay{b2BodyId pawn; b2Filter filter;float direction=0;float fraction=2.f;bool blocked=false;};
    bool stepRay(b2BodyId pawn,b2Filter filter,b2Vec2 start,b2Vec2 delta,float& height,float direction=0)const{
        StepRay q{pawn,filter,direction};
        b2World_CastRay(w,start,delta,b2QueryFilter{filter.categoryBits,filter.maskBits},
            [](b2ShapeId shape,b2Pos,b2Vec2 normal,float fraction,void* context)->float{
                auto& q=*static_cast<StepRay*>(context);
                const auto body=b2Shape_GetBody(shape);
                if(B2_ID_EQUALS(body,q.pawn)||b2Shape_IsSensor(shape))return 1.f;
                const auto f=b2Shape_GetFilter(shape);
                if(!(f.maskBits&q.filter.categoryBits)||!(q.filter.maskBits&f.categoryBits))return 1.f;
                const bool valid=b2Body_GetType(body)==b2_staticBody&&fraction>0.f&&
                    (q.direction==0?normal.y>=.7f:(normal.x*q.direction<-.2f&&normal.y>=-.05f));
                if(fraction<q.fraction-1.e-6f){q.fraction=fraction;q.blocked=!valid;}
                else if(std::abs(fraction-q.fraction)<=1.e-6f)q.blocked|=!valid;
                return 1.f;
            },&q);
        if(q.fraction>1.f||q.blocked)return false;
        height=start.y+delta.y*q.fraction;return true;
    }
    bool stepHeadClear(b2BodyId pawn,b2Filter filter,b2Vec2 head,float radius,b2Vec2 delta)const{
        struct Query{b2BodyId pawn;b2Filter filter;bool blocked=false;} q{pawn,filter};
        const b2Vec2 origin{};const auto proxy=b2MakeProxy(&origin,1,radius);
        b2World_CastShape(w,head,&proxy,delta,b2QueryFilter{filter.categoryBits,filter.maskBits},
            [](b2ShapeId shape,b2Pos,b2Vec2,float,void* context)->float{
                auto& q=*static_cast<Query*>(context);
                if(B2_ID_EQUALS(b2Shape_GetBody(shape),q.pawn)||b2Shape_IsSensor(shape))return 1.f;
                const auto f=b2Shape_GetFilter(shape);
                if(!(f.maskBits&q.filter.categoryBits)||!(q.filter.maskBits&f.categoryBits))return 1.f;
                q.blocked=true;return 0.f;
            },&q);
        return !q.blocked;
    }
    // Native capsule step query. Collect nearest solid hit independent of
    // broadphase enumeration; equally close non-walkable/dynamic hits veto
    // the landing. The skin is only a query tolerance, never a new shape.
    static constexpr float stepSkin=.003f;
    struct StepCastHit{float fraction=2.f; b2Vec2 normal{}; bool staticSurface=false;uint64_t id=0;};
    StepCastHit stepCapsuleCast(b2BodyId pawn,b2Filter filter,const b2ShapeProxy& proxy,
                              b2Vec2 origin,b2Vec2 delta)const{
        struct Q{b2BodyId pawn;b2Filter filter;b2Vec2 delta;StepCastHit hit;};
        Q q{pawn,filter,delta,{}};
        b2World_CastShape(w,origin,&proxy,delta,b2QueryFilter{filter.categoryBits,filter.maskBits},
            [](b2ShapeId shape,b2Pos,b2Vec2 normal,float fraction,void* context)->float{
                auto& q=*static_cast<Q*>(context);
                const auto body=b2Shape_GetBody(shape);
                if(B2_ID_EQUALS(body,q.pawn)||b2Shape_IsSensor(shape))return -1.f;
                const auto f=b2Shape_GetFilter(shape);
                if(!(f.maskBits&q.filter.categoryBits)||!(q.filter.maskBits&f.categoryBits))return -1.f;
                if(fraction>0.f&&b2Dot(normal,q.delta)>=0.f)return -1.f;
                const auto* r=static_cast<const Record*>(b2Shape_GetUserData(shape));
                const bool valid=r&&b2Body_GetType(body)==b2_staticBody&&normal.y>=.7f&&fraction>0.f;
                const uint64_t id=r?r->key.id:0;
                if(fraction<q.hit.fraction-1.e-6f)q.hit={fraction,normal,valid,id};
                else if(std::abs(fraction-q.hit.fraction)<=1.e-6f){
                    const bool allow=q.hit.staticSurface&&valid;
                    if(std::tie(normal.y,id)<std::tie(q.hit.normal.y,q.hit.id))q.hit={fraction,normal,allow,id};
                    else q.hit.staticSurface=allow;
                }
                return 1.f;
            },&q);
        return q.hit;
    }
    // Verify the exact unshrunk capsule at the candidate landing with the
    // same native contact manifolds (including one-sided chain ghosts).
    // Reject excessive penetration or a destination without real support.
    bool stepPoseClear(b2BodyId pawn,b2Filter filter,const b2Capsule& cap,b2Vec2 position,uint64_t supportId)const{
        struct Q{b2BodyId pawn;b2Filter filter;b2Transform pose;b2Capsule cap;uint64_t id;bool blocked=false,supported=false;};
        Q q{pawn,filter,{position,b2MakeRot(0)},cap,supportId};
        const b2AABB bounds{{-cap.radius-.01f,cap.center1.y-cap.radius-.01f},
                            {cap.radius+.01f,cap.center2.y+cap.radius+.01f}};
        b2World_OverlapAABB(w,position,bounds,b2QueryFilter{filter.categoryBits,filter.maskBits},
            [](b2ShapeId shape,void* context)->bool{
                auto& q=*static_cast<Q*>(context);
                const auto body=b2Shape_GetBody(shape);
                if(B2_ID_EQUALS(body,q.pawn)||b2Shape_IsSensor(shape))return true;
                const auto f=b2Shape_GetFilter(shape);
                if(!(f.maskBits&q.filter.categoryBits)||!(q.filter.maskBits&f.categoryBits))return true;
                const auto other=b2Body_GetTransform(body),rel=b2InvMulTransforms(other,q.pose);
                b2LocalManifold m{};bool inverted=false;
                switch(b2Shape_GetType(shape)){
                    case b2_circleShape:{const auto c=b2Shape_GetCircle(shape);m=b2CollideCapsuleAndCircle(&q.cap,&c,b2InvMulTransforms(q.pose,other));inverted=true;break;}
                    case b2_capsuleShape:{const auto c=b2Shape_GetCapsule(shape);m=b2CollideCapsules(&q.cap,&c,b2InvMulTransforms(q.pose,other));inverted=true;break;}
                    case b2_polygonShape:{const auto c=b2Shape_GetPolygon(shape);m=b2CollidePolygonAndCapsule(&c,&q.cap,rel);break;}
                    case b2_segmentShape:{const auto c=b2Shape_GetSegment(shape);m=b2CollideSegmentAndCapsule(&c,&q.cap,rel);break;}
                    case b2_chainSegmentShape:{const auto c=b2Shape_GetChainSegment(shape);b2SimplexCache cache{};m=b2CollideChainSegmentAndCapsule(&c,&q.cap,rel,&cache);break;}
                    default:q.blocked=true;return false;
                }
                const auto* r=static_cast<const Record*>(b2Shape_GetUserData(shape));
                const auto normal=inverted?b2Neg(b2RotateVector(q.pose.q,m.normal)):b2RotateVector(other.q,m.normal);
                for(int i=0;i<m.pointCount;++i){
                    const float gap=m.points[i].separation;
                    if(!std::isfinite(gap)||gap<-.005f){q.blocked=true;return false;}
                    if(r&&r->key.id==q.id&&b2Body_GetType(body)==b2_staticBody&&normal.y>=.7f&&gap<=.005f)q.supported=true;
                }
                return true;
            },&q);
        return !q.blocked&&q.supported;
    }
    // Descend onto a verified lower tread only from a real loaded upper
    // edge. A deep drop, a jump, an idle pawn, or a gap with no walkable
    // landing is not a step; the regular solver retains falling behavior.
    void assistStepDown(const Intent& intent,b2BodyId pawn,const Support& s)const{
        if(!intent.active||intent.jumpHeld||intent.jumpThisFrame||intent.jumpCm>0.f||
           std::abs(intent.relativeSpeedCm)<1.f||B2_IS_NULL(s.body)||b2Body_GetType(s.body)!=b2_staticBody)return;
        const float dir=intent.relativeSpeedCm>0?1.f:-1.f;
        if(s.normal.x*dir<.20f||s.normal.y<.7f)return;
        const auto v=b2Body_GetLinearVelocity(pawn);
        if(v.x*dir<.10f||v.y<-.8f||v.y>.15f)return;
        const auto* r=static_cast<Record*>(b2Body_GetUserData(pawn));
        if(!r||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape)return;
        const auto cap=b2Shape_GetCapsule(r->shape);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float stepLimit=std::min(.40f,half*.48f);
        const auto start=b2Body_GetPosition(pawn);
        const auto filter=b2Shape_GetFilter(r->shape);
        const b2Vec2 local[2]={cap.center1,cap.center2};
        const auto proxy=b2MakeProxy(local,2,cap.radius-stepSkin);
        for(float dx:{.04f,.08f,.12f,.16f,.20f}){
            const b2Vec2 acrossDelta{dir*dx,0};
            if(stepCapsuleCast(pawn,filter,proxy,start,acrossDelta).fraction<=1.f)continue;
            const auto across=b2Add(start,acrossDelta);
            const b2Vec2 down{0,-stepLimit-.015f};
            const auto hit=stepCapsuleCast(pawn,filter,proxy,across,down);
            if(!hit.staticSurface||hit.fraction>1.f)continue;
            auto landing=b2Add(across,b2MulSV(hit.fraction,down));
            landing.y+=stepSkin/hit.normal.y;
            const float dz=landing.y-start.y;
            if(dz>-.025f||dz<-stepLimit-.005f)continue;
            // Do not mistake a small downward capsule correction on the
            // same sloping edge for landing on a new lower surface.
            if(hit.normal.y<.9f)continue;
            if(!stepPoseClear(pawn,filter,cap,landing,hit.id))continue;
            b2Body_SetTransform(pawn,landing,b2Body_GetRotation(pawn));
            b2Body_SetLinearVelocity(pawn,{v.x,0.f});
            return;
        }
    }
    void assistStep(const Intent& intent,b2BodyId pawn)const{
        if(!intent.active||intent.jumpThisFrame||std::abs(intent.relativeSpeedCm)<1.f)return;
        auto* r=static_cast<Record*>(b2Body_GetUserData(pawn));
        if(!r||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape)return;
        const auto cap=b2Shape_GetCapsule(r->shape);
        const auto center=b2Body_GetWorldPoint(pawn,cap.center1);
        const float foot=center.y-cap.radius;
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float stepLimit=std::min(.40f,half*.48f);
        const float dir=intent.relativeSpeedCm>0?1.f:-1.f;
        const auto v=b2Body_GetLinearVelocity(pawn);
        // Plan the next foothold before the capsule strikes the riser;
        // waiting for horizontal speed to collapse produces a running
        // collision bounce and a false falling animation.
        if(v.x*dir<-.05f||v.y<-.25f||v.y>.25f)return;
        // Never initiate by pushing upward against an ordinary tall wall
        // or ceiling: require actual forward lower-body contact and a
        // walkable destination above the current foot.
        int n=b2Body_GetContactCapacity(pawn);std::vector<b2ContactData> contacts(n);
        if(n)contacts.resize(b2Body_GetContactData(pawn,contacts.data(),n));
        bool front=false;
        for(const auto& c:contacts){
            const bool a=B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdA),pawn);
            const auto other=b2Shape_GetBody(a?c.shapeIdB:c.shapeIdA);
            if(b2Body_GetType(other)!=b2_staticBody)continue;
            const auto normal=a?b2Neg(c.manifold.normal):c.manifold.normal;
            if(normal.x*dir>-.2f||normal.y<-.05f)continue;
            for(int i=0;i<c.manifold.pointCount;++i){
                const auto& pt=c.manifold.points[i];
                const auto q=b2OffsetPos(b2Body_GetWorldCenter(other),a?pt.anchorB:pt.anchorA);
                if(pt.separation<=.005f&&pt.totalNormalImpulse>0&&q.y>=foot-.02f&&q.y<=foot+stepLimit+.01f)
                    front=true;
            }
        }
        const auto filter=b2Shape_GetFilter(r->shape);
        // Continue a physical step when lifting releases the preceding
        // manifold, but the same short forward probe still sees a real riser.
        float riser=0;
        const float lookAhead=cap.radius+.025f+std::clamp(std::abs(v.x)/60.f,0.f,.05f);
        if(!front&&!stepRay(pawn,filter,{center.x,foot+.005f},{dir*lookAhead,0},riser,dir))return;
        // Probe the actual rounded lower-cap envelope, not just the
        // deepest cell directly below its centre. At a narrow irregular
        // notch the side of the foot can already be supported much higher.
        // Every candidate is a genuine walkable native surface.
        float base=-std::numeric_limits<float>::max();
        for(float offset:{0.f,-.85f,.85f}){
            const float dx=offset*cap.radius;
            const float bottom=foot+cap.radius-std::sqrt(std::max(0.f,cap.radius*cap.radius-dx*dx));
            float z=0;
            if(stepRay(pawn,filter,{center.x+dx,bottom+.025f},{0,-stepLimit-.06f},z)&&
               foot-z<=stepLimit+.005f&&z<=bottom+.025f)base=std::max(base,z);
        }
        if(!std::isfinite(base)||base<-1.e20f)return;
        // Look one short foot placement ahead, including closely spaced
        // successive risers within the leading capsule footprint. A
        // single centre ray can miss the upper lip of an asymmetric notch.
        float top=-std::numeric_limits<float>::max(),reach=0;
        for(float ahead:{.025f,.10f,.15f}){
            const float dx=cap.radius+ahead;
            float z=0;
            if(stepRay(pawn,filter,{center.x+dir*dx,base+stepLimit+.015f},{0,-stepLimit-.03f},z)&&
               z-base<=stepLimit+.002f&&z-foot>=.005f&&z-foot<=stepLimit+.005f&&z>top){top=z;reach=dx;}
        }
        if(!std::isfinite(top)||top<-1.e20f)return;
        const float rise=top-foot;
        // The entire intended lift needs actual head clearance. Do not
        // force the pawn into a ceiling or try to fit through a low opening.
        const auto head=b2Body_GetWorldPoint(pawn,cap.center2);
        if(!stepHeadClear(pawn,filter,head,cap.radius,{0,rise+.005f})||
           !stepHeadClear(pawn,filter,{head.x,head.y+rise},cap.radius,{dir*reach,0}))return;
        // Unlike the previous lift motor, commit a normal step-up only if
        // the complete native up/forward/down capsule sweep has a genuinely
        // walkable landing. No airborne impulse and no fabricated contact.
        // This is a bounded native contact correction within the same
        // simulation tick; the unchanged Box2D solver then resolves contact.
        if(intent.jumpHeld||intent.jumpCm>0.f||std::abs(v.y)>.25f||foot-base>.035f)return;
        const b2Vec2 local[2]={cap.center1,cap.center2};
        const auto proxy=b2MakeProxy(local,2,cap.radius-stepSkin);
        const auto start=b2Body_GetPosition(pawn);
        const float lift=rise+.015f;
        const b2Vec2 up{0,lift};
        if(stepCapsuleCast(pawn,filter,proxy,start,up).fraction<=1.f)return;
        const auto raised=b2Add(start,up);
        // Prefer the smallest displacement which achieves a real support
        // normal; do not jump directly to the centre of the target cell.
        for(float dx:{.04f,.08f,.12f,.16f,.20f}){
            const b2Vec2 horizontal{dir*dx,0};
            if(stepCapsuleCast(pawn,filter,proxy,raised,horizontal).fraction<=1.f)continue;
            const auto across=b2Add(raised,horizontal);
            const b2Vec2 down{0,-lift-.01f};
            const auto hit=stepCapsuleCast(pawn,filter,proxy,across,down);
            if(!hit.staticSurface||hit.fraction>1.f)continue;
            auto landing=b2Add(across,b2MulSV(hit.fraction,down));
            landing.y+=stepSkin/hit.normal.y;
            const float dz=landing.y-start.y;
            if(dz<.005f||dz>stepLimit+.005f)continue;
            if(!stepPoseClear(pawn,filter,cap,landing,hit.id))continue;
            b2Body_SetTransform(pawn,landing,b2Body_GetRotation(pawn));
            b2Body_SetLinearVelocity(pawn,{v.x,0.f});
            return;
        }
    }
    #include "ContinuousWalk32.inl"
    DriveSample traction(Intent& intent,float h){
        DriveSample t{};t.pawn=intent.pawn;auto* r=find(intent.pawn);if(!r||B2_IS_NULL(r->body))return t;
        auto pawn=r->body;float mass=b2Body_GetMass(pawn);if(mass<=0)return t;
        auto s=intent.jumpThisFrame?Support{}:support(pawn);auto vel=b2Body_GetLinearVelocity(pawn);
        if(continuousSteps&&continuousTraction(intent,pawn,s,h,t))return t;
        b2Vec2 tangent{1,0},point=b2Body_GetWorldCenter(pawn),otherV{};float inv=1/mass;
        if(B2_IS_NON_NULL(s.body)){
            t.support=s.key;t.supportLoad=std::min(s.impulse/h,2.f*mass*9.81f);
            t.budget=std::min(intent.groundForce,intent.mu*t.supportLoad);
            tangent={s.normal.y,-s.normal.x};point=s.point;otherV=b2Body_GetWorldPointVelocity(s.body,point);
            if(b2Body_GetType(s.body)==b2_dynamicBody){
                float m=b2Body_GetMass(s.body),I=b2Body_GetRotationalInertia(s.body);
                float lever=cross(b2Sub(point,b2Body_GetWorldCenter(s.body)),tangent);
                inv+=1/m;if(I>0)inv+=lever*lever/I;
            }
        }else t.budget=intent.active?intent.airForce:0;
        t.relativeBefore=dot(b2Sub(vel,otherV),tangent);
        const float requested=continuousSteps?continuousTerrainSpeed(intent,pawn):intent.relativeSpeedCm*.01f;
        float j=std::clamp((requested-t.relativeBefore)/inv,-t.budget*h,t.budget*h);
        auto impulse=b2MulSV(j,tangent);
        if(j!=0){
            b2Body_ApplyLinearImpulse(pawn,impulse,point,true);
            if(B2_IS_NON_NULL(s.body)&&b2Body_GetType(s.body)==b2_dynamicBody)b2Body_ApplyLinearImpulse(s.body,b2Neg(impulse),point,true);
        }
        if(!continuousSteps){
            const auto beforeStep=b2Body_GetPosition(pawn);
            assistStep(intent,pawn);
            if(b2LengthSquared(b2Sub(b2Body_GetPosition(pawn),beforeStep))<1.e-10f)
                assistStepDown(intent,pawn,s);
            t.stepCorrection=cm(b2Sub(b2Body_GetPosition(pawn),beforeStep));
        }
        t.impulse=j;t.relativeAfter=dot(b2Sub(b2Body_GetLinearVelocity(pawn),B2_IS_NON_NULL(s.body)?b2Body_GetWorldPointVelocity(s.body,point):b2Vec2_zero),tangent);
        return t;
    }
    bool validTraversal(const Command& c,uint64_t next)const{
        namespace T=pwg::traversal;
        const auto& d=c.traversal.command;
        if(c.action){
            AcceptedTraversalFrame f{*c.action,{}};
            if(d.mode!=T::DriveMode::None){
                if(d.tick!=next)return false;
                f.drive=c.traversal;f.drive->command.tick=c.domainTick;
            }
            if(!validAcceptedTraversal(f,c.key,c.domainTick))return false;
            const auto* previous=intentForConst(c.key);
            if(!previous)return false;
            if(!previous->action&&c.action->ticket.active&&(c.action->definition.asset==25||c.action->definition.asset==26||T::nativeExplicitSuccessorAsset(c.action->definition.asset)))return false;
            if(previous->action&&!continuesTraversal(*previous->action,*c.action))return false;
            if((!previous->action||!previous->action->ticket.active)&&c.action->ticket.active&&
               c.action->ticket.plan.startTick!=c.domainTick)return false;
            if(!f.drive)return c.traversal.support==Key{}&&intentForConst(c.key);
        }else if(c.domainTick)return false;
        const auto* pawn=find(c.key);
        if(!pawn||!intentForConst(c.key)||!b2Body_IsValid(pawn->body)||
           b2Shape_GetType(pawn->shape)!=b2_capsuleShape||
           d.scope.domainEpoch!=epoch||d.tick!=next||!d.scope.valid()||!d.action||
           !d.receipt||!d.profile||!d.limits.valid()||!d.relativeVelocity.finite()||
           !d.gripOffset.finite()||!finite(c.traversal.localAnchor)||
           d.limits.maxSpeedCmS>10000||d.limits.maxForceKgCmS2>1.e8||
           d.limits.maxGripErrorCm>2000||d.limits.gripGainPerS>1000||
           std::hypot(d.gripOffset.x,d.gripOffset.z)>2000||
           std::hypot(d.relativeVelocity.x,d.relativeVelocity.z)>10000||
           std::hypot(c.traversal.localAnchor.x,c.traversal.localAnchor.z)>100000||
           unsigned(d.mode)>unsigned(T::DriveMode::Grip))return false;
        if(d.mode==T::DriveMode::None||d.mode==T::DriveMode::Free)
            return c.traversal.support==Key{};
        const auto* support=find(c.traversal.support);
        return support&&support!=pawn&&b2Body_IsValid(support->body)&&
            d.support.valid()&&d.anchor.valid();
    }
    const Intent* intentForConst(Key k)const{
        auto it=std::find_if(intents.begin(),intents.end(),[&](const Intent& i){return i.pawn==k;});
        return it==intents.end()?nullptr:&*it;
    }
    // Scoped to the typed native Front actions. Legacy/static terrain motor
    // and generic D5 fixture commands retain their existing path.
    static bool nativeFront(const Intent& i){
        if(!i.action||!i.action->ticket.active||!i.traversal||i.traversalGripLost)return false;
        const auto source=i.action->ticket.plan.targets[0].source;
        return source==tr::Source::Body||source==tr::Source::POI;
    }
    struct NativeMotionShape {Key key; b2BodyId body; b2ShapeType shape; tr::Vec2 half; Pose before; bool dynamic=false;};
    static Pose nativeMotionPose(b2BodyId body){
        const auto p=b2Body_GetPosition(body),v=b2Body_GetLinearVelocity(body);const auto q=b2Body_GetRotation(body);
        return {cm(p),cm(v),std::atan2(q.s,q.c),b2Body_GetAngularVelocity(body)};
    }
    // The pinned Box2D 178495ba solver integrates positions exactly once
    // when subStepCount=1, then CCD only truncates that linear center/nlerp
    // rotation sweep (solver.c IntegratePositionsTask/SolveContinuous).
    // Restrict certification to centered one-shape native bodies and the
    // existing refresh=4 clock. Do not infer a future bound from velocity.
    std::optional<std::vector<NativeMotionShape>> nativeMotionStart()const{
        if(refresh!=4)return {};
        const auto counts=b2World_GetCounters(w);
        if(counts.jointCount||counts.bodyCount!=int(records.size())||counts.shapeCount!=int(records.size()))return {};
        std::vector<NativeMotionShape> out;out.reserve(std::min(records.size(),size_t(64)));
        // Each record is already being visited: check its actual native
        // userdata directly instead of doing a second linear key lookup.
        for(const auto& r:records){
            if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape)||
               b2Body_GetUserData(r.body)!=&r||b2Shape_GetUserData(r.shape)!=&r||
               b2Body_GetShapeCount(r.body)!=1||b2Shape_GetFilter(r.shape).maskBits==0)return {};
            const auto shape=b2Shape_GetType(r.shape);const auto type=b2Body_GetType(r.body);
            if(shape==b2_chainSegmentShape||shape==b2_segmentShape){if(type!=b2_staticBody)return {};continue;}
            if((type!=b2_dynamicBody&&type!=b2_staticBody&&type!=b2_kinematicBody)||b2Body_IsBullet(r.body)||out.size()>=64)return {};
            const auto center=b2Body_GetLocalCenter(r.body);
            if(std::hypot(center.x,center.y)>1.e-6)return {};
            tr::Vec2 half;
            if(shape==b2_capsuleShape){
                const auto c=b2Shape_GetCapsule(r.shape);
                if(!b2Body_GetMotionLocks(r.body).angularZ||c.center1.x!=0||c.center2.x!=0||c.center1.y!=-c.center2.y)return {};
                half={double(c.radius)*100.,double(c.radius+std::abs(c.center1.y))*100.};
            }else if(shape==b2_circleShape){
                const auto c=b2Shape_GetCircle(r.shape);if(c.center.x!=0||c.center.y!=0)return {};
                half={double(c.radius)*100.,double(c.radius)*100.};
            }else if(shape==b2_polygonShape){
                const auto p=b2Shape_GetPolygon(r.shape);
                if(p.count!=4||p.radius!=0)return {};
                const double hx=std::abs(p.vertices[0].x),hz=std::abs(p.vertices[0].y);
                unsigned corners=0;
                for(int n=0;n<4;++n){const auto v=p.vertices[n];
                    if(std::abs(v.x)!=hx||std::abs(v.y)!=hz)return {};
                    const unsigned bit=1u<<((v.x>0?1u:0u)|(v.y>0?2u:0u));
                    if(corners&bit)return {};corners|=bit;
                }
                half={hx*100.,hz*100.};
            }else return {};
            if(!half.finite()||half.x<=0||half.z<=0)return {};
            out.push_back({r.key,r.body,shape,half,nativeMotionPose(r.body),type!=b2_staticBody});
        }
        return out;
    }
    // Validate the actual shape-local endpoint before the first impulse.
    // A plausible support Key alone does not authorize an arbitrary local
    // point, e.g. the opposite corner or center of the same rectangle.
    // Body uses exact native endpoints. POI additionally requires a local
    // capability minted by the independently validated native owner step.
    bool nativeFrontBinding(const Intent& in,const std::vector<NativeMotionShape>& shapes)const{
        const auto& n=*in.traversal;const auto& d=n.command;
        const auto support=std::find_if(shapes.begin(),shapes.end(),[&](const auto& x){return x.key==n.support;});
        if(support==shapes.end()||support->shape!=b2_polygonShape||!in.action)return false;
        if(d.support.source==tr::Source::Body){
            if(n.poi||d.support.owner!=n.support.id||d.support.generation!=n.support.epoch||d.support.feature!=1||
               (d.support.parameter!=0.&&d.support.parameter!=1.))return false;
            const double x=d.support.parameter==1.?support->half.x:-support->half.x;
            if(std::abs(x-n.localAnchor.x)>.001)return false;
        }else if(d.support.source==tr::Source::POI){
            const auto& a=*in.action;const int side=a.definition.id%2?1:-1;
            if(!n.poi||(a.definition.asset!=1&&a.definition.asset!=2)||d.support.parameter!=0.||
               !n.poi->matches(d,n.support,n.localAnchor,a.ticket.lastTick)||
               !n.poi->shape(support->half.x,support->half.z)||
               std::abs(n.localAnchor.x)>support->half.x+.001||side*n.localAnchor.x<=0.)return false;
        }else return false;
        if(std::abs(support->half.z-n.localAnchor.z)>.001)return false;
        const auto point=b2Body_GetWorldPoint(support->body,meters(n.localAnchor));
        const auto velocity=b2Body_GetWorldPointVelocity(support->body,point);
        const auto a=cm(point),v=cm(velocity);const auto q=b2Body_GetRotation(support->body);
        // Compare historical immutable command evidence only at the first
        // actual microstep. Subsequent impulses recompute from native pose.
        return std::hypot(d.anchor.x-a.x,d.anchor.z-a.z)<=.01&&
            std::hypot(d.anchor.vx-v.x,d.anchor.vz-v.z)<=.02&&
            std::hypot(d.anchor.nx+q.s,d.anchor.nz-q.c)<=1.e-4&&q.c>0;
    }
    // For one actual microstep each centered body's path is a segment;
    // CCD may truncate at different fractions. The relative chord error
    // is bounded by the shorter translation length (arbitrary relative
    // timing), plus conversion margin. Actual rotation has one clamped
    // shortest-arc integration and optional nlerp truncation. No endpoint
    // velocity extrapolation or future-motion claim is made.
    bool nativeMotionClear(const Intent& in,const std::vector<NativeMotionShape>& shapes,
                           std::optional<tr::Vec2> intended={})const{
        const auto pawn=std::find_if(shapes.begin(),shapes.end(),[&](const auto& x){return x.key==in.pawn;});
        if(pawn==shapes.end()||pawn->shape!=b2_capsuleShape||!pawn->dynamic||!in.traversal)return false;
        const auto& d=in.traversal->command;
        const tr::CapsuleProfile cap{d.profile,pawn->half.x,pawn->half.z,.01};
        if(!cap.valid()||pawn->before.angle!=0||pawn->before.omega!=0)return false;
        const tr::Vec2 a{pawn->before.p.x,pawn->before.p.z};
        const auto after=intended?pawn->before:nativeMotionPose(pawn->body);
        const tr::Vec2 b=intended?*intended:tr::Vec2{after.p.x,after.p.z};
        if(after.angle!=0||after.omega!=0)return false;
        bool support=false;
        for(const auto& o:shapes)if(o.key!=in.pawn){
            if(o.key==in.traversal->support){
                support=true;
                if(o.shape!=b2_polygonShape||(d.support.source==tr::Source::Body&&
                    (d.support.owner!=o.key.id||d.support.generation!=o.key.epoch)))return false;
            }
            const auto now=intended?o.before:nativeMotionPose(o.body);
            const tr::Vec2 x{o.before.p.x,o.before.p.z},y{now.p.x,now.p.z};
            const double chord=.02+(intended?0.:std::min(std::hypot(b.x-a.x,b.z-a.z),std::hypot(y.x-x.x,y.z-x.z)));
            const double turn=std::abs(std::remainder(double(now.angle)-o.before.angle,6.283185307179586));
            if(!std::isfinite(turn)||turn>1.5707963267948966||
               (!o.dynamic&&(x.x!=y.x||x.z!=y.z||turn!=0)))return false;
            tr::Availability result=tr::Availability::Invalid;
            if(o.shape==b2_capsuleShape){
                if(o.before.angle!=0||now.angle!=0||o.before.omega!=0||now.omega!=0)return false;
                result=tr::sweepMovingCapsule(cap,a,b,x,y,o.half,chord);
            }else if(o.shape==b2_polygonShape)result=tr::sweepMovingBox(cap,a,b,x,y,o.half,o.before.angle,turn+.00001,chord);
            else if(o.shape==b2_circleShape)result=tr::sweepMovingDisk(cap,a,b,x,y,o.half.x,chord);
            if(result!=tr::Availability::Valid)return false;
        }
        return support;
    }
    static void loseNativeGrip(Intent& i){
        i.traversalGripLost=true;
        if(i.action){i.action->ticket.active=false;i.action->ticket.held=0;
            i.action->clip.phase=tr::ClipPhase::Finished;i.action->suspended=false;}
    }
    // Pre-impulse check of the intended relative motor path against the
    // complete current native inventory; actual historical relative sweep
    // is performed after the real step before any further impulse.
    bool nativeIntendedClear(const Intent& in,const std::vector<NativeMotionShape>& shapes,double dt)const{
        const auto& n=*in.traversal;const auto& d=n.command;
        const auto body=nativeBody(n.support);if(!b2Body_IsValid(body))return false;
        const auto point=cm(b2Body_GetWorldPoint(body,meters(n.localAnchor)));
        const auto p=pose(in.pawn).p;const tr::Vec2 center{p.x,p.z};
        auto target=d.relativeVelocity;
        if(d.mode==tr::DriveMode::Grip){
            const auto q=b2Body_GetRotation(body);
            auto top=d.anchor;top.nx=-q.s;top.nz=q.c;
            if(top.nz<=0.)return false;
            const auto relative=tr::nativeRelativeOffset(top,d.gripOffset);
            target=target+(tr::Vec2{point.x,point.z}+relative-center)*d.limits.gripGainPerS;
        }
        const double speed=std::hypot(target.x,target.z);if(!std::isfinite(speed))return false;
        if(speed>d.limits.maxSpeedCmS)target=target*(d.limits.maxSpeedCmS/speed);
        // Compare an intended support-relative segment in the frozen frame;
        // the actual support carry is accounted for by native reaction and
        // the subsequent relative sweep, never added twice.
        return nativeMotionClear(in,shapes,center+target*dt);
    }
    DriveSample traversalTraction(Intent& i,float dt){
        namespace T=pwg::traversal;
        const auto& n=*i.traversal;auto d=n.command;
        DriveSample sample{};sample.pawn=i.pawn;sample.support=n.support;
        // GripLost owns the remainder of this tick: no reacquire, traction or jump.
        if(i.traversalGripLost){sample.gripLost=true;return sample;}
        const auto pawn=nativeBody(i.pawn);
        const float mass=b2Body_GetMass(pawn);
        T::DriveBodyState state;
        state.scope=d.scope;state.tick=d.tick;state.receipt=d.receipt;state.profile=d.profile;
        const auto center=cm(b2Body_GetWorldCenter(pawn));
        const auto velocity=cm(b2Body_GetLinearVelocity(pawn));
        state.capsuleCenter={center.x,center.z};state.relativePointVelocity={velocity.x,velocity.z};
        state.inverseMassXX=state.inverseMassZZ=1.0/mass;
        state.dtSeconds=dt;
        // Each of the fixed microsteps receives F*dt. Their sum is exactly
        // the domain tick budget; no additional locomotion traction is run.
        state.remainingImpulseKgCmS=d.limits.maxForceKgCmS2*dt;
        b2BodyId support=b2_nullBodyId;b2Vec2 point{};
        if(d.mode==T::DriveMode::Supported||d.mode==T::DriveMode::Grip){
            support=nativeBody(n.support);
            point=b2Body_GetWorldPoint(support,meters(n.localAnchor));
            const auto anchor=cm(point),v=cm(b2Body_GetWorldPointVelocity(support,point));
            d.anchor.x=anchor.x;d.anchor.z=anchor.z;d.anchor.vx=v.x;d.anchor.vz=v.z;
            if(nativeFront(i)){
                const auto q=b2Body_GetRotation(support);
                d.anchor.nx=-q.s;d.anchor.nz=q.c;
                // Same current body-frame offset as pre-impulse clearance.
                // The immutable accepted command and wire definition are unchanged.
                d.gripOffset=T::nativeRelativeOffset(d.anchor,d.gripOffset);
            }
            state.relativePointVelocity.x-=v.x;state.relativePointVelocity.z-=v.z;
            if(b2Body_GetType(support)==b2_dynamicBody){
                const double inv=1.0/b2Body_GetMass(support);
                state.inverseMassXX+=inv;state.inverseMassZZ+=inv;
                const auto r=cm(b2Sub(point,b2Body_GetWorldCenter(support)));
                const double inertia=b2Body_GetRotationalInertia(support)*10000.0;
                if(inertia>0&&!b2Body_GetMotionLocks(support).angularZ){
                    state.inverseMassXX+=r.z*r.z/inertia;
                    state.inverseMassXZ-=r.x*r.z/inertia;
                    state.inverseMassZZ+=r.x*r.x/inertia;
                }
            }
        }
        const auto result=T::solveDrive(d,state);
        if(result.status==T::DriveStatus::GripLost){
            i.traversalGripLost=true;sample.gripLost=true;
            if(i.action){
                i.action->ticket.active=false;i.action->ticket.held=0;
                i.action->clip.phase=T::ClipPhase::Finished;i.action->suspended=false;
            }
            return sample;
        }
        if(result.status!=T::DriveStatus::Ready){poisoned=true;throw std::runtime_error("invalid traversal drive state");}
        const b2Vec2 impulse{float(result.impulse.x*.01),float(result.impulse.z*.01)};
        b2Body_ApplyLinearImpulseToCenter(pawn,impulse,true);
        if(B2_IS_NON_NULL(support)&&b2Body_GetType(support)==b2_dynamicBody)
            b2Body_ApplyLinearImpulse(support,b2Neg(impulse),point,true);
        sample.impulse=float(result.spentImpulseKgCmS*.01);
        sample.budget=float(d.limits.maxForceKgCmS2*.01);
        return sample;
    }
    void jump(Intent& i){
        if(i.jumpCm<=0||i.jumpHeld)return;
        auto b=nativeBody(i.pawn);auto s=support(b);if(B2_IS_NULL(s.body))return;
        const float mass=b2Body_GetMass(b);if(mass<=0)return;
        auto v=b2Body_GetLinearVelocity(b);auto u=b2Body_GetWorldPointVelocity(s.body,s.point);
        // Vertical intent is a bounded relative impulse, not a velocity override.
        float inv=1/mass;
        if(b2Body_GetType(s.body)==b2_dynamicBody){
            auto d=b2Sub(s.point,b2Body_GetWorldCenter(s.body));float I=b2Body_GetRotationalInertia(s.body);
            inv+=1/b2Body_GetMass(s.body);if(I>0)inv+=d.x*d.x/I;
        }
        float j=std::clamp((i.jumpCm*.01f-(v.y-u.y))/inv,0.f,mass*7.f);
        if(j>0){b2Body_ApplyLinearImpulse(b,{0,j},s.point,true);if(b2Body_GetType(s.body)==b2_dynamicBody)b2Body_ApplyLinearImpulse(s.body,{0,-j},s.point,true);i.jumpThisFrame=true;}
    }
public:
    enum class RecordProfile {Existing, GuidedBasinStandalone};
    explicit World(uint64_t e,int r=4,size_t cap=16*1024*1024,size_t frames=121,bool experimentalContinuousSteps=false,
                   RecordProfile profile=RecordProfile::Existing):
        epoch(e),refresh(r),continuousSteps(experimentalContinuousSteps),
        recordCapacity_(profile==RecordProfile::GuidedBasinStandalone?2560:maxRecords),limit(cap),maxFrames(frames){
        if(!e||(r!=1&&r!=2&&r!=4)||!cap||!frames||frames>240)throw std::invalid_argument("world config");
        auto d=b2DefaultWorldDef();d.gravity={0,-9.81f};d.workerCount=1;w=b2CreateWorld(&d);
        records.reserve(recordCapacity_);pending.reserve(maxPending);
    }
    ~World(){if(B2_IS_NON_NULL(w))b2DestroyWorld(w);}
    World(const World&)=delete;World& operator=(const World&)=delete;
    bool healthy()const{return !poisoned;}
    uint64_t tick()const{return frame;}
    uint64_t rev()const{return revision;}
    uint64_t highWater()const noexcept{return high;}
    uint64_t stateHash()const{if(poisoned)throw std::runtime_error("poisoned");return b2World_GetStateHash(w);}
    // Keep legacy/native hash and the experimental plan hash separate;
    // a native snapshot alone cannot attest an in-progress gait plan.
    uint64_t continuousPlanHash()const{
        if(poisoned)throw std::runtime_error("poisoned");
        uint64_t hash=14695981039346656037ull;
        auto mix=[&](uint64_t x){for(int i=0;i<8;++i){hash^=(x>>(i*8))&255;hash*=1099511628211ull;}};
        mix(continuousSteps);
        for(const auto& in:intents){
            const auto& p=in.step;mix(in.pawn.epoch);mix(in.pawn.id);mix(p.phase);
            if(!p.phase)continue;
            mix(p.lower.epoch);mix(p.lower.id);mix(p.upper.epoch);mix(p.upper.id);mix(p.geometry);
            mix(p.kind);mix(p.curvePower);mix(p.stance);mix(p.ticks);
            for(float x:{p.start,p.edge,p.base,p.rise,p.dir,p.lowerX,p.upperX,p.speedLimit,p.half,p.lowerHeight}){
                uint32_t bits=0;std::memcpy(&bits,&x,sizeof(bits));mix(bits);
            }
        }
        return hash;
    }
    bool valid(Key k)const{return !poisoned&&find(k)!=nullptr;}
    size_t historyBytes()const{return bytes;}
    size_t historyCount()const{return history.size();}
    size_t nativeBytes()const{return b2World_GetCounters(w).byteCount;}
    b2BodyId nativeBody(Key k)const{auto* r=find(k);return r?r->body:b2_nullBodyId;}
    b2JointId nativeJoint(Key k)const{auto* r=find(k);return r?r->joint:b2_nullJointId;}
    bool bindingValid(Key k)const{auto* r=find(k);if(!r)return false;return B2_IS_NON_NULL(r->body)?b2Body_GetUserData(r->body)==r&&b2Shape_GetUserData(r->shape)==r:b2Joint_GetUserData(r->joint)==r;}
    Pose pose(Key k)const{auto b=nativeBody(k);if(poisoned||!b2Body_IsValid(b))throw std::runtime_error("invalid pose key");
        auto p=b2Body_GetPosition(b),v=b2Body_GetLinearVelocity(b);auto q=b2Body_GetRotation(b);
        return {cm(p),cm(v),std::atan2(q.s,q.c),b2Body_GetAngularVelocity(b)};
    }
private:
    bool createBox(Key k,XZ p,XZ half,float mass,bool lock=true,float friction=0,bool noContacts=false){
        if(poisoned||!newKey(k)||!validGeom(p,half,mass)||half.x<1||half.z<1||!std::isfinite(friction)||friction<0)return false;
        auto d=b2DefaultBodyDef();d.type=mass>0?b2_dynamicBody:b2_staticBody;d.position=meters(p);d.motionLocks.angularZ=lock;d.enableContactRecycling=false;d.enableSleep=false;
        auto b=b2CreateBody(w,&d);auto h=meters(half);auto s=b2DefaultShapeDef();s.density=mass/(4*h.x*h.y);s.material.friction=friction;s.enableContactEvents=true;if(noContacts)s.filter.maskBits=0;
        auto g=b2MakeBox(h.x,h.y);auto sh=b2CreatePolygonShape(b,&s,&g);add({k,b,sh});return true;
    }
public:
    bool box(Key k,XZ p,XZ half,float mass,bool lock=true,float friction=0,bool noContacts=false){return frame==0&&createBox(k,p,half,mass,lock,friction,noContacts);}
    bool movingPlatform(Key k,XZ p,XZ v){
        if(poisoned||frame!=0||ridePlatform.id||!newKey(k)||!ride32::poseValid(p,v))return false;
        auto d=b2DefaultBodyDef();d.type=b2_kinematicBody;d.position=meters(p);d.linearVelocity=meters(v);
        d.motionLocks.angularZ=true;d.enableContactRecycling=false;d.enableSleep=false;
        auto b=b2CreateBody(w,&d);if(!b2Body_IsValid(b))return false;
        const auto h=meters(ride32::half);auto s=b2DefaultShapeDef();s.density=0;s.material.friction=.25f;s.enableContactEvents=true;
        const auto g=b2MakeBox(h.x,h.y);auto sh=b2CreatePolygonShape(b,&s,&g);
        if(!b2Shape_IsValid(sh)){b2DestroyBody(b);return false;}
        add({k,b,sh});ridePlatform=k;return true;
    }
    std::vector<Event> pendingEvents()const{auto out=pending;std::sort(out.begin(),out.end());return out;}
    bool capsule(Key k,XZ p,float radiusCm,float halfHeightCm,float mass){return frame==0&&createCapsule(k,p,radiusCm,halfHeightCm,mass);}
private:
    bool createCapsule(Key k,XZ p,float radiusCm,float halfHeightCm,float mass){
        if(poisoned||!newKey(k)||!finite(p)||!std::isfinite(radiusCm)||!std::isfinite(halfHeightCm)||!std::isfinite(mass)||radiusCm<1||halfHeightCm-radiusCm<1||mass<=0)return false;
        auto d=b2DefaultBodyDef();d.type=b2_dynamicBody;d.position=meters(p);d.motionLocks.angularZ=true;d.enableSleep=false;d.enableContactRecycling=false;
        auto b=b2CreateBody(w,&d);float r=radiusCm*.01f,h=(halfHeightCm-radiusCm)*.01f;
        b2Capsule c{{0,-h},{0,h},r};auto s=b2DefaultShapeDef();s.density=mass/(4*r*h+3.14159265358979323846f*r*r);s.material.friction=0;s.enableContactEvents=true;
        auto sh=b2CreateCapsuleShape(b,&s,&c);add({k,b,sh});return true;
    }
private:
    bool createCircle(Key k,XZ p,float radiusCm,float mass,float gravity=1,XZ velocity={}){
        if(poisoned||!newKey(k)||!finite(p)||!std::isfinite(radiusCm)||radiusCm<1||!std::isfinite(mass)||mass<=0||!std::isfinite(gravity)||!finite(velocity))return false;
        auto d=b2DefaultBodyDef();d.type=b2_dynamicBody;d.position=meters(p);d.linearVelocity=meters(velocity);d.gravityScale=gravity;d.enableSleep=false;d.enableContactRecycling=false;
        auto b=b2CreateBody(w,&d);float r=radiusCm*.01f;b2Circle c{{0,0},r};auto s=b2DefaultShapeDef();s.density=mass/(3.14159265358979323846f*r*r);s.material.friction=0;s.enableContactEvents=true;
        auto sh=b2CreateCircleShape(b,&s,&c);add({k,b,sh});return true;
    }
public:
    bool circle(Key k,XZ p,float radiusCm,float mass,float gravity=1){return frame==0&&createCircle(k,p,radiusCm,mass,gravity);}
    bool segment(Key k,XZ a,XZ b,float friction=.7f){
        if(poisoned||frame!=0||!newKey(k)||!finite(a)||!finite(b)||b2Length(b2Sub(meters(a),meters(b)))<.01f)return false;
        auto d=b2DefaultBodyDef();auto id=b2CreateBody(w,&d);auto s=b2DefaultShapeDef();s.material.friction=friction;s.enableContactEvents=true;
        b2Segment shape{meters(a),meters(b)};auto sh=b2CreateSegmentShape(id,&s,&shape);add({k,id,sh});return true;
    }
    // Cold authority reconstruction only; the live terrain owner stages its
    // own boundary. Coordinates in application cm; native ghosts preserved.
    bool chainSegment(Key k,XZ before,XZ a,XZ b,XZ after,float friction=.7f){
        if(poisoned||frame!=0||!newKey(k)||!finite(before)||!finite(a)||!finite(b)||!finite(after)||
           !std::isfinite(friction)||friction<0||friction>2||
           b2Length(b2Sub(meters(a),meters(b)))<=.006f||
           b2Length(b2Sub(meters(before),meters(a)))<=.006f||
           b2Length(b2Sub(meters(after),meters(b)))<=.006f)return false;
        auto d=b2DefaultBodyDef();auto id=b2CreateBody(w,&d);
        if(!b2Body_IsValid(id))return false;
        auto s=b2DefaultShapeDef();s.material.friction=friction;s.enableContactEvents=true;
        b2ChainSegment g{meters(before),{meters(a),meters(b)},meters(after),-1};
        auto sh=b2CreateChainSegmentShape(id,&s,&g);
        if(!b2Shape_IsValid(sh)){b2DestroyBody(id);return false;}
        add({k,id,sh});return true;
    }
    bool initialMotion(Key k,XZ v,float angle=0,float omega=0,bool exactReceiptRotation=false){
        auto b=nativeBody(k);if(poisoned||frame!=0||!b2Body_IsValid(b)||!finite(v)||!std::isfinite(angle)||!std::isfinite(omega))return false;
        // NP10 receipt carries atan2 of the actual native rotation. The
        // pinned b2MakeRot polynomial is not its inverse (e.g. -0.08 rad
        // restores as -0.0811058), invalidating the exact local anchor.
        // Reconstruct that admitted unit rotation, not an approximate
        // angle. Legacy callers keep the original initialization path.
        const auto rotation=exactReceiptRotation?b2Rot{std::cos(angle),std::sin(angle)}:b2MakeRot(angle);
        b2Body_SetTransform(b,b2Body_GetPosition(b),rotation);b2Body_SetLinearVelocity(b,meters(v));b2Body_SetAngularVelocity(b,omega);return true;
    }
    PairContact pair(Key a,Key b)const{
        PairContact r;auto ba=nativeBody(a),bb=nativeBody(b);if(!b2Body_IsValid(ba)||!b2Body_IsValid(bb))return r;
        int n=b2Body_GetContactCapacity(ba);std::vector<b2ContactData> data(n);if(n)data.resize(b2Body_GetContactData(ba,data.data(),n));
        for(auto& c:data){auto A=b2Shape_GetBody(c.shapeIdA),B=b2Shape_GetBody(c.shapeIdB);if(!B2_ID_EQUALS(A,bb)&&!B2_ID_EQUALS(B,bb))continue;
            for(int i=0;i<c.manifold.pointCount;++i){auto& p=c.manifold.points[i];r.minSepCm=std::min(r.minSepCm,100*p.separation);r.impulse+=p.totalNormalImpulse;++r.points;}}
        return r;
    }
    float freshPair(Key a,Key b)const{
        auto ba=nativeBody(a),bb=nativeBody(b);if(!b2Body_IsValid(ba)||!b2Body_IsValid(bb))return 0;
        b2ShapeId sa,sb;if(b2Body_GetShapes(ba,&sa,1)!=1||b2Body_GetShapes(bb,&sb,1)!=1)return 0;
        auto ta=b2Shape_GetType(sa),tb=b2Shape_GetType(sb);auto xa=b2Body_GetTransform(ba),xb=b2Body_GetTransform(bb);b2LocalManifold m{};
        if(ta==b2_capsuleShape&&tb==b2_polygonShape){auto c=b2Shape_GetCapsule(sa);auto p=b2Shape_GetPolygon(sb);m=b2CollidePolygonAndCapsule(&p,&c,b2InvMulTransforms(xb,xa));}
        else if(ta==b2_capsuleShape&&tb==b2_circleShape){auto c=b2Shape_GetCapsule(sa);auto p=b2Shape_GetCircle(sb);m=b2CollideCapsuleAndCircle(&c,&p,b2InvMulTransforms(xa,xb));}
        else if(ta==b2_polygonShape&&tb==b2_polygonShape){auto c=b2Shape_GetPolygon(sa),p=b2Shape_GetPolygon(sb);m=b2CollidePolygons(&c,&p,b2InvMulTransforms(xa,xb));}
        else if(ta==b2_capsuleShape&&tb==b2_capsuleShape){auto c=b2Shape_GetCapsule(sa),p=b2Shape_GetCapsule(sb);m=b2CollideCapsules(&c,&p,b2InvMulTransforms(xa,xb));}
        else if(tb==b2_segmentShape&&ta==b2_capsuleShape){auto c=b2Shape_GetCapsule(sa);auto p=b2Shape_GetSegment(sb);m=b2CollideSegmentAndCapsule(&p,&c,b2InvMulTransforms(xb,xa));}
        else if(tb==b2_segmentShape&&ta==b2_polygonShape){auto c=b2Shape_GetPolygon(sa);auto p=b2Shape_GetSegment(sb);m=b2CollideSegmentAndPolygon(&p,&c,b2InvMulTransforms(xb,xa));}
        else if(tb==b2_segmentShape&&ta==b2_circleShape){auto c=b2Shape_GetCircle(sa);auto p=b2Shape_GetSegment(sb);m=b2CollideSegmentAndCircle(&p,&c,b2InvMulTransforms(xb,xa));}
        else if(ta==b2_circleShape&&tb==b2_polygonShape){auto c=b2Shape_GetCircle(sa);auto p=b2Shape_GetPolygon(sb);m=b2CollidePolygonAndCircle(&p,&c,b2InvMulTransforms(xb,xa));}
        else if(ta==b2_polygonShape&&tb==b2_circleShape){auto c=b2Shape_GetPolygon(sa);auto p=b2Shape_GetCircle(sb);m=b2CollidePolygonAndCircle(&c,&p,b2InvMulTransforms(xa,xb));}
        else if(ta==b2_circleShape&&tb==b2_circleShape){auto c=b2Shape_GetCircle(sa);auto p=b2Shape_GetCircle(sb);m=b2CollideCircles(&c,&p,b2InvMulTransforms(xa,xb));}
        float s=0;for(int i=0;i<m.pointCount;++i)s=std::min(s,100*m.points[i].separation);return s;
    }
    bool hinge(Key k,Key a,Key b,XZ localA,XZ localB){
        if(poisoned||frame!=0||!newKey(k)||a==b||!finite(localA)||!finite(localB)||!b2Body_IsValid(nativeBody(a))||!b2Body_IsValid(nativeBody(b)))return false;
        auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=nativeBody(a);d.base.bodyIdB=nativeBody(b);d.base.localFrameA.p=meters(localA);d.base.localFrameB.p=meters(localB);
        auto j=b2CreateRevoluteJoint(w,&d);add({k,b2_nullBodyId,b2_nullShapeId,j,a,b});return true;
    }
    float jointErrorCm(Key k)const{auto j=nativeJoint(k);if(!b2Joint_IsValid(j))throw std::runtime_error("invalid joint");
        auto a=b2Body_GetWorldPoint(b2Joint_GetBodyA(j),b2Joint_GetLocalFrameA(j).p),b=b2Body_GetWorldPoint(b2Joint_GetBodyB(j),b2Joint_GetLocalFrameB(j).p);return 100*b2Length(b2Sub(a,b));
    }
    ContactView ground(Key k)const{auto b=nativeBody(k);if(!b2Body_IsValid(b))return {};auto s=support(b);if(B2_IS_NULL(s.body))return {};return {s.key,cm(s.point),cm(b2Body_GetWorldPointVelocity(s.body,s.point)),s.normal.y,s.impulse,s.normal.x};}
    // C10: exact current support and first native blocking hit, not a second solver.
    bool beamEntryRay(Key pawn,Key beam,XZ start,XZ delta)const{
        return healthy()&&bindingValid(pawn)&&bindingValid(beam)&&ground(pawn).support==beam&&
            finite(start)&&finite(delta)&&FirstNativeBeamHit32(nativeBody(pawn),nativeBody(beam),meters(start),meters(delta));
    }
    XZ pointVelocity(Key k,XZ worldPoint)const{return cm(b2Body_GetWorldPointVelocity(nativeBody(k),meters(worldPoint)));}
    bool setPawn(Key k){return frame==0&&attachPawn(k);}
private:
    bool attachPawn(Key k){auto b=nativeBody(k);if(poisoned||intents.size()>=8||intentFor(k)||!b2Body_IsValid(b)||b2Body_GetType(b)!=b2_dynamicBody||!b2Body_GetMotionLocks(b).angularZ)return false;intents.push_back({k});std::sort(intents.begin(),intents.end(),[](auto& a,auto& b){return a.pawn.id<b.pawn.id;});return true;}
public:
    // Cold predictor restores the prior held bit from the frame-bound seed.
    // No position or velocity is altered by this initialization.
    bool seedJumpHeld(Key k,bool held){auto* i=intentFor(k);if(poisoned||frame!=0||!i)return false;i->jumpHeld=held;return true;}
    bool seedTraversalAction(Key k,const tr::ActionState& a,uint64_t domainTick){
        auto* i=intentFor(k);if(poisoned||frame!=0||!i||!validActionState(a,k,domainTick))return false;
        i->action=a;return true;
    }
    std::optional<tr::ActionState> traversalAction(Key k)const{
        const auto* i=intentForConst(k);return i?i->action:std::nullopt;
    }
    // Read-only witness of the existing per-pawn jump state after a world step.
    bool jumpObservation(Key k,bool& held,bool& applied)const{
        for(const auto& i:intents)if(i.pawn==k){held=i.jumpHeld;applied=i.jumpThisFrame;return true;}
        held=false;applied=false;return false;
    }
    // Experimental local receipt. Never treated as capsule contact or sent
    // through the existing production topology wire. Native IDs are resolved
    // only inside this owner.
    ContinuousStepState continuousStep(Key k)const{
        auto* i=intentForConst(k);return i?i->step:ContinuousStepState{};
    }
    std::optional<ContinuousFootPlan> continuousFootPlan(Key k)const{
        auto* i=intentForConst(k);const auto* r=find(k);
        if(!continuousSteps||poisoned||!i||!i->step.phase||!r||!b2Shape_IsValid(r->shape)||
           b2Shape_GetType(r->shape)!=b2_capsuleShape)return {};
        const auto cap=b2Shape_GetCapsule(r->shape);const auto pos=b2Body_GetPosition(r->body);
        const auto& p=i->step;
        if(!continuousStateValid(p,cap,pos)||!continuousAnchors(p,r->body,b2Shape_GetFilter(r->shape))||
           (pos.x-p.start)*p.dir<-.12f)return {};
        const bool upper=p.stance==1;
        const float x=upper?p.upperX:p.lowerX,z=upper?continuousTargetHeight(p):p.lowerHeight;
        if(!continuousReach(pos,x,z,p.half))return {};
        return ContinuousFootPlan{upper?p.upper:p.lower,upper?p.lower:p.upper,cm({x,z}),
            cm({upper?p.lowerX:p.upperX,upper?p.lowerHeight:continuousTargetHeight(p)}),
            std::clamp((pos.x-p.start)*p.dir/std::abs(p.edge-p.start),0.f,1.f),upper,p.kind,p.phase};
    }
    // Read-only, bounded presentation witness of native static terrain.
    // No synthetic contact or changes to the authoritative solver.
    bool continuousStaticFloor(Key k,float xCm,float& zCm,Key& surface)const{
        zCm=0;surface={};
        const auto* r=find(k);
        if(!continuousSteps||poisoned||!intentForConst(k)||!r||!b2Body_IsValid(r->body)||
           !b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape||!std::isfinite(xCm))return false;
        const auto pos=b2Body_GetPosition(r->body);
        const auto cap=b2Shape_GetCapsule(r->shape);
        const float x=xCm*.01f,half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        if(std::abs(x-pos.x)>1.5f)return false;
        float z=0;Key hit{};
        if(!continuousFloor(r->body,b2Shape_GetFilter(r->shape),x,pos.y-half,z,hit,.96f))return false;
        zCm=z*100.f;surface=hit;return true;
    }
    // Simulated proxy presentation ONLY. The caller has independently
    // admitted an authority packet against our installed static geometry.
    // Reuse the live native ray/anchor proof without rewinding or stepping
    // the local prediction world. Never feed this result to gameplay.
    std::optional<ContinuousFootPlan> continuousPresentedFootPlan(Key k,const ContinuousStepState& state,XZ center)const{
        const auto* r=find(k);
        if(!continuousSteps||poisoned||!state.phase||!state.geometry||!finite(center)||
           !intentForConst(k)||!r||!b2Body_IsValid(r->body)||!b2Shape_IsValid(r->shape)||
           b2Shape_GetType(r->shape)!=b2_capsuleShape)return {};
        auto p=state;p.geometry=revision; // same admitted geometry, local solver revision
        const auto cap=b2Shape_GetCapsule(r->shape);
        const auto pos=meters(center);
        if(!continuousStateValid(p,cap,pos)||!continuousAnchors(p,r->body,b2Shape_GetFilter(r->shape))||
           (pos.x-p.start)*p.dir<-.12f)return {};
        const bool upper=p.stance==1;
        const float x=upper?p.upperX:p.lowerX,z=upper?continuousTargetHeight(p):p.lowerHeight;
        if(!continuousReach(pos,x,z,p.half))return {};
        return ContinuousFootPlan{upper?p.upper:p.lower,upper?p.lower:p.upper,cm({x,z}),
            cm({upper?p.lowerX:p.upperX,upper?p.lowerHeight:continuousTargetHeight(p)}),
            std::clamp((pos.x-p.start)*p.dir/std::abs(p.edge-p.start),0.f,1.f),upper,p.kind,p.phase};
    }
    bool continuousPresentedFloor(Key k,XZ center,float xCm,float& zCm,Key& surface)const{
        zCm=0;surface={};
        const auto* r=find(k);
        if(!continuousSteps||poisoned||!intentForConst(k)||!r||!b2Body_IsValid(r->body)||
           !b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape||
           !finite(center)||!std::isfinite(xCm))return false;
        const auto pos=meters(center);const auto cap=b2Shape_GetCapsule(r->shape);
        const float x=xCm*.01f,half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        if(std::abs(x-pos.x)>1.5f)return false;
        float z=0;Key hit{};
        if(!continuousFloor(r->body,b2Shape_GetFilter(r->shape),x,pos.y-half,z,hit,.96f))return false;
        zCm=z*100.f;surface=hit;return true;
    }
    bool seedContinuousStep(Key k,const ContinuousStepState& state){
        auto* i=intentFor(k);
        if(!continuousSteps||poisoned||frame||!i||i->step.phase||state.phase==0||state.phase>2)return false;
        auto copy=state;copy.geometry=revision;
        const auto* r=find(k);
        if(!r||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape)return false;
        const auto cap=b2Shape_GetCapsule(r->shape);
        const auto pos=b2Body_GetPosition(r->body);
        if(!continuousStateValid(copy,cap,pos)||!continuousAnchors(copy,r->body,b2Shape_GetFilter(r->shape)))return false;
        i->step=copy;return true;
    }
    // Historical read-only outcome of the last completed native world tick.
    bool traversalGripLost(Key k)const{const auto* i=intentForConst(k);return i&&i->traversalGripLost;}
    // One world frame; inputs are absolute commands, one per frame; validate the entire batch before mutation.
    // Structural commands strictly increasing app IDs, no resurrection of retired ID in a timeline.
    bool step(uint64_t next,const std::vector<Command>& commands,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr,bool cold=false){
        if(cold&&frame!=0)return false;
        if(poisoned||next!=frame+1||commands.size()>64)return false;
        uint64_t h=high;size_t num=records.size();std::vector<Key> drove,jumped,removed,resized,traversed;
        for(auto& c:commands){
            if(c.type==Command::Drive){if(std::find(drove.begin(),drove.end(),c.key)!=drove.end()||!intentFor(c.key)||!valid(c.key)||!std::isfinite(c.value)||std::abs(c.value)>1000)return false;drove.push_back(c.key);}
            else if(c.type==Command::Jump){if(std::find(jumped.begin(),jumped.end(),c.key)!=jumped.end()||!intentFor(c.key)||!std::isfinite(c.value)||c.value<0||c.value>700)return false;jumped.push_back(c.key);}
            else if(c.type==Command::Traversal){if(std::find(traversed.begin(),traversed.end(),c.key)!=traversed.end()||!validTraversal(c,next))return false;traversed.push_back(c.key);}
            else if(c.type==Command::ResizePawnCapsule){if(std::find(resized.begin(),resized.end(),c.key)!=resized.end()||!validStance(c))return false;resized.push_back(c.key);}
            else if(c.type==Command::Remove){if(!valid(c.key)||intentFor(c.key)||std::find(removed.begin(),removed.end(),c.key)!=removed.end())return false;
                // reject removing a joint and its endpoint in one batch; avoid partial application
                auto* rr=find(c.key);for(auto q:removed){auto* qr=find(q);if(rr->a==q||rr->b==q||qr->a==c.key||qr->b==c.key)return false;}removed.push_back(c.key);}
            else if(c.type==Command::StaticBox){if(c.key.epoch!=epoch||c.key.id<=h||++num>recordCapacity_||!validGeom(c.p,c.half,0)||c.half.x<1||c.half.z<1)return false;h=c.key.id;}
            else if(c.type==Command::DynamicCircle){if(c.key.epoch!=epoch||c.key.id<=h||++num>recordCapacity_||!finite(c.p)||!finite(c.velocity)||!std::isfinite(c.value)||c.value<1||!std::isfinite(c.mass)||c.mass<=0||!std::isfinite(c.gravity))return false;h=c.key.id;}
            else return false;
        }
        for(const auto& c:commands)if(c.type==Command::Traversal&&c.traversal.support.id&&
            std::find(removed.begin(),removed.end(),c.traversal.support)!=removed.end())return false;
        for(const auto& in:intents)if(in.action&&in.action->ticket.active&&
            std::find(traversed.begin(),traversed.end(),in.pawn)==traversed.end())return false;
        for(auto& i:intents){i.relativeSpeedCm=0;i.active=false;i.jumpCm=0;i.jumpThisFrame=false;i.traversal.reset();i.traversalGripLost=false;i.action.reset();}
        for(auto& c:commands){if(c.type==Command::Drive){auto* i=intentFor(c.key);i->relativeSpeedCm=c.value;i->active=c.active;}else if(c.type==Command::Jump)intentFor(c.key)->jumpCm=c.value;else if(c.type==Command::Traversal){auto* in=intentFor(c.key);in->action=c.action;if(c.traversal.command.mode!=pwg::traversal::DriveMode::None)in->traversal=c.traversal;}else if(c.type==Command::ResizePawnCapsule){if(!resizeStance(c)){poisoned=true;return false;}}else if(c.type==Command::Remove){if(!remove(c.key)){poisoned=true;return false;}}else if(c.type==Command::DynamicCircle){if(!createCircle(c.key,c.p,c.value,c.mass,c.gravity,c.velocity)){poisoned=true;return false;}}else if(!createBox(c.key,c.p,c.half,0)){poisoned=true;return false;}}
        if(ridePlatform.id&&valid(ridePlatform)){const auto p=pose(ridePlatform);if(!ride32::poseValid(p.p,p.v)){poisoned=true;return false;}b2Body_SetLinearVelocity(nativeBody(ridePlatform),meters({ride32::nextV(p.p,p.v),0}));}
        auto actionOwnsMotor=[](const Intent& i){return i.traversal.has_value()||i.action.has_value();};
        if(continuousSteps)for(auto& i:intents)if(actionOwnsMotor(i)||i.jumpCm>0||!i.active||
            std::abs(i.relativeSpeedCm)<1.f||i.step.geometry!=revision||
            (i.step.phase&&i.relativeSpeedCm*i.step.dir<=0))i.step={};
        if(!cold)for(auto& i:intents){if(!actionOwnsMotor(i))jump(i);i.jumpHeld=i.jumpCm>0;}
        if(samples)samples->clear();if(probes)for(auto& p:*probes){p.contact={};p.peakSpeedB=0;}
        // Structural commands have completed; no body/shape/record can be
        // added, removed or resized inside the solver microstep loop.
        // Validate the full inventory once per tick, then refresh only
        // actual centered body poses for each completed interval.
        const bool native=std::any_of(intents.begin(),intents.end(),[](const auto& in){return nativeFront(in);});
        auto motion=native?nativeMotionStart():std::nullopt;
        for(int i=0;i<refresh;++i){
            if(i&&motion)for(auto& shape:*motion)shape.before=nativeMotionPose(shape.body);
            for(auto& in:intents){DriveSample t{};t.pawn=in.pawn;
                if(nativeFront(in)&&(!motion||(!i&&!nativeFrontBinding(in,*motion))||
                   !nativeIntendedClear(in,*motion,(1.f/60)/refresh))){
                    loseNativeGrip(in);t.gripLost=true;t.support=in.traversal->support;
                }else if(in.traversal)t=traversalTraction(in,(1.f/60)/refresh);
                else if(!actionOwnsMotor(in))t=traction(in,(1.f/60)/refresh);if(samples)samples->push_back(t);}
            b2World_Step(w,(1.f/60)/refresh,4/refresh);collect();
            if(motion)for(auto& in:intents)if(nativeFront(in)&&!nativeMotionClear(in,*motion)){
                // Native collision already resolved the actual interval.
                // Abort on uncertainty before any additional motor impulse;
                // never rewind a committed tick or teleport the pawn.
                loseNativeGrip(in);
                if(samples)for(auto it=samples->rbegin();it!=samples->rend();++it)if(it->pawn==in.pawn){it->gripLost=true;break;}
            }
            // Cold reconstruction has no cached contacts. The first REAL microstep
            // establishes them; apply the bounded jump afterward, with no extra dt.
            if(cold&&i==0)for(auto& in:intents){if(!actionOwnsMotor(in))jump(in);in.jumpHeld=in.jumpCm>0;}
            if(probes)for(auto& p:*probes){auto c=pair(p.a,p.b);p.contact.impulse+=c.impulse;p.contact.points=std::max(p.contact.points,c.points);p.contact.minSepCm=std::min({p.contact.minSepCm,c.minSepCm,freshPair(p.a,p.b)});if(valid(p.b)){auto v=pose(p.b).v;p.peakSpeedB=std::max(p.peakSpeedB,std::hypot(v.x,v.z));}}
        }
        ++frame;return true;
    }
    // Authority membership boundary at an already completed tick. No time advance.
    // Commit preceding events and invalidate rollback across the retired membership.
    bool retirePawns(uint64_t at,const std::vector<Key>& keys,std::vector<Event>& events){
        if(poisoned||at!=frame||keys.empty()||keys.size()>=intents.size())return false;
        for(size_t i=0;i<keys.size();++i)
            if(!valid(keys[i])||!intentFor(keys[i])||std::find(keys.begin(),keys.begin()+i,keys[i])!=keys.begin()+i)return false;
        auto ordered=keys;std::sort(ordered.begin(),ordered.end(),[](auto a,auto b){return a.id<b.id;});
        events=confirm(frame);
        for(auto k:ordered)if(!remove(k)){poisoned=true;return false;}
        history.clear();bytes=0;
        if(!capture()){poisoned=true;return false;}
        return true;
    }
    // Late join is a topology/history boundary, not a step or a resurrection.
    // Validate the actual requested pose against every supported body before
    // mutation; reject penetrating, unknown or invalid shapes without changing state.
    bool joinPawn(uint64_t at,const PawnAdmission& a,std::vector<Event>& events,const TerrainJoinPermit* permit=nullptr){
        if(permit){
            const auto& p=permit->admission_;
            if(permit->world_!=this||permit->frame_!=frame||permit->revision_!=revision||permit->high_!=high||
               a.key!=p.key||a.position.x!=p.position.x||a.position.z!=p.position.z||
               a.velocity.x!=p.velocity.x||a.velocity.z!=p.velocity.z||
               a.radius!=p.radius||a.halfHeight!=p.halfHeight||a.mass!=p.mass)return false;
        }
        if(poisoned||at!=frame||intents.size()>=8||!newKey(a.key)||!finite(a.position)||!finite(a.velocity)||
            !std::isfinite(a.radius)||!std::isfinite(a.halfHeight)||!std::isfinite(a.mass)||
            a.radius<1||a.halfHeight-a.radius<1||a.halfHeight>1000||a.mass<=0||a.mass>500||
            std::hypot(a.velocity.x,a.velocity.z)>10000)return false;
        float r=a.radius*.01f,h=(a.halfHeight-a.radius)*.01f;
        const b2Capsule c{{0,-h},{0,h},r};const b2Transform x{meters(a.position),b2MakeRot(0)};
        for(const auto& record:records){
            if(B2_IS_NULL(record.body))continue;
            if(!b2Shape_IsValid(record.shape))return false;
            const auto y=b2Body_GetTransform(record.body);const auto s=record.shape;
            b2LocalManifold m{};
            switch(b2Shape_GetType(s)){
            case b2_polygonShape:{auto p=b2Shape_GetPolygon(s);m=b2CollidePolygonAndCapsule(&p,&c,b2InvMulTransforms(y,x));break;}
            case b2_capsuleShape:{auto p=b2Shape_GetCapsule(s);m=b2CollideCapsules(&p,&c,b2InvMulTransforms(y,x));break;}
            case b2_circleShape:{auto p=b2Shape_GetCircle(s);m=b2CollideCapsuleAndCircle(&c,&p,b2InvMulTransforms(x,y));break;}
            case b2_segmentShape:{auto p=b2Shape_GetSegment(s);m=b2CollideSegmentAndCapsule(&p,&c,b2InvMulTransforms(y,x));break;}
            case b2_chainSegmentShape:{
                if(!permit)return false;
                // Admission is deliberately stricter than gameplay contact:
                // check the actual native edge from both sides. The permit
                // separately proves that the capsule is not buried inside
                // canonical solid cells beyond any one-sided boundary.
                auto g=b2Shape_GetChainSegment(s);
                m=b2CollideSegmentAndCapsule(&g.segment,&c,b2InvMulTransforms(y,x));break;
            }
            default:return false;
            }
            for(int i=0;i<m.pointCount;++i)if(m.points[i].separation<-.005f)return false;
        }
        events=confirm(frame);
        if(!createCapsule(a.key,a.position,a.radius,a.halfHeight,a.mass)||!attachPawn(a.key)){poisoned=true;return false;}
        b2Body_SetLinearVelocity(nativeBody(a.key),meters(a.velocity));
        history.clear();bytes=0;
        if(!capture()){poisoned=true;return false;}
        return true;
    }
private:
    // Only the existing Attached Session owner invokes this transaction.
    // Save the current SAME native world, including contact state, before
    // touching confirmation/history. Never install a detached candidate.
    template<class ValidateJoined> bool joinAttachedPawn(uint64_t at,const PawnAdmission& a,
            std::vector<Event>& events,const TerrainJoinPermit& permit,ValidateJoined&& validateJoined){
        if(poisoned||at!=frame||history.empty()||history.back().frame!=frame||
           history.back().revision!=revision)return false;
        Entry saved;uint64_t beforeHash=0;const auto beforeConfirmed=confirmed;
        try{
            const int n=b2World_GetSnapshot(w,nullptr,0);
            if(n<=0||size_t(n)+sizeof(Entry)>limit)return false;
            saved.epoch=epoch;saved.frame=frame;saved.revision=revision;saved.high=high;
            saved.records=records;saved.intents=intents;saved.pending=pending;saved.image.resize(n);
            if(saved.bytes()>limit||b2World_GetSnapshot(w,saved.image.data(),n)!=n)return false;
            beforeHash=stateHash();
        }catch(...){return false;}
        std::deque<Entry> originalHistory;
        originalHistory.swap(history);const auto originalBytes=bytes;bytes=0;
        std::vector<Event> attempt;
        try{
            if(joinPawn(at,a,attempt,&permit)&&validateJoined()){
                events.swap(attempt);return true;
            }
        }catch(...){}
        // Pure preflight denial needs no native restore at all. Preserve
        // the existing contact cache and history without touching handles.
        if(!poisoned&&frame==saved.frame&&revision==saved.revision&&high==saved.high&&
           confirmed==beforeConfirmed&&stateHash()==beforeHash){
            history.swap(originalHistory);bytes=originalBytes;return false;
        }
        // Rejection never advances the host, confirms events or replaces its
        // journal. Restore the original native image on the ORIGINAL world.
        if(!b2World_RestoreFromSnapshot(w,saved.image.data(),int(saved.image.size()))){poisoned=true;return false;}
        try{
            frame=saved.frame;revision=saved.revision;high=saved.high;confirmed=beforeConfirmed;
            records.swap(saved.records);intents.swap(saved.intents);pending.swap(saved.pending);
            history.swap(originalHistory);bytes=originalBytes;poisoned=false;rebind();
            if(stateHash()!=beforeHash||valid(a.key)||history.empty()||
               history.back().frame!=frame||history.back().revision!=revision){poisoned=true;return false;}
        }catch(...){poisoned=true;return false;}
        return false;
    }
public:
    uint64_t confirmedFrame()const{return confirmed;}
    uint64_t oldestFrame()const{return history.empty()?frame:history.front().frame;}
    bool capture(){
        if(poisoned||(!history.empty()&&history.back().frame>=frame))return false;
        int n=b2World_GetSnapshot(w,nullptr,0);if(n<=0||size_t(n)+sizeof(Entry)>limit)return false;
        Entry e;e.epoch=epoch;e.frame=frame;e.revision=revision;e.high=high;e.intents=intents;e.records=records;e.pending=pending;
        e.image.resize(n);if(e.bytes()>limit||b2World_GetSnapshot(w,e.image.data(),n)!=n)return false;
        while(!history.empty()&&(history.size()>=maxFrames||bytes+e.bytes()>limit)){bytes-=history.front().bytes();history.pop_front();}
        bytes+=e.bytes();history.push_back(std::move(e));return true;
    }
    bool restore(uint64_t at){
        if(poisoned||at<confirmed)return false;
        auto it=std::find_if(history.begin(),history.end(),[&](auto& e){return e.frame==at&&e.epoch==epoch;});if(it==history.end())return false;
        if(!b2World_RestoreFromSnapshot(w,it->image.data(),int(it->image.size()))){poisoned=true;return false;}
        frame=it->frame;revision=it->revision;high=it->high;intents=it->intents;records=it->records;pending=it->pending;
        std::erase_if(pending,[&](const Event& e){return e.frame<=confirmed;});
        try{rebind();}catch(...){poisoned=true;return false;}
        while(!history.empty()&&history.back().frame>at){bytes-=history.back().bytes();history.pop_back();}
        return true;
    }
    std::vector<Event> confirm(uint64_t through){
        if(poisoned||through<confirmed||through>frame)throw std::invalid_argument("confirmation watermark");
        std::vector<Event> out;for(auto e:pending)if(e.frame>confirmed&&e.frame<=through)out.push_back(e);
        std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
        confirmed=through;std::erase_if(pending,[&](const Event& e){return e.frame<=confirmed;});return out;
    }
};
} // namespace d32
