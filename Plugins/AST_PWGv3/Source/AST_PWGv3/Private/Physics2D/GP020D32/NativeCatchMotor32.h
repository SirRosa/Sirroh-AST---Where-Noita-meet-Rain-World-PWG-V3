#pragma once
#include "Physics2D/GP020D32/World32.h"
#include "Traversal/NativeAstAirSelection.h"
#include "Traversal/NativeActionAdapter.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "Traversal/NativeVaultMeasure.h"
#include "MoverSimulationTypes.h"
#include "Math/RotationMatrix.h"
#include "Animation/AnimMontage.h"

namespace d32::catchmotor {
// A completed VaultToBraced clip is not evidence that the final foothold
// survived. Only its exact admitted rear contour and the current solid
// foot probe may supply Braced style to the existing consumers. No new
// admission, source conversion, offset, or physics writer.
inline std::optional<pwg::traversal::Anchor> Vault5TerminalBraced32(
    const pwg::traversal::ActionState& s,const pwg::traversal::BoundFieldTraversal& field,
    const pwg::traversal::TerrainTargetDescriptor& rear,const pwg::traversal::CapsuleProfile& cap,int side){
    namespace T=pwg::traversal;
    const auto& v=field.view();const auto& p=s.ticket.plan;
    if(!canonicalVault5Terminal(s)||!cap.valid()||cap.radiusCm!=30.||cap.halfHeightCm!=86.||
       cap.revision!=v.profile||!v.coherent||v.scope!=p.scope||v.tick!=s.ticket.lastTick||
       (side!=-1&&side!=1)||s.definition.id!=10+uint64(side>0)||
       T::vaultOutwardSide(rear)!=side||p.targets[0].bundle!=v.receipt)return {};
    const auto ref=field.localRef(rear);const auto a=field.resolve(rear);
    if(!ref||!sameRef(*ref,p.targets[0])||a.status!=T::Availability::Valid||
       !T::sameView(a.tick,a.receipt,v)||!a.anchor.valid()||a.anchor.nx!=0.||a.anchor.nz!=1.||
       a.anchor.vx!=0.||a.anchor.vz!=0.||field.convexGripCorner(rear,side)!=T::LedgeStatus::Ready||
       field.geometry().interior({a.anchor.x-side,a.anchor.z-cap.halfHeightCm},v)!=T::Interior::Solid)return {};
    return a.anchor;
}
// Validate the immutable selected range before acknowledging its dependency.
// The actual geometry witness remains a separate start-frame requirement.
// Only Hop tightens the existing selection boundary; other actions retain
// their previous admission rules.
inline bool ResolveCatchStart32(uint64 Section,double Position,double Rate,
    const pwg::traversal::FNativeAstCatchDefinition& Def,pwg::traversal::FNativeAstAirSelection& Selection){
    namespace T=pwg::traversal;
    if(!Section||Section>INT32_MAX||!std::isfinite(Position)||Position<0||Rate!=1.||
       Position>Def.Definition.length)return false;
    auto* Asset=Def.Candidate.Montage.Get();
    if(!Asset||Position>Asset->GetPlayLength())return false;
    if((T::nativeExplicitSuccessorAsset(Def.Definition.asset)||T::NativeAstLowerDropAsset(Def.Definition.asset))&&
       (!std::isfinite(Def.Warp.WindowStart)||!std::isfinite(Def.Warp.WindowEnd)||
        Def.Warp.WindowStart<0||Def.Warp.WindowEnd<=Def.Warp.WindowStart||
        Def.Warp.WindowEnd>Def.Definition.length||Def.Warp.RateScale!=T::nativeHopRateScale(Def.Definition.asset)||
        Position>=Def.Warp.WindowEnd))return false;
    if(Def.VerticalSuccess&&(Position<Def.VerticalSuccess->BranchStart||Position>Def.VerticalSuccess->BranchEnd))return false;
    const auto Actual=Asset->GetSectionIndexFromPosition(float(Position));
    if(Actual==INDEX_NONE||uint64(Actual)+1!=Section)return false;
    Selection={};Selection.Montage=Asset;Selection.StartTime=Position;
    Selection.Section=Section;Selection.Rate=Rate;
    Selection.ParkourType=Def.Candidate.ParkourType;Selection.ClimbStyle=Def.Candidate.ClimbStyle;
    Selection.InState=Def.Candidate.InState;Selection.OutState=Def.Candidate.OutState;
    return true;
}
// Shared forward/replay evaluator for an already admitted Catch state.
// All geometry/pose/definition and the scratch blackboard belong to the
// caller's exact restored or authoritative frame; no live animation reads.
inline pwg::traversal::ActionStep ContinueCatch32(const pwg::traversal::ActionState& Old,
    const pwg::traversal::FNativeAstCatchDefinition& Definition,const d32::Pose& Pose,
    pwg::traversal::Vec2 Hang,const pwg::traversal::View& View,
    const pwg::traversal::Provider& Provider,const FSimulationTickParams& Params,
    UAnimMontage* Asset,UMoverBlackboard& Scratch,pwg::traversal::Vec2 SupportVelocity={}){
    namespace T=pwg::traversal;
    const auto* Prior=&Old;
    const auto* Def=&Definition;
    auto* Blackboard=&Scratch;
    const uint64 Next=View.tick;
    const T::Vec2 Center{Pose.p.x,Pose.p.z};
    T::ActionStep Step;
    auto Clip=Prior->clip;Clip.simTick=Next;
    Clip.position=FMath::Min(Clip.length,Clip.position+Def->Warp.RateScale*Clip.rate/60.);
    // The authored FrontLedge attach-bone warping window is the
    // physical acquisition boundary, not the end of the montage.
    // Never enable the grip outside its existing acquisition limit.
    const double Error=std::hypot(Center.x-Hang.x,Center.z-Hang.z);
    const double ActualSpeed=std::hypot(Pose.v.x-SupportVelocity.x,Pose.v.z-SupportVelocity.z);
    const auto& Limits=Def->Definition.limits[1];
    // Conservative acceleration budget (one gravity) within the
    // existing three-body-weight force cap; allow for gravity and
    // discrete substeps. Acquire only when even the worst-direction
    // braking distance fits INSIDE the grip-loss radius.
    constexpr double BrakeCmS2=981.;
    constexpr double MarginCm=3.;
    const double StoppingDistance=ActualSpeed*ActualSpeed/(2*BrakeCmS2);
    const bool WarpDone=Prior->clip.position>=(T::NativeAstLedgeHopAsset(Def->Definition.asset)?Prior->clip.length:Def->Warp.WindowEnd);
    const auto Phase=Prior->ticket.phase==T::Phase::Attached||
        (WarpDone&&Error+StoppingDistance+MarginCm<=Limits.maxGripErrorCm)?
        T::Phase::Attached:T::Phase::Approach;
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock WarpClock{Next,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    // Evaluate from the already completed native solver pose, not
    // StartState (which may still be the prior frame's Mover pose).
    FMoverTickStartData Start=Params.StartState;
    auto& Sync=Start.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Def->OutwardSide,0,0)).ToQuat();
    FQuat Rotation=Facing;
    if(T::NativeAstBackHopAsset(Def->Definition.asset)){
        FTransform Authored;if(!T::NativeAstBackHopPoseAt(Asset,Def->Warp,Def->OutwardSide,Prior->clip.position,Authored))return {};
        Rotation=Authored.GetRotation();
    }
    Sync.SetTransforms_WorldSpace(FVector(Pose.p.x,0,Pose.p.z),Rotation.Rotator(),FVector(Pose.v.x,0,Pose.v.z),FVector::ZeroVector);
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def->Warp.FrontWarpOffset}};
    const auto Native=T::AdvanceNativeAction(*Prior,View,Phase,false,Clip,Provider,Asset,WarpClock,Start,Time,
        FVector::ZeroVector,Def->Warp.VisualRelative,Bindings,*Blackboard,false,&Def->Warp);
    Step=Native.Action;
    // Keep the original root-motion evaluator through the warp
    // window. After it, the physical motor follows the authored
    // final capsule target, not the uncorrected animation tail.
    // Use one feedback law only: solveDrive already applies grip
    // error correction for Attached; Supported needs that velocity
    // explicitly while acquiring. No change to grip error/force cap.
    if(Step.status==T::ActionStatus::Ready&&Step.drive.status==T::DriveStatus::Ready){
        auto& Drive=Step.drive.command;
        if(Phase==T::Phase::Attached)Drive.relativeVelocity={};
        else {
            // Preserve authored root direction before the end of the
            // warp, but bound its speed by the distance remaining
            // to the final physical center. Do not feed a late
            // unbrakeable animation impulse into the motor.
            if(WarpDone)Drive.relativeVelocity=(Hang-Center)*Limits.gripGainPerS;
            const double MaxApproach=FMath::Min(Limits.maxSpeedCmS,
                FMath::Sqrt(2*BrakeCmS2*Error));
            const double Requested=std::hypot(Drive.relativeVelocity.x,Drive.relativeVelocity.z);
            if(Requested>MaxApproach&&Requested>0)
                Drive.relativeVelocity=Drive.relativeVelocity*(MaxApproach/Requested);
        }
    }
    return Step;
}
// C18 frozen static Catch/Mantle approach witness. Same authored root
// evaluator and exact velocity/braking/clearance policy as ContinueCatch32.
// This proves a geometric route candidate, not future solver poses/forces
// or actual Attached. Diagnostic only; the live owner remains independent.
template<class ClearSegment>
bool CatchRootWitness32(const pwg::traversal::ActionStep& Start,const pwg::traversal::FNativeAstCatchDefinition& Def,
    const d32::Pose& Pose,const pwg::traversal::View& View,const FSimulationTickParams& Params,
    UAnimMontage* Asset,UMoverBlackboard& Scratch,pwg::traversal::Vec2 Front,pwg::traversal::Vec2 Hang,
    const pwg::traversal::ClearanceGeometry& Geometry,ClearSegment&& Clear){
    namespace T=pwg::traversal;
    const auto Type=Def.Definition.asset;
    const bool Ground=T::NativeAstGroundCatchAsset(Type);
    if((!Ground&&Type!=94&&Type!=95)||Start.status!=T::ActionStatus::Ready||
       Start.next.ticket.plan.predecessor||!Asset||Asset!=Def.Candidate.Montage.Get()||
       Start.next.definition.revision!=Def.Definition.revision||
       Start.next.ticket.phase!=T::Phase::Approach||View.tick>=Start.next.ticket.plan.expiresTick||
       !std::isfinite(Start.next.clip.rate)||Start.next.clip.rate<=0||
       !std::isfinite(Def.Warp.RateScale)||Def.Warp.RateScale<=0||
       !std::isfinite(Def.Warp.WindowEnd)||Def.Warp.WindowEnd>Start.next.clip.length||
       Start.next.clip.position>=Def.Warp.WindowEnd)return false;
    const T::CapsuleProfile Cap{View.profile,Def.RadiusCm,Def.HalfHeightCm,.01};
    T::Vec2 Pos{Pose.p.x,Pose.p.z};
    if(!Cap.valid()||!Pos.finite()||!Front.finite()||!Hang.finite()||
       std::hypot(Pos.x-Hang.x,Pos.z-Hang.z)>120.)return false;
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock Clock{View.tick,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Def.OutwardSide,0,0)).ToQuat();
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def.Warp.FrontWarpOffset}};
    const auto& Limits=Def.Definition.limits[1];
    if(!std::isfinite(Limits.maxSpeedCmS)||Limits.maxSpeedCmS<=0||
       !std::isfinite(Limits.gripGainPerS)||Limits.gripGainPerS<=0)return false;
    const uint64 Budget=std::min<uint64>(240,Start.next.ticket.plan.expiresTick-View.tick);
    uint64 Intervals=0;
    auto advance=[&](T::Vec2 V){
        if(!V.finite()||++Intervals>Budget)return false;
        const double Error=std::hypot(Pos.x-Hang.x,Pos.z-Hang.z);
        const double Speed=std::hypot(V.x,V.z);
        const double MaxApproach=std::min(Limits.maxSpeedCmS,std::sqrt(2.*981.*Error));
        if(Speed>MaxApproach&&Speed>0.)V=V*(MaxApproach/Speed);
        auto Delta=V*(1./60.);
        if(Ground){
            const auto C=T::constrainGroundApproach(View,Cap,Geometry,Pos,Delta,Front,Def.OutwardSide,false,Type==3||Type==4);
            if(C.status!=T::Availability::Valid)return false;
            Delta=C.delta;
        }
        if(!Clear(Pos,Pos+Delta))return false;
        Pos=Pos+Delta;return true;
    };
    // ContinueCatch32 uses authored root while the previous clip time is
    // inside its acquisition window; include the interval crossing its end.
    for(float From=float(Start.next.clip.position);From<float(Def.Warp.WindowEnd);){
        const float To=FMath::Min(float(Start.next.clip.length),From+float(Def.Warp.RateScale*Start.next.clip.rate/60.));
        if(To<=From)return false;
        FMoverTickStartData Input=Params.StartState;
        auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        Sync.SetTransforms_WorldSpace(FVector(Pos.x,0,Pos.z),Facing.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        const auto Root=T::EvaluateNativeAstAirRootStep(Asset,From,To,Start.decision,View,Clock,Input,Time,
            FVector::ZeroVector,Def.Warp,Bindings,Scratch);
        if(Root.Status!=T::ERootStep::Evaluated||!Root.HasActorRotation||!advance(Root.Velocity))return false;
        From=To;
    }
    // Same bounded target feedback used after the warp window. Geometric
    // endpoint only: do not mint a real grip/contact, force or action state.
    while(std::hypot(Pos.x-Hang.x,Pos.z-Hang.z)>=5.){
        const auto Error=std::hypot(Pos.x-Hang.x,Pos.z-Hang.z);
        if(!advance((Hang-Pos)*Limits.gripGainPerS)||std::hypot(Pos.x-Hang.x,Pos.z-Hang.z)>=Error)return false;
    }
    return Intervals&&Clear(Pos,Hang);
}
// Ground Lower Drop uses the same fixed-step action owner, but its original
// animation turns outward-to-inward. Reconstruct the authored yaw from the
// immutable clip on both authority and replay, not an unsynchronized actor.
inline pwg::traversal::ActionStep ContinueLowerDrop32(const pwg::traversal::ActionState& Old,
    const pwg::traversal::FNativeAstCatchDefinition& Def,const d32::Pose& Pose,
    pwg::traversal::Vec2 Front,const pwg::traversal::View& View,
    const pwg::traversal::Provider& Provider,const pwg::traversal::ClearanceGeometry& Geometry,
    const FSimulationTickParams& Params,UAnimMontage* Asset,UMoverBlackboard& Scratch){
    namespace T=pwg::traversal;
    if(!T::NativeAstLowerDropAsset(Def.Definition.asset)||!Def.Warp.bPlanarLowerDrop||
       Old.definition.revision!=Def.Definition.revision||Old.ticket.plan.predecessor||
       !Asset||Asset!=Def.Candidate.Montage.Get())return {};
    const T::Vec2 Center{Pose.p.x,Pose.p.z},Hang=Front+Def.Definition.gripOffsets[1];
    const auto& Limits=Def.Definition.limits[1];
    const double Error=std::hypot(Center.x-Hang.x,Center.z-Hang.z),Speed=std::hypot(Pose.v.x,Pose.v.z);
    constexpr double BrakeCmS2=981.;
    auto Clip=Old.clip;Clip.simTick=View.tick;
    Clip.position=FMath::Min(Clip.length,Clip.position+Def.Warp.RateScale*Clip.rate/60.);
    const bool Done=Old.clip.position>=Old.clip.length;
    const auto Phase=Old.ticket.phase==T::Phase::Attached||
        (Done&&Error+Speed*Speed/(2*BrakeCmS2)+3.<=Limits.maxGripErrorCm)?T::Phase::Attached:T::Phase::Approach;
    FTransform Authored;
    if(!T::NativeAstLowerDropPoseAt(Asset,Def.Warp,Def.OutwardSide,Old.clip.position,Authored))return {};
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock Clock{View.tick,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    FMoverTickStartData Input=Params.StartState;
    auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
    Sync.SetTransforms_WorldSpace(FVector(Center.x,0,Center.z),Authored.Rotator(),FVector(Pose.v.x,0,Pose.v.z),FVector::ZeroVector);
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Def.OutwardSide,0,0)).ToQuat();
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def.Warp.FrontWarpOffset}};
    auto Step=T::AdvanceNativeAction(Old,View,Phase,false,Clip,Provider,Asset,Clock,Input,Time,
        FVector::ZeroVector,Def.Warp.VisualRelative,Bindings,Scratch,false,&Def.Warp).Action;
    if(Step.status!=T::ActionStatus::Ready||Step.drive.status!=T::DriveStatus::Ready)return Step;
    auto& Drive=Step.drive.command;
    if(Phase==T::Phase::Attached)Drive.relativeVelocity={};
    else {
        if(Done)Drive.relativeVelocity=(Hang-Center)*Limits.gripGainPerS;
        const double MaxApproach=FMath::Min(Limits.maxSpeedCmS,FMath::Sqrt(2*BrakeCmS2*Error));
        const double Requested=std::hypot(Drive.relativeVelocity.x,Drive.relativeVelocity.z);
        if(Requested>MaxApproach&&Requested>0)Drive.relativeVelocity=Drive.relativeVelocity*(MaxApproach/Requested);
        const T::CapsuleProfile Capsule{View.profile,Def.RadiusCm,Def.HalfHeightCm,.01};
        const auto Clear=T::constrainLowerDrop(View,Capsule,Geometry,Center,Drive.relativeVelocity*(1./60.),Front,Def.OutwardSide);
        if(Clear.status!=T::Availability::Valid)return {};
        Drive.relativeVelocity=Clear.delta*60.;
    }
    return Step;
}
inline pwg::traversal::Vec2 CatchStepDestination32(const pwg::traversal::DriveCommand& Drive,
    pwg::traversal::Vec2 Hang,pwg::traversal::Vec2 Center){
    namespace T=pwg::traversal;
    auto Wanted=Drive.relativeVelocity;
    if(Drive.mode==T::DriveMode::Grip)Wanted=Wanted+(Hang-Center)*Drive.limits.gripGainPerS;
    const double WantedSpeed=std::hypot(Wanted.x,Wanted.z);
    const auto VIntent=Wanted*(WantedSpeed>Drive.limits.maxSpeedCmS?Drive.limits.maxSpeedCmS/WantedSpeed:1.);
    return Center+VIntent*(1./60);
}
// CP104: witness a selected remaining clip from the actual grounded
// capsule, not a synthetic authored initial transform. Frozen target and
// complete obstacle callback; no new solver state or published transform.
template<class ClearSegment>
bool LowerDropRootWitness32(const pwg::traversal::ActionStep& Start,const pwg::traversal::FNativeAstCatchDefinition& Def,
    const d32::Pose& Pose,const pwg::traversal::View& View,const FSimulationTickParams& Params,
    UAnimMontage* Asset,UMoverBlackboard& Scratch,pwg::traversal::Vec2 Front,
    const pwg::traversal::ClearanceGeometry& Geometry,ClearSegment&& Clear){
    namespace T=pwg::traversal;
    auto Deny=[&](const TCHAR* Gate,double At=0.,double X=0.,double Z=0.){
        UE_LOG(LogTemp,Display,TEXT("LOWER_DROP_WITNESS_DENY asset=%llu side=%d start=%.6f gate=%s at=%.6f x=%.6f z=%.6f"),
            (unsigned long long)Def.Definition.asset,Def.OutwardSide,Start.next.clip.position,Gate,At,X,Z);return false;
    };
    if(Start.status!=T::ActionStatus::Ready||!T::NativeAstLowerDropAsset(Def.Definition.asset)||
       !Def.Warp.bPlanarLowerDrop||!Asset||Asset!=Def.Candidate.Montage.Get()||
       Start.next.ticket.plan.predecessor||Start.next.clip.position>=Def.Warp.WindowEnd||
       Start.next.clip.rate!=1.||Def.Warp.RateScale!=1.)return Deny(TEXT("initial_contract"),int32(Start.status));
    const auto Side=Def.OutwardSide;
    const T::Vec2 Center{Pose.p.x,Pose.p.z},Hang=Front+Def.Definition.gripOffsets[1];
    if(!Center.finite()||!Front.finite()||Side*(Front.x-Center.x)<=0||
       std::abs(Center.z-Def.HalfHeightCm-Front.z)>5.)return Deny(TEXT("ground"),0.,Center.x,Center.z);
    FTransform Initial;
    if(!T::NativeAstLowerDropPoseAt(Asset,Def.Warp,Side,Start.next.clip.position,Initial))return Deny(TEXT("authored_initial"));
    // Pilot admits only a source close to the captured authored start.
    // These are conservative PWG admission bounds, not authored AST limits.
    if(std::hypot(Center.x-Front.x-Initial.GetLocation().X,Center.z-Front.z-Initial.GetLocation().Z)>15.)return Deny(TEXT("source_range"),0.,Center.x,Center.z);
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock Clock{View.tick,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def.Warp.FrontWarpOffset}};
    const T::CapsuleProfile Capsule{View.profile,Def.RadiusCm,Def.HalfHeightCm,.01};
    T::Vec2 Pos=Center;unsigned Intervals=0;
    for(float From=float(Start.next.clip.position);From<float(Start.next.clip.length);){
        const float To=FMath::Min(float(Start.next.clip.length),From+1.f/60.f);
        if(To<=From||++Intervals>120)return false;
        FTransform Authored;
        if(!T::NativeAstLowerDropPoseAt(Asset,Def.Warp,Side,From,Authored))return Deny(TEXT("authored_interval"),From);
        FMoverTickStartData Input=Params.StartState;
        auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        Sync.SetTransforms_WorldSpace(FVector(Pos.x,0,Pos.z),Authored.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        const auto Root=T::EvaluateNativeAstAirRootStep(Asset,From,To,Start.decision,View,Clock,Input,Time,
            FVector::ZeroVector,Def.Warp,Bindings,Scratch);
        if(Root.Status!=T::ERootStep::Evaluated||!Root.HasActorRotation||!Root.Velocity.finite())return Deny(TEXT("root"),From,int32(Root.Status),0.);
        auto Delta=Root.Velocity*(1./60.);
        const auto Error=std::hypot(Pos.x-Hang.x,Pos.z-Hang.z);
        const auto MaxStep=std::min(Def.Definition.limits[1].maxSpeedCmS,std::sqrt(2.*981.*Error))/60.;
        const auto Speed=std::hypot(Delta.x,Delta.z);
        if(Speed>MaxStep&&Speed>0)Delta=Delta*(MaxStep/Speed);
        const auto C=T::constrainLowerDrop(View,Capsule,Geometry,Pos,Delta,Front,Side);
        if(C.status!=T::Availability::Valid)return Deny(TEXT("terrain"),From,Pos.x,Pos.z);
        if(!Clear(Pos,Pos+C.delta))return Deny(TEXT("inventory"),From,Pos.x,Pos.z);
        Pos=Pos+C.delta;From=To;
    }
    // Same physical acquisition envelope as the actual motor. The
    // terminal correction is also an exact full-capsule sweep.
    // The verified CP102 motor continues its bounded supported feedback
    // after clip end until acquisition. Witness that same direction, speed
    // and capsule policy, not an instantaneous terminal teleport.
    const auto& Limits=Def.Definition.limits[1];
    unsigned Settle=0;
    while(std::hypot(Pos.x-Hang.x,Pos.z-Hang.z)>=5.){
        if(!Intervals||++Settle>60||Intervals+Settle>180)
            return Deny(TEXT("settle_budget"),Start.next.clip.length,Pos.x-Hang.x,Pos.z-Hang.z);
        auto Delta=(Hang-Pos)*(Limits.gripGainPerS/60.);
        const auto Error=std::hypot(Pos.x-Hang.x,Pos.z-Hang.z);
        const auto MaxStep=std::min(Limits.maxSpeedCmS,std::sqrt(2.*981.*Error))/60.;
        const auto Speed=std::hypot(Delta.x,Delta.z);
        if(Speed>MaxStep&&Speed>0)Delta=Delta*(MaxStep/Speed);
        const auto C=T::constrainLowerDrop(View,Capsule,Geometry,Pos,Delta,Front,Side);
        if(C.status!=T::Availability::Valid||!Clear(Pos,Pos+C.delta))
            return Deny(TEXT("settle_clearance"),Settle,Pos.x,Pos.z);
        const auto Next=Pos+C.delta;
        if(std::hypot(Next.x-Hang.x,Next.z-Hang.z)>=Error)
            return Deny(TEXT("settle_stalled"),Settle,Pos.x,Pos.z);
        Pos=Next;
    }
    if(!Intervals||!Clear(Pos,Hang))return Deny(TEXT("terminal_clearance"));
    return true;
}
// Geometric witness over the selected original montage's full remaining
// range, using the exact accepted static target and a frozen view. These
// are not simulated future ticks or published poses. Live motor remains
// the only writer and rechecks every fixed interval.
template<class ClearSegment>
bool HopRootWitness32(const pwg::traversal::ActionStep& Start,const pwg::traversal::FNativeAstCatchDefinition& Def,
    const d32::Pose& Pose,const pwg::traversal::View& View,const FSimulationTickParams& Params,
    UAnimMontage* Asset,UMoverBlackboard& Scratch,pwg::traversal::Vec2 Hang,ClearSegment&& Clear){
    namespace T=pwg::traversal;
    auto Deny=[&](const TCHAR* Why,double Position,T::Vec2 At){
        UE_LOG(LogTemp,Display,TEXT("GP040_HOP_ROOT_DENY type=%llu reason=%s clip=%.6f x=%.5f z=%.5f target=(%.5f,%.5f)"),
            (unsigned long long)Def.Definition.asset,Why,Position,At.x,At.z,Hang.x,Hang.z);
        return false;
    };
    if(Start.status!=T::ActionStatus::Ready||!T::nativeExplicitSuccessorAsset(Def.Definition.asset)||!Asset||
       Start.next.clip.position>=Start.next.clip.length||Start.next.clip.position>=Def.Warp.WindowEnd||
       Start.next.clip.rate!=1.||Def.Warp.RateScale!=T::nativeHopRateScale(Def.Definition.asset))return Deny(TEXT("start"),Start.next.clip.position,{Pose.p.x,Pose.p.z});
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock Clock{View.tick,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Def.OutwardSide,0,0)).ToQuat();
    FQuat Rot=Facing;
    FVector Pos(Pose.p.x,0,Pose.p.z);
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def.Warp.FrontWarpOffset}};
    unsigned Intervals=0;
    for(float From=float(Start.next.clip.position);From<float(Start.next.clip.length);){
        const float To=FMath::Min(float(Start.next.clip.length),From+float(Def.Warp.RateScale*Start.next.clip.rate/60.));
        if(To<=From||++Intervals>120)return Deny(TEXT("interval"),From,{Pos.X,Pos.Z});
        FMoverTickStartData Input=Params.StartState;
        auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        if(T::NativeAstBackHopAsset(Def.Definition.asset)){
            FTransform Authored;if(!T::NativeAstBackHopPoseAt(Asset,Def.Warp,Def.OutwardSide,From,Authored))return false;
            Rot=Authored.GetRotation();
        }
        Sync.SetTransforms_WorldSpace(Pos,Rot.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        const auto Root=T::EvaluateNativeAstAirRootStep(Asset,From,To,Start.decision,View,Clock,Input,Time,
            FVector::ZeroVector,Def.Warp,Bindings,Scratch);
        if(Root.Status!=T::ERootStep::Evaluated||!Root.HasActorRotation||!Root.Velocity.finite()){
            UE_LOG(LogTemp,Display,TEXT("GP040_HOP_ROOT_STATUS status=%d"),int32(Root.Status));
            return Deny(TEXT("root"),From,{Pos.X,Pos.Z});
        }
        const FVector Next=Pos+FVector(Root.Velocity.x/60.,0,Root.Velocity.z/60.);
        if(!Clear(T::Vec2{Pos.X,Pos.Z},T::Vec2{Next.X,Next.Z}))return Deny(TEXT("sweep"),From,{Pos.X,Pos.Z});
        Pos=Next;Rot=Root.ActorRotation;From=To;
    }
    return Intervals&&std::hypot(Pos.X-Hang.x,Pos.Z-Hang.z)<5.?true:Deny(TEXT("terminal"),Start.next.clip.length,{Pos.X,Pos.Z});
}
}
