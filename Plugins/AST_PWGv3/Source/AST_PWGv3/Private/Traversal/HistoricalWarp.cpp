#include "Traversal/HistoricalWarp.h"
#include "DefaultMovementSet/LayeredMoves/AnimRootMotionWarpingTypes.h"
#include "MoveLibrary/MoverBlackboard.h"
#include "MoverSimulationTypes.h"
#include "Misc/ScopeExit.h"
namespace pwg::traversal {
EHistoricalWarpResult WithHistoricalWarpTargets(
    const Scope& ExpectedScope,uint64 ExpectedSequence,const Decision& D,const View& V,
    const FHistoricalWarpClock& Clock,const FMoverTimeStep& TimeStep,const FVector& Origin,
    const FTransform& VisualRelativeTransform,TConstArrayView<FWarpBinding> Bindings,
    TConstArrayView<FName> RequiredNames,UMoverBlackboard& Blackboard,TFunctionRef<bool()> Evaluate) {
    if(!ExpectedScope.valid() || !ExpectedSequence || !(V.scope==ExpectedScope) ||
       !(D.next.plan.scope==ExpectedScope) || D.next.plan.sequence!=ExpectedSequence)
        return EHistoricalWarpResult::Invalid;
    if(Clock.DomainTick!=V.tick || Clock.ServerFrame==INDEX_NONE || Clock.ServerFrame!=TimeStep.ServerFrame ||
       !FMath::IsFinite(Clock.BaseSimTimeMs) || !FMath::IsFinite(Clock.StepMs) || Clock.StepMs<=0 ||
       Clock.BaseSimTimeMs!=double(TimeStep.BaseSimTimeMs) || Clock.StepMs!=double(TimeStep.StepMs))
        return EHistoricalWarpResult::WrongClock;
    if(D.outcome==Outcome::AwaitView || D.outcome==Outcome::Abort || D.outcome==Outcome::Complete)
        return EHistoricalWarpResult::Suspended;
    if(D.outcome!=Outcome::Proceed || !D.next.active || !D.next.plan.valid() ||
       !V.coherent || !V.receipt || D.next.lastTick!=V.tick || D.next.plan.profile!=V.profile ||
       Origin.ContainsNaN() || VisualRelativeTransform.ContainsNaN() ||
       !VisualRelativeTransform.GetRotation().IsNormalized() ||
       VisualRelativeTransform.GetScale3D().GetAbsMin()<=UE_SMALL_NUMBER ||
       Bindings.Num()>int32(RoleCount) || RequiredNames.Num()>int32(RoleCount) || (D.resolved&0xf0))
        return EHistoricalWarpResult::Invalid;
    TArray<FMoverResolvedWarpTarget> Targets;
    for(int32 I=0;I<Bindings.Num();++I) {
        const auto& B=Bindings[I];const unsigned R=unsigned(B.SourceRole);
        if(B.Name.IsNone() || R>=RoleCount || !(D.resolved&(1u<<R)) || !D.anchors[R].valid() ||
           B.Offset.ContainsNaN() || B.Offset.Y!=0 || B.Rotation.ContainsNaN() || !B.Rotation.IsNormalized())
            return EHistoricalWarpResult::Invalid;
        for(int32 J=0;J<I;++J) if(Bindings[J].Name==B.Name) return EHistoricalWarpResult::Invalid;
        const auto& A=D.anchors[R]; const FVector Position=Origin+FVector(A.x,0,A.z)+B.Offset;
        if(Position.ContainsNaN()) return EHistoricalWarpResult::Invalid;
        FMoverResolvedWarpTarget T;T.Name=B.Name;T.Location=Position;T.Rotation=B.Rotation;Targets.Add(T);
    }
    for(FName Name:RequiredNames)
        if(Name.IsNone() || !Targets.ContainsByPredicate([Name](const FMoverResolvedWarpTarget& T){return T.Name==Name;}))
            return EHistoricalWarpResult::Invalid;
    // Blackboard is scratch, not authoritative history. Temporarily replace BOTH values,
    // including an empty target list. Restore absent-vs-present state exactly for other features.
    const FName TargetKey=AnimRootMotionBlackboard::LastResolvedMotionWarpTargets;
    const FName VisualKey=AnimRootMotionBlackboard::LastPrimaryVisualComponentRelativeTransform;
    TArray<FMoverResolvedWarpTarget> PreviousTargets; FTransform PreviousVisual;
    const bool HadTargets=Blackboard.TryGet(TargetKey,PreviousTargets);
    const bool HadVisual=Blackboard.TryGet(VisualKey,PreviousVisual);
    Blackboard.Set(TargetKey,Targets);Blackboard.Set(VisualKey,VisualRelativeTransform);
    ON_SCOPE_EXIT {
        if(HadTargets) Blackboard.Set(TargetKey,PreviousTargets); else Blackboard.Invalidate(TargetKey);
        if(HadVisual) Blackboard.Set(VisualKey,PreviousVisual); else Blackboard.Invalidate(VisualKey);
    };
    return Evaluate()?EHistoricalWarpResult::Evaluated:EHistoricalWarpResult::ConsumerRejected;
}
}
