#include "Traversal/NativeActionAdapter.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "MotionWarpingComponent.h"

namespace pwg::traversal {
FNativeActionStep AdvanceNativeAction(const ActionState& Old,const View& V,Phase PhaseIntent,
    bool Finish,const ClipSample& Clip,const Provider& Provider,UAnimMontage* Asset,
    const FHistoricalWarpClock& Clock,const FMoverTickStartData& Start,const FMoverTimeStep& Time,
    const FVector& Origin,const FTransform& Visual,TConstArrayView<FWarpBinding> Bindings,
    UMoverBlackboard& Blackboard,bool NoMotionTransition){
    FNativeActionStep Out;
    Out.Action=advanceAction(Old,V,PhaseIntent,Finish,Clip,Provider,
        [&](const ClipSample& From,const ClipSample& To,const Decision& D,Vec2& Relative){
            Out.Root=EvaluateNativeRootStep(Asset,float(From.position),float(To.position),D,V,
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
}
