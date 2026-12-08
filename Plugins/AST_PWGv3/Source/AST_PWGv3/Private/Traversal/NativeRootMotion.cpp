#include "Traversal/NativeRootMotion.h"
#include "Traversal/NativeAstAirSelection.h"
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

FRootStepResult EvaluateNativeAstAirRootStep(UAnimMontage* Montage,float From,float To,
    const Decision& D,const View& V,const FHistoricalWarpClock& Clock,
    const FMoverTickStartData& Start,const FMoverTimeStep& Time,
    const FVector& Origin,const FNativeAstAirWarpProfile& Profile,TConstArrayView<FWarpBinding> Bindings,
    UMoverBlackboard& Blackboard){
    FRootStepResult R;
    const bool Trace57=IsValid(Montage)&&Montage->GetName()==TEXT("BracedtoFreehang_HopUp_Montage");
    auto Deny=[&](const TCHAR* Why,double A=0.,double B=0.){
        if(Trace57)UE_LOG(LogTemp,Display,TEXT("GP040_HOP57_ROOT_DETAIL reason=%s from=%.8f to=%.8f a=%.8f b=%.8f"),Why,From,To,A,B);
        return false;
    };
    if(D.outcome==Outcome::AwaitView||D.outcome==Outcome::Abort||D.outcome==Outcome::Complete){
        R.Status=ERootStep::Suspended;return R;
    }
    auto Valid=[](const FTransform& T){
        return !T.ContainsNaN()&&T.GetRotation().IsNormalized()&&T.GetScale3D().Equals(FVector::OneVector,1.e-5);
    };
    if(!IsInGameThread()||!IsValid(Montage)||!FMath::IsFinite(From)||!FMath::IsFinite(To)||
       From<0||To<From||To>Montage->GetPlayLength()||Profile.Length!=Montage->GetPlayLength()||
       Profile.RateScale!=Montage->RateScale||!FMath::IsFinite(Profile.RateScale)||Profile.RateScale<=0||
       !FMath::IsFinite(Profile.RotationTimeMultiplier)||Profile.RotationTimeMultiplier<=0||
       Profile.AdditionalRotation.ContainsNaN()||!Profile.AdditionalRotation.IsNormalized()||
       !Valid(Profile.RootRelativeToAttach)||!Valid(Profile.VisualRelative)||
       !Profile.FrontWarpOffset.Equals(FVector(0,0,.5),1.e-5)||
       !FMath::IsFinite(Clock.DomainStepSeconds)||Clock.DomainStepSeconds<=0||
       !FMath::IsFinite(double(Time.StepMs))||Time.StepMs<=0)return R;
    // Only the two original Lower Drop assets may use this separate
    // diagnostic projection. Existing Catch/Hop/HangUp paths are unchanged.
    if(Profile.bPlanarLowerDrop){
        const FString Path=Montage->GetPathName();
        if(Profile.bPlanarHangUp||Profile.bPlanarBackHop||
           (Path!=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/ToClimb/BracedDropDownToIdle_Montage.BracedDropDownToIdle_Montage")&&
            Path!=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/ToClimb/FreehangDropDownToIdle_Montage.FreehangDropDownToIdle_Montage")))return R;
    }
    if(Profile.bPlanarBackHop){
        if(Profile.bPlanarHangUp||Profile.bPlanarLowerDrop)return R;
        bool Exact=false;for(uint64 Type=80;Type<=83;++Type)Exact|=NativeAstBackHopMontage(Montage,Type);
        if(!Exact)return R;
    }
    if(Profile.bPlanarVerticalRun){
        if(Profile.bPlanarHangUp||Profile.bPlanarLowerDrop||Profile.bPlanarBackHop||
           FMath::Abs(Profile.RootRelativeToAttach.GetLocation().Y)>3.2)return R;
        bool Exact=false;for(uint64 Type=84;Type<=87;++Type)Exact|=NativeAstVerticalRunMontage(Montage,Type);
        if(!Exact)return R;
    }
    const bool ProjectPlanar=Profile.bPlanarHangUp||Profile.bPlanarLowerDrop||Profile.bPlanarBackHop||Profile.bPlanarVerticalRun;
    const auto* Sync=Start.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    if(!Sync)return R;
    const FTransform Actor(Sync->GetOrientation_WorldSpace().Quaternion(),Sync->GetLocation_WorldSpace());
    if(!Valid(Actor)||FMath::Abs(Actor.GetLocation().Y-Origin.Y)>.1||!Actor.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4))return R;
    TArray<FMotionWarpingWindowData> Windows;
    UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Montage,Windows);
    if(Windows.Num()!=1)return R;
    const auto& W=Windows[0];
    const auto* M=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
    const auto* Clamp=M?FindFProperty<FFloatProperty>(M->GetClass(),TEXT("MaxSpeedClampRatio")):nullptr;
    if(!M||M->GetClass()!=URootMotionModifier_SkewWarp::StaticClass()||
       M->WarpTargetName!=TEXT("FrontLedge")||!M->bWarpTranslation||!M->bWarpRotation||
       M->bIgnoreZAxis||!M->bWarpToFeetLocation||M->bSubtractRemainingRootMotion||
       M->WarpPointAnimProvider!=EWarpPointAnimProvider::Bone||M->WarpPointAnimBoneName!=TEXT("attach")||
       M->RotationType!=EMotionWarpRotationType::Default||M->RotationMethod!=EMotionWarpRotationMethod::Slerp||
       M->WarpRotationTimeMultiplier!=Profile.RotationTimeMultiplier||
       !M->AdditionalRotationOffset.Quaternion().Equals(Profile.AdditionalRotation,1.e-5)||
       !Clamp||Clamp->GetPropertyValue_InContainer(M)!=0||
       W.StartTime!=Profile.WindowStart||W.EndTime!=Profile.WindowEnd||
       !(W.StartTime>=0&&W.EndTime>W.StartTime&&W.EndTime<=Profile.Length)){
        R.Status=ERootStep::UnsupportedWarp;R.UnsupportedProperty=TEXT("AuthoredCatchProfile");return R;
    }
    const auto* B=Bindings.FindByPredicate([](const FWarpBinding& X){return X.Name==TEXT("FrontLedge");});
    if(!B||B->SourceRole!=Role::Front||!B->Offset.Equals(Profile.FrontWarpOffset,1.e-5)){
        R.Status=ERootStep::MissingTarget;R.WarpTarget=TEXT("FrontLedge");return R;
    }
    const TArray<FName> Names{FName(TEXT("FrontLedge"))};
    const auto Status=WithHistoricalWarpTargets(V.scope,D.next.plan.sequence,D,V,Clock,Time,Origin,
        Profile.VisualRelative,Bindings,Names,Blackboard,[&]{
            const auto& A=D.anchors[unsigned(Role::Front)];
            FTransform Target=Profile.RootRelativeToAttach*
                FTransform(B->Rotation,Origin+FVector(A.x,0,A.z)+B->Offset);
            if(!Valid(Target))return Deny(TEXT("target"));
            // Do the projection before skew, not by accumulating an
            // impossible lateral target every fixed tick. Only the trusted
            // 25/26 catalogue sets this explicit profile bit.
            if(ProjectPlanar){
                const auto P=Target.GetLocation();
                if(FMath::Abs(P.Y-Origin.Y)>(Profile.bPlanarLowerDrop?1.:Profile.bPlanarVerticalRun?3.2:15.))return false;
                Target.SetLocation(FVector(P.X,Origin.Y,P.Z));
            }
            FTransform Current=Actor;
            double Discarded=0.;
            // Each interval is integrated from the historical actor and fixed
            // visual/feet offset. Split at window boundaries: pre/post native
            // root motion is not skewed and is never counted twice.
            auto Advance=[&](float F,float T,bool Warp){
                if(F==T)return true;
                const FTransform Mesh=Profile.VisualRelative*Current;
                FTransform Delta=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Montage,F,T);
                if(!Valid(Delta))return Deny(TEXT("delta"));
                auto Project=[&](FTransform& Motion){
                    if(!ProjectPlanar)return;
                    auto World=Mesh.TransformVectorNoScale(Motion.GetTranslation());
                    World.Y=0.;
                    Motion.SetTranslation(Mesh.InverseTransformVectorNoScale(World));
                };
                if(ProjectPlanar)Discarded+=Mesh.TransformVectorNoScale(Delta.GetTranslation()).Y;
                Project(Delta);
                if(Warp){
                    auto Total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Montage,F,W.EndTime);
                    auto Whole=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Montage,W.StartTime,W.EndTime);
                    if(!Valid(Total)||!Valid(Whole))return Deny(TEXT("total"));
                    Project(Total);Project(Whole);
                    if(Whole.GetTranslation().IsNearlyZero(2.e-4))return Deny(TEXT("whole_zero"));
                    if(!Delta.GetTranslation().IsNearlyZero(2.e-4)){
                        if(Total.GetTranslation().IsNearlyZero(2.e-4))return Deny(TEXT("remaining_zero"),Total.GetTranslation().Size(),Delta.GetTranslation().Size());
                        Delta.SetTranslation(URootMotionModifier_SkewWarp::WarpTranslation(FTransform::Identity,
                            Delta.GetTranslation(),Total.GetTranslation(),Mesh.InverseTransformPositionNoScale(Target.GetLocation())));
                    }
                    // Native default Slerp: time ratio is animation time,
                    // already includes the actual montage rate. Feet-space
                    // rotation uses the captured visual rotation offset.
                    const auto Base=Profile.VisualRelative.GetRotation();
                    const auto TargetRot=Mesh.GetRotation().Inverse()*
                        (Profile.AdditionalRotation*Target.GetRotation()*Base);
                    const double Alpha=FMath::Clamp(double(T-F)/((W.EndTime-F)*Profile.RotationTimeMultiplier),0.,1.);
                    const FQuat Remaining=Total.GetRotation();
                    const FQuat Correction=FQuat::Slerp(Remaining,TargetRot,Alpha)*Remaining.Inverse();
                    Delta.SetRotation((Correction*Delta.GetRotation()).GetNormalized());
                }
                if(!Valid(Delta))return Deny(TEXT("delta"));
                const auto ActorToMesh=Current.GetRelativeTransform(Mesh);
                Current=ActorToMesh*(Delta*Mesh);
                if(ProjectPlanar){
                    const auto P=Current.GetLocation();Discarded+=P.Y-Origin.Y;
                    Current.SetLocation(FVector(P.X,Origin.Y,P.Z));
                }
                return Valid(Current);
            };
            const float Pre=FMath::Clamp(W.StartTime,From,To);
            const float End=FMath::Clamp(W.EndTime,Pre,To);
            if(!Advance(From,Pre,false)||!Advance(Pre,End,Pre>=W.StartTime&&Pre<W.EndTime)||
               !Advance(End,To,false))return false;
            const auto Delta=Current.GetLocation()-Actor.GetLocation();
            // The actual Catch clips have a ~0.2 cm sideways attach-bone
            // offset. Explicitly adapt this tiny mesh-authored lateral drift
            // to the X/Z solver (never move Y). Bound by the measured attach
            // lateral offset plus .05 cm numerical allowance, with an absolute
            // .5 cm per-tick cap. Reject arbitrary lateral targets/tilt.
            // Original row 57 crosses its warp end at 1.2x. CP314 measured
            // mirrored lateral displacement 0.571..0.5801 cm on that
            // split interval. The planar solver still receives X/Z only.
            // Keep the existing limit for all other assets and intervals.
            const bool Hop57Boundary=Montage->GetPathName()==TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Hop/BracedToFreehang/BracedtoFreehang_HopUp_Montage.BracedtoFreehang_HopUp_Montage")&&
                Profile.RateScale==double(1.2f)&&From<W.EndTime&&To>=W.EndTime;
            const double LateralBudget=Hop57Boundary?.60:FMath::Min(.5,FMath::Max(.1,FMath::Abs(Profile.RootRelativeToAttach.GetLocation().Y)+.05));
            if(FMath::Abs(Delta.Y)>LateralBudget||
               !Current.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4))return Deny(TEXT("lateral_or_up"),Delta.Y,LateralBudget);
            R.DiscardedLateralCm=ProjectPlanar?Discarded:Delta.Y;
            R.Velocity={Delta.X/Clock.DomainStepSeconds,Delta.Z/Clock.DomainStepSeconds};
            R.ActorRotation=Current.GetRotation();R.HasActorRotation=true;
            return R.Velocity.finite();
        });
    if(Status==EHistoricalWarpResult::Suspended){R.Status=ERootStep::Suspended;return R;}
    if(Status!=EHistoricalWarpResult::Evaluated){R={};R.Status=ERootStep::EvaluatorRejected;return R;}
    R.Status=ERootStep::Evaluated;return R;
}
}
