#include "Traversal/NativeActionAdapter.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "MotionWarpingComponent.h"

namespace pwg::traversal {
FNativeActionStep AdvanceNativeAction(const ActionState& Old,const View& V,Phase PhaseIntent,
    bool Finish,const ClipSample& Clip,const Provider& Provider,UAnimMontage* Asset,
    const FHistoricalWarpClock& Clock,const FMoverTickStartData& Start,const FMoverTimeStep& Time,
    const FVector& Origin,const FTransform& Visual,TConstArrayView<FWarpBinding> Bindings,
    UMoverBlackboard& Blackboard,bool NoMotionTransition,const FNativeAstAirWarpProfile* AirProfile){
    FNativeActionStep Out;
    Out.Action=advanceAction(Old,V,PhaseIntent,Finish,Clip,Provider,
        [&](const ClipSample& From,const ClipSample& To,const Decision& D,Vec2& Relative){
            Out.Root=AirProfile?EvaluateNativeAstAirRootStep(Asset,float(From.position),float(To.position),D,V,
                Clock,Start,Time,Origin,*AirProfile,Bindings,Blackboard):
                EvaluateNativeRootStep(Asset,float(From.position),float(To.position),D,V,
                Clock,Start,Time,Origin,Visual,Bindings,Blackboard);
            if(Out.Root.Status!=ERootStep::Evaluated)return false;
            Relative=Out.Root.Velocity;
            const auto I=unsigned(PhaseIntent);
            const auto Mode=Old.definition.modes[I];
            if(Old.definition.velocitySpace==RootVelocitySpace::World&&
               (Mode==DriveMode::Grip||Mode==DriveMode::Supported)){
                const unsigned R=unsigned(Old.definition.supportRoles[I]);
                if(R>=RoleCount||!(D.resolved&(1u<<R)))return false;
                Relative=Relative-Vec2{D.anchors[R].vx,D.anchors[R].vz};
            }
            return Relative.finite();
        },NoMotionTransition);
    return Out;
}
EActionPresentation FNativeActionPresentation::Publish(UAnimInstance* Anim,UAnimMontage* Asset,
    UMotionWarpingComponent* Warping,uint64 Serial,const ActionStep& Step,const View& V,
    SampleKind Kind,float Weight,const FVector& Origin,TConstArrayView<FWarpBinding> Bindings){
    if(!IsInGameThread())return EActionPresentation::Invalid;
    if(!Serial||Serial<=LastSerial)return EActionPresentation::Stale;
    if(Step.status==ActionStatus::Ignored)return EActionPresentation::Stale;
    // Busy is retryable without consuming the publication watermark or removing targets.
    if(Montage.IsBusy()||(Anim&&Anim->GetSkelMeshComponent()&&Anim->GetSkelMeshComponent()->IsRunningParallelEvaluation()))
        return EActionPresentation::Busy;
    // No physical cancellation here: a rejected visual consumer cannot rewrite an
    // already-committed authoritative step. Domain recovery is Step.recover only.
    LastSerial=Serial;LastRange={};LastIK={};
    auto Clear=[&]{
        Montage.Release();
        if(Lease.IsValid()){Warp.ResetOwned(Lease);Lease={};CurrentWarp.Reset();}
    };
    if(Step.status!=ActionStatus::Ready||Step.recover||Step.decision.outcome!=Outcome::Proceed){
        Clear();return EActionPresentation::Suspended;
    }
    const auto& Clip=Step.next.clip;const auto& D=Step.decision;
    if(!matchingClip(Step.next.definition,D.next.plan,Clip,V)||D.next.lastTick!=V.tick){
        Clear();return EActionPresentation::Invalid;
    }
    if(Lease.IsValid()&&(!(Lease.ScopeId==V.scope)||Lease.Sequence!=Clip.action||CurrentWarp.Get()!=Warping)){
        Warp.ResetOwned(Lease);Lease={};CurrentWarp.Reset();
    }
    if(!Lease.IsValid()){Lease=Warp.Acquire(Warping,V.scope,Clip.action);CurrentWarp=Warping;}
    if(!Lease.IsValid()){Montage.Release();return EActionPresentation::Invalid;}
    const auto W=Warp.Publish(Lease,Serial,D,V,Origin,Bindings);
    if(W!=EWarpPublish::Published){Montage.Release();return EActionPresentation::Conflict;}
    const auto M=Montage.Publish(Anim,Asset,Serial,Clip,Kind,Weight,LastRange);
    if(M!=EClipPublish::Published){
        // The failed publication consumed Serial. Invalidate this exact lease
        // synchronously rather than fabricating a newer serial for cleanup.
        Warp.ResetOwned(Lease);Lease={};CurrentWarp.Reset();
        Montage.Release();LastRange={};return EActionPresentation::Conflict;
    }
    LastIK.Targets=D.anchors;LastIK.Mask=D.resolved;LastIK.Weight=Weight;
    return EActionPresentation::Published;
}
EActionPresentation FNativeActionPresentation::PublishRestored(UAnimInstance* Anim,UAnimMontage* Asset,
    UMotionWarpingComponent* Warping,uint64 Serial,const ActionState& State,const View& V,
    const Provider& Provider,SampleKind Kind,float Weight,const FVector& Origin,TConstArrayView<FWarpBinding> Bindings){
    if(!IsInGameThread())return EActionPresentation::Invalid;
    if(!Serial||Serial<=LastSerial)return EActionPresentation::Stale;
    ActionStep Step;
    Step.next=State;
    const auto& T=State.ticket;
    // The restored admission tick originally resolved every required role.
    // Later ticks resolve only this phase. Reproduce that exact policy.
    if(T.active&&!State.suspended&&T.plan.valid()&&T.plan.scope==V.scope&&
       V.coherent&&V.receipt&&T.lastTick==V.tick&&V.tick>=T.plan.startTick&&
       V.tick<T.plan.expiresTick&&unsigned(T.phase)<PhaseCount&&
       T.held==T.plan.grips[unsigned(T.phase)]&&visible(State.clip.phase)&&
       matchingClip(State.definition,T.plan,State.clip,V)){
        uint8 Mask=T.plan.required[unsigned(T.phase)];
        if(V.tick==T.plan.startTick)for(auto M:T.plan.required)Mask|=M;
        Step.decision.next=T;
        Step.decision.reason=evaluate(T.plan,T.phase,Mask,V,Provider,Step.decision.anchors);
        if(Step.decision.reason==Reason::None){
            Step.decision.outcome=Outcome::Proceed;Step.decision.resolved=Mask;
            Step.status=ActionStatus::Ready;Step.recover=false;
        }
    }
    // Invalid/missing history, inactive or released state clears visual
    // ownership; no stale target reuse and no mutation of physics.
    return Publish(Anim,Asset,Warping,Serial,Step,V,Kind,Weight,Origin,Bindings);
}
}
