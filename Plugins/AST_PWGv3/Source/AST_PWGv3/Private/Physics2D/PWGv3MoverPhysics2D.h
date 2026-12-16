// GP-020-A native contact seam; only the opt-in Sandbox may register it.
// Both candidates implement IBackend. AST's registered mode generates the
// proposed move; this seam consumes it once in SimulationTick, never after
// a native Chaos sweep. No input, gait, jump or animation replacement.
#pragma once
#include "CoreMinimal.h"
#include "Physics2D/PWGv3Fixture2D.h"
#include "MovementMode.h"
#include "MoverSimulationTypes.h"
#include "MoveLibrary/BasedMovementUtils.h"
#include "MoverDataModelTypes.h"
#include "Components/CapsuleComponent.h"
#include "MoverComponent.h"
#include "MoveLibrary/FloorQueryUtils.h"
#include "MoveLibrary/MovementUtils.h"
#include "MoveLibrary/MoverBlackboard.h"

namespace PWGv3MoverPhysics2D {
namespace P = PWGv3Physics2D;
inline P::V ToPlane(const FVector& V){return {V.X,V.Z};}
inline FVector FromPlane(P::V V){return FVector(V.x,0,V.z);}
struct FResolvedTick {
    P::MoveResult Move;
    P::V Start;
    FQuat TargetRotation;
    FVector AngularVelocity=FVector::ZeroVector;
    unsigned Substeps=0;
    int Revision=1;
    bool bReady=false;
    // Explicit native step motor phase, NOT a capsule contact or floor hit.
    bool bPlannedContinuousSupport=false;
};

// Use Mover's simulation time, never real-time/world tick. Replay must receive
// the SAME geometry revision/time mapping as authority; selection, replication,
// history and correction instrumentation are caller responsibilities.
template<class GeometryAt>
inline FResolvedTick Resolve(GeometryAt&& Select,
                            const FSimulationTickParams& Params,
                            bool bWalking,double GroundProbe,double MinGroundNormal,double Skin,double WorldTime)
{
    FResolvedTick R;
    if(!IsInGameThread())return R; // scoped synchronous Mover only
    const auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
    const auto* S=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    if(!C||!S)return R;
    const FVector Pos=S->GetLocation_WorldSpace();
    if(Pos.ContainsNaN()||FMath::Abs(Pos.Y)>.1||
       !Pos.Equals(C->GetComponentLocation(),.1)||
       !C->GetUpVector().Equals(FVector::UpVector,.001))return R;
    const double Dt=Params.TimeStep.StepMs*.001;
    if(!FMath::IsFinite(Dt)||Dt<=0||Dt>.1)return R;
    const double Time=WorldTime;
    if(!FMath::IsFinite(Time))return R;
    const FVector Proposed=Params.ProposedMove.LinearVelocity;
    if(Proposed.ContainsNaN())return R;
    P::MoveRequest Req;
    Req.center=ToPlane(Pos);
    Req.velocity=ToPlane(Proposed);
    Req.capsule={C->GetScaledCapsuleRadius(),C->GetScaledCapsuleHalfHeight(),Skin};
    Req.time=Time;
    Req.groundProbe=GroundProbe;
    Req.minGroundNormal=MinGroundNormal;
    Req.allowGroundSnap=bWalking;
    R.Start=Req.center;
    const double MaxStep=Dt/FMath::Max(1,FMath::CeilToInt(Dt*60.0));
    // Split at immutable geometry event boundaries as well as at 60 Hz.
    // The same server-clock mapping and retained history are used on replay.
    double Elapsed=0;
    while(Dt-Elapsed>1e-8){
        if(R.Substeps>=16)return R;
        const auto Slice=Select(Time+Elapsed);
        if(!Slice.backend)return R;
        Req.dt=FMath::Min3(MaxStep,Dt-Elapsed,Slice.untilBoundary);
        if(Req.dt<=1e-8)return R;
        Req.time=Slice.localTime;
        Req.previousSupport={};
        if(bWalking){
            const auto Support=Slice.backend->Sweep(Req.center,{0,-GroundProbe},Req.capsule,Req.filter,Req.time,0);
            if(Support.hit&&!Support.initialOverlap&&Support.normal.z>=MinGroundNormal)
                Req.previousSupport=Support.key;
        }
        auto Step=Slice.backend->Move(Req);
        if(!Step.valid||Step.initialOverlap||Step.iterationLimit){R.Move=Step;return R;}
        for(unsigned j=0;j<Step.count&&R.Move.count<R.Move.contacts.size();++j)
            R.Move.contacts[R.Move.count++]=Step.contacts[j];
        R.Move.center=Step.center;R.Move.velocity=Step.velocity;R.Move.ground=Step.ground;
        R.Revision=Slice.revision;
        Req.center=Step.center;Elapsed+=Req.dt;++R.Substeps;
    }
    R.Move.valid=true;R.Move.displacement=R.Move.center-R.Start;
    R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
    R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(
        S->GetOrientation_WorldSpace(),R.AngularVelocity,Dt).Quaternion();
    // Capsule must stay vertical, same policy as native walking/falling.
    R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
    R.bReady=true;
    return R;
}

// Commit only a successful contact solve inside the native SimulationTick.
// MoveComponent(false) applies the computed delta once; UE must not re-solve
// contacts. This is movement, not an external tick teleport or position hack.
// Caller must supply a validated opt-in Sandbox, mode and geometry snapshot.
inline bool Commit(UMoverComponent& Mover,const FSimulationTickParams& Params,
                   FMoverTickEndData& Output,const FResolvedTick& R,
                   bool bWalking,FName WalkMode,FName AirMode)
{
    if(!R.bReady||!IsInGameThread())return false;
    auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
    auto* BB=Mover.GetSimBlackboard_Mutable();
    if(!C||!BB||!C->GetComponentLocation().Equals(FromPlane(R.Start),.1))return false;
    C->MoveComponent(FromPlane(R.Move.displacement),R.TargetRotation,false,nullptr,MOVECOMP_NoFlags,ETeleportType::None);
    const FVector Actual=C->GetComponentLocation();
    if(!Actual.Equals(FromPlane(R.Move.center),.1))return false;
    FFloorCheckResult Floor;
    if(R.Move.ground.hit){
        FHitResult H;
        H.bBlockingHit=true;H.Time=R.Move.ground.fraction;
        H.Location=Actual;H.ImpactPoint=FromPlane(R.Move.ground.point);
        H.Normal=H.ImpactNormal=FromPlane(R.Move.ground.normal);
        Floor.SetFromSweep(H,R.Move.ground.separation,true);
    }
    BB->Set(CommonBlackboard::LastFloorResult,Floor);
    BB->Invalidate(CommonBlackboard::LastFoundDynamicMovementBase);
    auto& Sync=Output.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
    Sync.MoveDirectionIntent=Params.ProposedMove.bHasDirIntent?FromPlane(ToPlane(Params.ProposedMove.DirectionIntent)):FVector::ZeroVector;
    Sync.SetTransforms_WorldSpace(Actual,C->GetComponentRotation(),FromPlane(R.Move.velocity),R.AngularVelocity,nullptr);
    C->ComponentVelocity=FromPlane(R.Move.velocity);
    const bool bLocomotion=R.Move.ground.hit||R.bPlannedContinuousSupport;
    if(bWalking&&!bLocomotion)Output.MovementEndState.NextModeName=AirMode;
    if(!bWalking&&bLocomotion)Output.MovementEndState.NextModeName=WalkMode;
    Output.MovementEndState.RemainingMs=0;
    return true;
}
} // namespace PWGv3MoverPhysics2D
