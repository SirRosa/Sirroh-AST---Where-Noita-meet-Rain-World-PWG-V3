#pragma once
#include "Physics2D/GP020D32/NativeCatchMotor32.h"
#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "Physics2D/GP020Terrain/J3ClientDomain32.h"
#include "Traversal/VerticalWallProbe.h"

namespace d32::verticalowner {
namespace T=pwg::traversal;
namespace F=pwg::field::traversal32;
using Offer=d32::terrain::j3::TerrainActionDependency;

// Shared authority/AP start witness. This is the native X/Z projection of
// the authored BPC C5EA2229 reach and 68B4973A ground-jump-surface trace.
// Native foot is the existing terrain-ground policy's root reference.
inline std::optional<T::VerticalWallProbe> probe(const F::FieldFrame& current,
        const F::NativeMovingFrame& inventory,const d32::topology::Seed& seed,
        d32::Key pawn,const d32::ContactView& ground,const d32::Pose& pose,
        const T::CapsuleProfile& capsule,int side){
    if(!current.field||inventory.lease!=current.field->lease()||
       inventory.view.tick!=current.field->view().tick||
       inventory.view.profile!=capsule.revision||inventory.view.scope!=current.field->view().scope||
       !ground.support.id||ground.nz<.9f||ground.support.epoch!=pawn.epoch||
       !d32::finite(pose.p)||!d32::finite(pose.v)||
       (side!=-1&&side!=1)||std::abs(pose.v.z)>50.||
       (std::abs(pose.v.x)>50.&&side*pose.v.x>0))return {};
    if(std::none_of(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==ground.support;}))return {};
    const T::Vec2 center{pose.p.x,pose.p.z};
    if(current.capsuleCenter.x!=center.x||current.capsuleCenter.z!=center.z)return {};
    const double reach=75.+225.*std::clamp(-side*double(pose.v.x)/375.,0.,1.);
    auto wall=T::probeVerticalWall(*current.field,capsule,center,side,reach,1);
    if(wall.status!=T::LedgeStatus::Ready||!wall.wall){
        UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_PROBE_REFUSE stage=%hs status=%d visited=%llu"),wall.reason,int32(wall.status),(unsigned long long)wall.visited);return {};
    }
    const T::Vec2 traceStart{center.x,center.z+50.},traceEnd{center.x-side*wall.travelCm,center.z+50.};
    const T::CapsuleProfile trace{capsule.revision,25.,90.,.01};
    if(inventory.sweepFrozenCapsulePair(trace,traceStart,traceEnd)!=T::Availability::Valid){UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_PROBE_REFUSE stage=trace_inventory"));return {};}
    const T::Vec2 groundStart{wall.facePoint.x+side*60.,wall.facePoint.z};
    const T::Vec2 groundEnd{groundStart.x,center.z-capsule.halfHeightCm-20.};
    if(groundStart.z<=groundEnd.z){UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_PROBE_REFUSE stage=ground_interval"));return {};}
    const auto floor=T::sweepGroundSphere(*current.field,groundStart,groundEnd,25.);
    if(floor.status!=T::Availability::Valid||!floor.hit||
       current.field->geometry().interior({floor.impact.x,floor.impact.z+.1},current.field->view())!=T::Interior::Air||
       current.field->geometry().interior({floor.impact.x,floor.impact.z-.1},current.field->view())!=T::Interior::Solid){UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_PROBE_REFUSE stage=ground_witness status=%d hit=%d"),int32(floor.status),int32(floor.hit));return {};}
    const T::CapsuleProfile sphere{capsule.revision,25.,25.,.01};
    if(inventory.sweepFrozenCapsulePair(sphere,groundStart,groundEnd)!=T::Availability::Valid||
       inventory.sweepFrozenCapsulePair(capsule,center,center)!=T::Availability::Valid||
       T::sweepCapsulePath(current.field->view(),capsule,{{center,0}},current.field->geometry(),1).evidence.status!=T::Availability::Valid){UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_PROBE_REFUSE stage=final_clearance"));return {};}
    return wall;
}
inline bool sameStart(const F::FieldFrame& current,const Offer& offer,const T::VerticalWallProbe& wall){
    if(!current.field||!offer.targets[0]||!wall.wall||offer.asset!=(wall.far?84:85))return false;
    const auto a=current.field->localRef(*offer.targets[0]),b=current.field->localRef(*wall.wall);
    const auto actual=current.field->resolve(*offer.targets[0]);
    // The dependency keeps its exact selection-time parameter; only the
    // existing 0.01 cm capsule tolerance is allowed at scheduled start.
    return a&&b&&T::featureKey(*a)==T::featureKey(*b)&&actual.status==T::Availability::Valid&&
        std::abs(actual.anchor.z-wall.frontLocation.z)<=.01&&std::abs(actual.anchor.x-wall.frontLocation.x)<=.01;
}

// The existing air Catch path has a 12-tick ACK lead. Use exactly that
// bounded lead from the real notify, never freeze the start animation to
// wait for the network. The old action continues through its own tail;
// the successor may start only before original BlendEnd and while airborne.
inline constexpr uint64 SuccessLeadTicks=12;
inline bool checkCrossedNow(const T::FNativeAstCatchDefinition& start,const T::ActionState& old){
    if(!start.VerticalStart||!old.ticket.active||old.suspended||old.ticket.held||
       old.ticket.phase!=T::Phase::Transfer||old.definition.revision!=start.Definition.revision)return false;
    const auto& p=*start.VerticalStart;
    return p.Warp.VerticalCheckAttachZ&&T::NativeAstVerticalLedgeCheckCrossed(p,
        std::max(0.,old.clip.position-old.clip.rate/60.),old.clip.position);
}
inline bool successWindow(const T::FNativeAstCatchDefinition& start,const T::ActionState& old,uint64 next){
    if(!start.VerticalStart||old.definition.revision!=start.Definition.revision||
       !old.ticket.active||old.suspended||old.ticket.held||
       (old.ticket.phase!=T::Phase::Transfer&&old.ticket.phase!=T::Phase::Recovery)||
       old.ticket.lastTick==UINT64_MAX||next!=old.ticket.lastTick+1)return false;
    const auto& p=*start.VerticalStart;
    return old.clip.position>=p.CheckLedgeTime&&old.clip.position+old.clip.rate/60.<=p.BlendEnd&&
        old.clip.position<p.Warp.Length;
}
inline bool successTarget(const T::BoundFieldTraversal& field,const T::TerrainTargetDescriptor& source,
        const T::TerrainTargetDescriptor& target,const T::CapsuleProfile& capsule,const T::FNativeAstCatchDefinition& def){
    if(!def.VerticalSuccess||source.activation!=target.activation||!field.localRef(source)||!field.localRef(target))return false;
    const auto a=field.resolve(source),b=field.resolve(target);
    const int side=def.OutwardSide;
    if(a.status!=T::Availability::Valid||b.status!=T::Availability::Valid||
       a.anchor.nx!=side||a.anchor.nz!=0||b.anchor.nz!=1||b.anchor.nx!=0||b.anchor.z<=a.anchor.z||
       side*(b.anchor.x-a.anchor.x)<-50.||side*(b.anchor.x-a.anchor.x)>90.)return false;
    if(field.convexGripCorner(target,side)!=T::LedgeStatus::Ready)return false;
    const auto interior=field.geometry().interior({b.anchor.x-side,b.anchor.z-capsule.halfHeightCm},field.view());
    return interior!=T::Interior::Unknown&&uint8(interior==T::Interior::Air)==def.Candidate.ClimbStyle;
}

// Shared contact-aware projection for this exact canonical top. Preserve
// the authored tangential motion; do not allow penetration, unknown
// geometry, another obstacle, or a floor clamp to become a successful grip.
struct SuccessSourceFace {T::Vec2 anchor,a,b;};
// Free87 may pass a distinct, already admitted lower source wall on the
// way to the inset lip. Preserve the target warp and first projection.
// Only project against the exact canonical source segment, never another
// obstacle at the same X, unknown coverage, or an initially blocked pose.
inline std::optional<T::Vec2> successDelta(const T::BoundFieldTraversal& field,const T::CapsuleProfile& cap,
        const T::FNativeAstCatchDefinition& def,T::Vec2 from,T::Vec2 delta,T::Vec2 front,
        const std::optional<SuccessSourceFace>& source={}){
    if(!def.VerticalSuccess)return {};
    const auto p=T::constrainGroundApproach(field.view(),cap,field.geometry(),from,delta,front,
        def.OutwardSide,true,def.Candidate.ClimbStyle==1);
    if(p.status==T::Availability::Valid)return (p.blocked&2)?std::nullopt:std::optional<T::Vec2>{p.delta};
    if(p.status!=T::Availability::Removed||p.blocked||def.Definition.asset!=87||!source||
       source->anchor.x==front.x||source->a.x!=source->anchor.x||source->b.x!=source->anchor.x||
       source->a.z==source->b.z||delta.x*def.OutwardSide>=0)return {};
    const auto& g=field.geometry();const auto& v=field.view();
    if(T::sweepCapsulePath(v,cap,{{from,0},{from,0}},g,1).evidence.status!=T::Availability::Valid)return {};
    const double stem=cap.halfHeightCm-cap.radiusCm;
    const double lo=std::max(std::min(source->a.z,source->b.z),from.z-stem);
    const double hi=std::min(std::max(source->a.z,source->b.z),from.z+stem);
    if(hi<=lo)return {};
    const bool exact=std::any_of(g.edges().begin(),g.edges().end(),[&](const auto& e){
        return e.a.x==source->anchor.x&&e.b.x==source->anchor.x&&
            std::min(e.a.z,e.b.z)==std::min(source->a.z,source->b.z)&&
            std::max(e.a.z,e.b.z)==std::max(source->a.z,source->b.z);
    });
    if(!exact)return {};
    const double z=(lo+hi)*.5;const int side=def.OutwardSide;
    if(g.interior({source->anchor.x+side*.1,z},v)!=T::Interior::Air||
       g.interior({source->anchor.x-side*.1,z},v)!=T::Interior::Solid)return {};
    const auto q=T::constrainGroundApproach(v,cap,g,from,delta,source->anchor,side,false,false);
    if(q.status!=T::Availability::Valid||q.blocked!=1||q.delta.x!=0.||q.delta.z!=delta.z)return {};
    return q.delta;
}
// Vertical success has a different ingress from an attached Hop: the
// wall-run tail is still moving during ACK. Witness the same bounded
// Supported-to-Grip law used in ContinueCatch32, including verified wall
// contact projection and post-warp convergence. No simulated future
// authority frames, capsule teleport or second physics writer.
template<class ClearSegment>
bool successRootWitness(const T::ActionStep& start,const T::FNativeAstCatchDefinition& def,
        const d32::Pose& pose,const T::BoundFieldTraversal& field,const T::CapsuleProfile& cap,
        const FSimulationTickParams& params,UAnimMontage* asset,UMoverBlackboard& scratch,
        T::Vec2 front,T::Vec2 hang,ClearSegment&& clear,const std::optional<SuccessSourceFace>& source={}){
    auto deny=[&](const TCHAR* reason,double clip,T::Vec2 pos){
        UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_SUCCESS_PATH_DENY reason=%s clip=%.6f x=%.5f z=%.5f target=(%.5f,%.5f)"),reason,clip,pos.x,pos.z,hang.x,hang.z);
        return false;
    };
    T::Vec2 pos{pose.p.x,pose.p.z};
    if(start.status!=T::ActionStatus::Ready||!def.VerticalSuccess||!asset||
       start.next.clip.position>=def.Warp.WindowEnd||start.next.clip.rate!=1.||def.Warp.RateScale!=1.)
        return deny(TEXT("begin"),start.next.clip.position,pos);
    auto time=params.TimeStep;time.ServerFrame+=1;time.BaseSimTimeMs+=time.StepMs;
    const auto& view=field.view();
    const T::FHistoricalWarpClock clock{view.tick,time.ServerFrame,double(time.BaseSimTimeMs),double(time.StepMs),1./60};
    const FQuat facing=FRotationMatrix::MakeFromX(FVector(-def.OutwardSide,0,0)).ToQuat();
    TArray<T::FWarpBinding> bindings{{TEXT("FrontLedge"),T::Role::Front,facing,def.Warp.FrontWarpOffset}};
    const auto& limits=def.Definition.limits[1];
    unsigned intervals=0;
    for(double from=start.next.clip.position;from<def.Warp.WindowEnd;){
        const double to=std::min(start.next.clip.length,from+1./60.);
        if(to<=from||++intervals>120)return deny(TEXT("interval"),from,pos);
        FMoverTickStartData input=params.StartState;
        auto& sync=input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        sync.SetTransforms_WorldSpace(FVector(pos.x,0,pos.z),facing.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        const auto root=T::EvaluateNativeAstAirRootStep(asset,float(from),float(to),start.decision,view,clock,input,time,
            FVector::ZeroVector,def.Warp,bindings,scratch);
        if(root.Status!=T::ERootStep::Evaluated||!root.HasActorRotation||!root.Velocity.finite())return deny(TEXT("root"),from,pos);
        auto delta=root.Velocity*(1./60.);
        const auto error=std::hypot(pos.x-hang.x,pos.z-hang.z);
        const auto maximum=std::min(limits.maxSpeedCmS,std::sqrt(2.*981.*error))/60.;
        const auto speed=std::hypot(delta.x,delta.z);
        if(speed>maximum&&speed>0.)delta=delta*(maximum/speed);
        const auto projected=successDelta(field,cap,def,pos,delta,front,source);
        if(!projected){
            UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_SUCCESS_PROJECTION_DENY asset=%llu tick=%llu delta=(%.6f,%.6f) front=(%.6f,%.6f) source_valid=%d source=(%.6f,%.6f)"),
                (unsigned long long)def.Definition.asset,(unsigned long long)view.tick,delta.x,delta.z,front.x,front.z,
                int32(bool(source)),source?source->anchor.x:0.,source?source->anchor.z:0.);
            return deny(TEXT("projection"),from,pos);
        }
        if(!clear(pos,pos+*projected))return deny(TEXT("sweep"),from,pos);
        pos=pos+*projected;from=to;
    }
    unsigned settle=0;
    while(std::hypot(pos.x-hang.x,pos.z-hang.z)>=5.){
        if(!intervals||++settle>60||intervals+settle>180)return deny(TEXT("settle_budget"),def.Warp.WindowEnd,pos);
        auto delta=(hang-pos)*(limits.gripGainPerS/60.);
        const auto error=std::hypot(pos.x-hang.x,pos.z-hang.z);
        const auto maximum=std::min(limits.maxSpeedCmS,std::sqrt(2.*981.*error))/60.;
        const auto speed=std::hypot(delta.x,delta.z);
        if(speed>maximum&&speed>0.)delta=delta*(maximum/speed);
        const auto projected=successDelta(field,cap,def,pos,delta,front,source);
        if(!projected||!clear(pos,pos+*projected))return deny(TEXT("settle_sweep"),def.Warp.WindowEnd,pos);
        const auto next=pos+*projected;
        if(std::hypot(next.x-hang.x,next.z-hang.z)>=error)return deny(TEXT("settle_stall"),def.Warp.WindowEnd,pos);
        pos=next;
    }
    if(!intervals||!clear(pos,hang))return deny(TEXT("final_clearance"),def.Warp.WindowEnd,pos);
    return true;
}
struct Prepared {T::ActionStep step;d32::Key wall;T::Vec2 anchor;};
// Same native owner as 84/85. The existing Catch acquisition is reused
// after the atomic successor; no second clock, motor or mutable pose.
template<class Binding>
std::optional<Prepared> prepareSuccess(const T::FNativeAstCatchDefinition& def,const Offer& offer,
        const F::FieldFrame& current,const F::NativeMovingFrame& inventory,const d32::topology::Seed& seed,
        d32::Key pawn,const d32::ContactView& ground,const T::CapsuleProfile& cap,const T::ActionState& old,
        const T::FNativeAstCatchDefinition* predecessor,const FSimulationTickParams& params,
        UMoverBlackboard& scratch,Binding&& binding){
    constexpr auto source=unsigned(T::Role::Support);
    auto deny=[&](const TCHAR* reason)->std::optional<Prepared>{
        UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_SUCCESS_REFUSE reason=%s asset=%llu tick=%llu clip=%.6f"),reason,
            (unsigned long long)offer.asset,(unsigned long long)old.ticket.lastTick,old.clip.position);
        return {};
    };
    if(!def.VerticalSuccess||!T::nativeVerticalSuccessAsset(offer.asset)||!current.field||
       !offer.targets[0]||!offer.targets[source]||!offer.predecessor||!offer.initial||!offer.initial->valid()||
       offer.definition!=def.Definition.id||offer.definitionRevision!=def.Definition.revision||
       offer.asset!=def.Definition.asset||offer.assetRevision!=def.Definition.assetRevision||
       offer.profile!=def.Definition.profile||cap.revision!=offer.profile||
       !inventory.targets||inventory.lease!=current.field->lease()||
       inventory.view.tick!=current.field->view().tick||inventory.view.profile!=cap.revision||
       inventory.view.scope!=offer.scope||current.field->view().scope!=offer.scope)return deny(TEXT("contract"));
    const uint64 tick=current.field->view().tick,next=tick+1;
    const bool starting=next==offer.start;
    if(tick==UINT64_MAX||next>=offer.expires||next<offer.start||!old.ticket.active||
       old.suspended||old.ticket.lastTick!=tick||old.ticket.plan.scope!=offer.scope)return deny(TEXT("clock"));
    const auto own=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==pawn;});
    if(own==seed.bodies.end()||own->shape!=d32::topology::Shape::Capsule)return deny(TEXT("pawn"));
    const auto pose=own->pose;
    const T::Vec2 center{pose.p.x,pose.p.z};
    if(center.x!=current.capsuleCenter.x||center.z!=current.capsuleCenter.z)return deny(TEXT("pose"));
    const auto support=F::seedFieldSupport(*current.field,*offer.targets[0],seed,binding);
    const auto field=current.field->nextSameLease(current.field->lease(),current.field->lease(),next);
    if(!support||!field)return deny(TEXT("support_or_field"));
    const auto front=field->localRef(*offer.targets[0]),src=field->localRef(*offer.targets[source]);
    const auto ev=field->resolve(*offer.targets[0]);
    if(!front||!src||ev.status!=T::Availability::Valid||ev.anchor.vx!=0||ev.anchor.vz!=0||
       !successTarget(*field,*offer.targets[source],*offer.targets[0],cap,def))return deny(TEXT("target"));
    const auto sourceSupport=(starting||old.ticket.phase==T::Phase::Approach||offer.asset==87)?
        F::seedFieldSupport(*current.field,*offer.targets[source],seed,binding):std::nullopt;
    if((starting||old.ticket.phase==T::Phase::Approach)&&!sourceSupport)return deny(TEXT("source_support"));
    std::optional<SuccessSourceFace> sourceFace;
    if(offer.asset==87&&sourceSupport){
        const auto sv=field->resolve(*offer.targets[source]);
        auto a=*offer.targets[source],b=a;a.parameter=0;b.parameter=T::ParameterOne;
        const auto ea=field->resolve(a),eb=field->resolve(b);
        if(sv.status==T::Availability::Valid&&ea.status==T::Availability::Valid&&eb.status==T::Availability::Valid&&
           sv.anchor.nx==def.OutwardSide&&sv.anchor.nz==0&&sv.anchor.vx==0&&sv.anchor.vz==0&&
           ea.anchor.x==sv.anchor.x&&eb.anchor.x==sv.anchor.x&&ea.anchor.z!=eb.anchor.z&&
           ea.anchor.nx==sv.anchor.nx&&eb.anchor.nx==sv.anchor.nx&&ea.anchor.nz==0&&eb.anchor.nz==0)
            sourceFace=SuccessSourceFace{{sv.anchor.x,sv.anchor.z},{ea.anchor.x,ea.anchor.z},{eb.anchor.x,eb.anchor.z}};
    }
    const auto& v=field->view();
    const T::Vec2 anchor{ev.anchor.x,ev.anchor.z},hang=anchor+def.Definition.gripOffsets[1];
    auto clear=[&](T::Vec2 from,T::Vec2 to){
        const auto terrain=T::sweepCapsulePath(v,cap,{{from,0},{to,0}},field->geometry(),1).evidence.status;
        if(terrain!=T::Availability::Valid){
            UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_SUCCESS_SWEEP_DENY asset=%llu tick=%llu terrain=%d from=(%.6f,%.6f) to=(%.6f,%.6f)"),
                (unsigned long long)offer.asset,(unsigned long long)tick,int32(terrain),from.x,from.z,to.x,to.z);
            return false;
        }
        const auto objects=inventory.sweepFrozenCapsulePair(cap,from,to);
        if(objects!=T::Availability::Valid)
            UE_LOG(LogTemp,Display,TEXT("GP040_VERTICAL_SUCCESS_SWEEP_DENY asset=%llu tick=%llu inventory=%d from=(%.6f,%.6f) to=(%.6f,%.6f)"),
                (unsigned long long)offer.asset,(unsigned long long)tick,int32(objects),from.x,from.z,to.x,to.z);
        return objects==T::Availability::Valid;
    };
    T::IndexedProvider provider(field->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
        const std::array<T::Anchor,T::RoleCount>&,const T::View&){
        return T::Clearance{clear(center,center)?T::Availability::Valid:T::Availability::Removed,v.tick,v.receipt};
    });
    auto* asset=def.Candidate.Montage.Get();if(!asset)return deny(TEXT("montage"));
    T::ActionStep step;
    if(starting){
        if(!predecessor||ground.support.id||old.ticket.plan.sequence!=offer.predecessor||
           !d32::sameRef(*src,old.ticket.plan.targets[0])||!successWindow(*predecessor,old,next)||
           !clear(hang,hang))return deny(TEXT("predecessor_window_or_clear"));
        T::Plan plan;plan.scope=offer.scope;plan.sequence=offer.sequence;plan.startTick=offer.start;
        plan.expiresTick=offer.expires;plan.profile=offer.profile;plan.targets[0]=*front;plan.targets[source]=*src;
        plan.required=def.Required;plan.grips=def.Grips;plan.predecessor=offer.predecessor;
        T::FNativeAstAirSelection selection;T::ClipSample clip;
        if(!d32::permitsVerticalSuccessor(old,plan,def.Definition,next)||
           !d32::catchmotor::ResolveCatchStart32(offer.initial->section,offer.initial->position,offer.initial->rate,def,selection)||
           !T::MakeAcceptedAstAirClip(selection,def.Definition,asset,plan,v,clip))return deny(TEXT("plan_or_selection"));
        step=T::beginAction(plan,def.Definition,clip,v,provider);
        if(!successRootWitness(step,def,pose,*field,cap,params,asset,scratch,anchor,hang,clear,sourceFace))return deny(TEXT("root_witness"));
    }else{
        if(old.ticket.plan.sequence!=offer.sequence||old.ticket.plan.predecessor!=offer.predecessor||
           old.definition.revision!=def.Definition.revision||old.definition.asset!=offer.asset||
           !d32::sameRef(old.ticket.plan.targets[0],*front)||!d32::sameRef(old.ticket.plan.targets[source],*src))return deny(TEXT("continuation"));
        step=d32::catchmotor::ContinueCatch32(old,def,pose,hang,v,provider,params,asset,scratch);
    }
    if(step.status!=T::ActionStatus::Ready||step.recover||step.drive.status!=T::DriveStatus::Ready)
        return deny(TEXT("step"));
    auto& drive=step.drive.command;
    if(drive.mode==T::DriveMode::Supported){
        const auto wanted=d32::catchmotor::CatchStepDestination32(drive,hang,center)-center;
        const auto projected=successDelta(*field,cap,def,center,wanted,anchor,sourceFace);
        if(!projected)return deny(TEXT("contact_projection"));
        drive.relativeVelocity=*projected*60.;
    }
    if(!clear(center,d32::catchmotor::CatchStepDestination32(drive,hang,center)))return deny(TEXT("step_sweep"));
    return Prepared{step,*support,anchor};
}

// One fixed action owner, shared by authority and autonomous/replay. No
// Blueprint event execution, new physics step or mutable state outside the
// existing accepted ActionState. Missing catch returns to ordinary physics.
template<class Binding>
std::optional<Prepared> prepare(const T::FNativeAstCatchDefinition& def,const Offer& offer,
        const F::FieldFrame& current,const F::NativeMovingFrame& inventory,const d32::topology::Seed& seed,
        d32::Key pawn,const d32::ContactView& ground,const T::CapsuleProfile& cap,const T::ActionState* old,
        const FSimulationTickParams& params,UMoverBlackboard& scratch,Binding&& binding){
    if(!def.VerticalStart||!T::nativeVerticalStartAsset(offer.asset)||!current.field||
       !offer.targets[0]||offer.predecessor||!offer.initial||!offer.initial->valid()||
       offer.definition!=def.Definition.id||offer.definitionRevision!=def.Definition.revision||
       offer.asset!=def.Definition.asset||offer.assetRevision!=def.Definition.assetRevision||
       offer.profile!=def.Definition.profile||cap.revision!=offer.profile||
       !inventory.targets||inventory.lease!=current.field->lease()||
       inventory.view.tick!=current.field->view().tick||inventory.view.profile!=cap.revision||
       inventory.view.scope!=offer.scope||current.field->view().scope!=offer.scope)return {};
    const auto& p=*def.VerticalStart;
    const uint64 tick=current.field->view().tick,next=tick+1;
    if(tick==UINT64_MAX||next>=offer.expires||(!old&&next!=offer.start))return {};
    const auto own=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==pawn;});
    if(own==seed.bodies.end()||own->shape!=d32::topology::Shape::Capsule)return {};
    const auto pose=own->pose;
    const T::Vec2 center{pose.p.x,pose.p.z};
    if(center.x!=current.capsuleCenter.x||center.z!=current.capsuleCenter.z)return {};
    const auto support=F::seedFieldSupport(*current.field,*offer.targets[0],seed,binding);
    const auto field=current.field->nextSameLease(current.field->lease(),current.field->lease(),next);
    if(!support||!field)return {};
    const auto ref=field->localRef(*offer.targets[0]);
    const auto ev=field->resolve(*offer.targets[0]);
    if(!ref||ev.status!=T::Availability::Valid||ev.anchor.nx!=def.OutwardSide||ev.anchor.nz!=0||
       ev.anchor.vx!=0||ev.anchor.vz!=0)return {};
    const auto& v=field->view();
    const T::Vec2 anchor{ev.anchor.x,ev.anchor.z};
    auto clear=[&](T::Vec2 to){
        return T::sweepCapsulePath(v,cap,{{center,0},{to,0}},field->geometry(),1).evidence.status==T::Availability::Valid&&
            inventory.sweepFrozenCapsulePair(cap,center,to)==T::Availability::Valid;
    };
    T::IndexedProvider provider(field->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
        const std::array<T::Anchor,T::RoleCount>&,const T::View&){
        return T::Clearance{clear(center)?T::Availability::Valid:T::Availability::Removed,v.tick,v.receipt};
    });
    auto* asset=def.Candidate.Montage.Get();if(!asset)return {};
    T::ActionStep step;
    if(!old){
        const auto wall=probe(current,inventory,seed,pawn,ground,pose,cap,def.OutwardSide);
        if(!wall||!sameStart(current,offer,*wall))return {};
        T::FNativeAstAirSelection selection;
        if(!d32::catchmotor::ResolveCatchStart32(offer.initial->section,offer.initial->position,offer.initial->rate,def,selection)||
           selection.StartTime<p.BranchStart||selection.StartTime>p.BranchEnd||selection.StartTime>=def.Warp.WindowEnd)return {};
        T::Plan plan;plan.scope=offer.scope;plan.sequence=offer.sequence;plan.startTick=offer.start;
        plan.expiresTick=offer.expires;plan.profile=offer.profile;plan.targets[0]=*ref;
        plan.required=def.Required;plan.grips=def.Grips;
        T::ClipSample clip;
        if(!T::MakeAcceptedAstAirClip(selection,def.Definition,asset,plan,v,clip))return {};
        step=T::beginAction(plan,def.Definition,clip,v,provider);
        // Far is an authored moving ingress. Carry the already completed
        // native gait into the first accepted interval, just as moving Vault
        // does. The same wall, exact start class, clearance and force/speed
        // limits below still apply; do not generate a second ground drive.
        if(offer.asset==84&&step.status==T::ActionStatus::Ready&&step.drive.status==T::DriveStatus::Ready)
            step.drive.command.relativeVelocity={pose.v.x,0.};
    }else{
        if(!old->ticket.active||old->suspended||old->ticket.held||old->ticket.lastTick!=tick||
           old->ticket.plan.scope!=offer.scope||old->ticket.plan.sequence!=offer.sequence||
           old->definition.revision!=def.Definition.revision||old->definition.asset!=offer.asset||
           !d32::sameRef(old->ticket.plan.targets[0],*ref))return {};
        auto clip=old->clip;clip.simTick=next;
        clip.position=FMath::Min(clip.length,clip.position+def.Warp.RateScale*clip.rate/60.);
        auto phase=old->ticket.phase;
        // Attached is a supported-only animation phase here, NEVER a grip.
        if(phase==T::Phase::Approach&&clip.position>=def.Warp.WindowEnd)phase=T::Phase::Attached;
        else if(phase==T::Phase::Attached&&clip.position>=p.CheckLedgeTime)phase=T::Phase::Transfer;
        else if(phase==T::Phase::Transfer&&clip.position>=p.BlendStart)phase=T::Phase::Recovery;
        const bool returned=old->clip.position>=p.CheckLedgeTime&&ground.support.id&&ground.nz>=.9f&&pose.v.z<=0.f;
        const bool finish=old->ticket.phase==T::Phase::Recovery&&(returned||old->clip.position>=clip.length);
        if(finish){clip.position=old->clip.position;clip.phase=T::ClipPhase::Finished;}
        auto time=params.TimeStep;time.ServerFrame+=1;time.BaseSimTimeMs+=time.StepMs;
        const T::FHistoricalWarpClock clock{next,time.ServerFrame,double(time.BaseSimTimeMs),double(time.StepMs),1./60};
        FMoverTickStartData start=params.StartState;
        auto& sync=start.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        const FQuat facing=FRotationMatrix::MakeFromX(FVector(-def.OutwardSide,0,0)).ToQuat();
        sync.SetTransforms_WorldSpace(FVector(center.x,0,center.z),facing.Rotator(),FVector(pose.v.x,0,pose.v.z),FVector::ZeroVector);
        TArray<T::FWarpBinding> binds{{TEXT("FrontLedge"),T::Role::Front,facing,def.Warp.FrontWarpOffset}};
        step=T::AdvanceNativeAction(*old,v,phase,finish,clip,provider,asset,clock,start,time,FVector::ZeroVector,
            def.Warp.VisualRelative,binds,scratch,false,&def.Warp).Action;
        if(step.status==T::ActionStatus::Ready&&step.drive.status==T::DriveStatus::Ready&&returned)
            step.drive.command.relativeVelocity={};
    }
    if(step.status==T::ActionStatus::Ended&&step.decision.outcome==T::Outcome::Complete)
        return Prepared{step,*support,anchor};
    if(step.status!=T::ActionStatus::Ready||step.recover||step.drive.status!=T::DriveStatus::Ready||
       step.next.ticket.held||step.drive.command.mode!=T::DriveMode::Supported)return {};
    auto& vel=step.drive.command.relativeVelocity;
    const double speed=std::hypot(vel.x,vel.z),limit=step.drive.command.limits.maxSpeedCmS;
    if(speed>limit)vel=vel*(limit/speed);
    // Exact contact projection only. The physical solver still owns
    // collisions, gravity and force budgets; no transform writes.
    const auto constrained=T::constrainGroundApproach(v,cap,field->geometry(),center,vel*(1./60.),anchor,def.OutwardSide);
    if(constrained.status!=T::Availability::Valid||!clear(center+constrained.delta))return {};
    vel=constrained.delta*60.;
    return Prepared{step,*support,anchor};
}
}
