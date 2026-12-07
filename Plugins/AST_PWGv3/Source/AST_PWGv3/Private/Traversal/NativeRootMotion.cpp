#include "Traversal/NativeRootMotion.h"
#include "Animation/AnimMontage.h"
#include "DefaultMovementSet/LayeredMoves/AnimRootMotionLayeredMove.h"
#include "MoverSimulationTypes.h"
#include "MoverTypes.h"
#include "MotionWarpingComponent.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier_SkewWarp.h"
#include "UObject/UnrealType.h"
#include "UObject/StructOnScope.h"

namespace pwg::traversal {
FRootStepResult EvaluateNativeRootStep(UAnimMontage* Montage,float From,float To,
    const Decision& D,const View& V,const FHistoricalWarpClock& Clock,
    const FMoverTickStartData& Start,const FMoverTimeStep& Time,
    const FVector& Origin,const FTransform& Visual,TConstArrayView<FWarpBinding> Bindings,
    UMoverBlackboard& Blackboard){
    FRootStepResult Result;
    // Unknown/aborted decisions never reach native extraction, even on a failed begin.
    if(D.outcome==Outcome::AwaitView||D.outcome==Outcome::Abort||D.outcome==Outcome::Complete){
        Result.Status=ERootStep::Suspended;return Result;
    }
    if(!IsInGameThread()||!IsValid(Montage)||!FMath::IsFinite(From)||!FMath::IsFinite(To)||
       From<0||To<From||To>Montage->GetPlayLength()||!FMath::IsFinite(Montage->RateScale)||
       Montage->RateScale<=0||!FMath::IsFinite(double(Time.StepMs))||Time.StepMs<=0||
       !FMath::IsFinite(Clock.DomainStepSeconds)||Clock.DomainStepSeconds<=0)return Result;
    // Engine's sim-driven path is currently translation-skew only. Reject the
    // native settings it silently ignores, rather than altering AST semantics.
    TArray<FMotionWarpingWindowData> Windows;
    UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Montage,Windows);
    TArray<FName> Required;
    for(const auto& W:Windows){
        if(From>=W.EndTime||To<=W.StartTime)continue;
        const auto* M=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
        auto Unsupported=[&](FName Property){Result.Status=ERootStep::UnsupportedWarp;Result.UnsupportedProperty=Property;
            if(M)Result.WarpTarget=M->WarpTargetName;return Result;};
        if(!M||M->GetClass()!=URootMotionModifier_SkewWarp::StaticClass())return Unsupported(TEXT("ModifierClass"));
        if(!M->bWarpTranslation)return Unsupported(TEXT("bWarpTranslation"));
        if(M->bWarpRotation)return Unsupported(TEXT("bWarpRotation"));
        if(M->bIgnoreZAxis)return Unsupported(TEXT("bIgnoreZAxis"));
        if(M->bWarpToFeetLocation)return Unsupported(TEXT("bWarpToFeetLocation"));
        if(M->bSubtractRemainingRootMotion)return Unsupported(TEXT("bSubtractRemainingRootMotion"));
        if(M->WarpPointAnimProvider!=EWarpPointAnimProvider::None)return Unsupported(TEXT("WarpPointAnimProvider"));
        const auto* Clamp=FindFProperty<FFloatProperty>(M->GetClass(),TEXT("MaxSpeedClampRatio"));
        if(!Clamp||Clamp->GetPropertyValue_InContainer(M)!=0)return Unsupported(TEXT("MaxSpeedClampRatio"));
        if(M->WarpTargetName.IsNone())return Unsupported(TEXT("WarpTargetName"));
        // Native skew-warp adds eased translation when the asset has none;
        // the Mover path skips it. Do not silently use the latter behavior.
        const auto Total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Montage,From,W.EndTime);
        if(Total.GetTranslation().IsNearlyZero())return Unsupported(TEXT("ZeroTranslationWindow"));
        Required.AddUnique(M->WarpTargetName);
    }
    for(FName Name:Required)if(!Bindings.ContainsByPredicate([Name](const FWarpBinding& B){return B.Name==Name;})){
        Result.Status=ERootStep::MissingTarget;Result.WarpTarget=Name;return Result;
    }
    FProposedMove Move;
    const auto Status=WithHistoricalWarpTargets(V.scope,D.next.plan.sequence,D,V,Clock,Time,Origin,Visual,
        Bindings,Required,Blackboard,[&]{
            if(From==To)return true; // hold pose: no extraction, explicit zero requested velocity
            // Construct through engine-owned UScriptStruct operations. Direct C++
            // construction emits a vtable reference to non-exported OnStart_Async
            // in UE5.8.1. No engine patch or locally redefined engine symbol.
            FStructOnScope Storage(FLayeredMove_AnimRootMotion_SimDriven::StaticStruct());
            auto& Evaluator=*reinterpret_cast<FLayeredMove_AnimRootMotion_SimDriven*>(Storage.GetStructMemory());
            Evaluator.StartMoverTime=Time.ToStartTime();
            Evaluator.DurationMs=-1.f;
            Evaluator.MontageState.Montage=Montage;
            Evaluator.MontageState.StartingMontagePosition=From;
            Evaluator.MontageState.PlayRate=(To-From)/(float(Time.StepMs)*.001f*Montage->RateScale);
            Evaluator.MontageState.bEnableAutoBlendOut=false;
            if(!FMath::IsFinite(Evaluator.MontageState.PlayRate))return false;
            return Evaluator.GenerateMove_Async(Start,Time,&Blackboard,Move);
        });
    if(Status==EHistoricalWarpResult::Suspended){Result.Status=ERootStep::Suspended;return Result;}
    if(Status!=EHistoricalWarpResult::Evaluated){Result.Status=ERootStep::EvaluatorRejected;return Result;}
    if(Move.LinearVelocity.ContainsNaN()||FMath::Abs(Move.LinearVelocity.Y)>.01)return Result;
    // Mover converted displacement using its integer StepMs. The solver's actual
    // rational tick may differ (16ms != 1/60s); recover displacement, then /h.
    const double Ratio=double(Time.StepMs)*.001/Clock.DomainStepSeconds;
    Result.Velocity={Move.LinearVelocity.X*Ratio,Move.LinearVelocity.Z*Ratio};
    if(!Result.Velocity.finite())return FRootStepResult{};
    Result.Status=ERootStep::Evaluated;return Result;
}
}
