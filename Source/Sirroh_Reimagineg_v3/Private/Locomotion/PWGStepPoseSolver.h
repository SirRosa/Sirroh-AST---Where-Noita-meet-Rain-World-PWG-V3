#pragma once
#include "CoreMinimal.h"

// Presentation-only adapter. No query, gameplay contact, root motion or
// replication authority. Caller supplies an immutable admitted step and
// the current authored component-space pose; never run two foot solvers
// on the same output. Explicit side binding must persist across the step.
namespace PWGStepPose
{
struct FLeg
{
    int32 Thigh=INDEX_NONE,Calf=INDEX_NONE,Foot=INDEX_NONE;
    double AnkleHeightCm=0; // measured from reference pose, not guessed
};
struct FBinding
{
    TArray<int32> Parents;
    int32 Pelvis=INDEX_NONE;
    FLeg Legs[2];
};
struct FRequest
{
    FTransform MeshToWorld;
    FVector2D SourceXZ=FVector2D::ZeroVector,TargetXZ=FVector2D::ZeroVector;
    // Frozen at plan acquisition from the authored biped/reference pose.
    // These are world-space values; an animated lateral sway must not
    // change the planted foot's anchor or twist the sole every frame.
    double FootWorldY[2]={0,0};
    FQuat FootWorldRotation[2]={FQuat::Identity,FQuat::Identity};
    double Progress=0,TransferProgress=.45;
    int32 SourceLeg=0;
    bool bTargetStance=false;
    // Previous committed visual pelvis relative to the mesh origin in
    // world axes. Presentation-only continuity; never changes the root.
    bool bHasPreviousPelvis=false;
    FVector2D PreviousPelvisRelativeXZ=FVector2D::ZeroVector;
    double MaxRelativeAxisDeltaCm=3.;
};
struct FResult
{
    double PelvisDipCm=0,PelvisShiftCm=0,StanceErrorCm=0;
    int32 StanceLeg=INDEX_NONE;
    bool bContinuityLimited=false,bContinuityInfeasible=false;
    FVector2D PelvisRelativeXZ=FVector2D::ZeroVector;
    FVector RequestedWorld=FVector::ZeroVector,SolvedWorld=FVector::ZeroVector;
};
// Per-plan presentation history. A render frame can be evaluated more
// than once for the same native tick; never accumulate a movement budget
// by treating repeated evaluations as new ticks.
struct FFrameHistory
{
    uint64 Frame=0,BaseFrame=0;
    FVector2D Current=FVector2D::ZeroVector,Base=FVector2D::ZeroVector;
    bool bCurrent=false,bBase=false;
    void Reset(){*this=FFrameHistory{};}
    bool Prepare(uint64 Next,FRequest& R)const
    {
        if(bCurrent&&Next<Frame)return false;
        const bool bRepeat=bCurrent&&Next==Frame;
        R.bHasPreviousPelvis=bRepeat?bBase:bCurrent;
        R.PreviousPelvisRelativeXZ=bRepeat?Base:Current;
        const uint64 PreviousFrame=bRepeat?BaseFrame:Frame;
        R.MaxRelativeAxisDeltaCm=3.;
        if(R.bHasPreviousPelvis){
            if(Next<=PreviousFrame)return false;
            R.MaxRelativeAxisDeltaCm=3.*double(FMath::Min<uint64>(Next-PreviousFrame,4));
        }
        return true;
    }
    void Commit(uint64 Next,const FResult& Result)
    {
        if(bCurrent&&Next<Frame)return;
        if(!bCurrent||Next!=Frame){
            Base=Current;BaseFrame=Frame;bBase=bCurrent;
        }
        Current=Result.PelvisRelativeXZ;Frame=Next;bCurrent=true;
    }
};
bool Solve(const FBinding& Binding,const FRequest& Request,TArray<FTransform>& ComponentPose,FResult& Out);
// Final constraint of the same presentation pipeline, after local blending.
// Preserve blended pelvis, root, swing leg, foot rotation and bone lengths.
// Approach the admitted world anchor from the last rendered foot; report
// any reach limitation instead of pretending the true anchor is locked.
struct FContactProjection
{
    FVector BeforeWorld=FVector::ZeroVector,GoalWorld=FVector::ZeroVector,SolvedWorld=FVector::ZeroVector;
    bool bReachLimited=false;
};
bool ProjectStance(const FBinding& Binding,const FTransform& MeshToWorld,int32 Side,
    const FVector& PreviousWorld,const FVector& AnchorWorld,double MaxTravelCm,
    TArray<FTransform>& ComponentPose,FContactProjection& Out);
// Same leg geometry, but a separate bounded vertical penetration constraint.
// It starts from the CURRENT composed foot, not a previous-frame plant.
bool ProjectClearance(const FBinding& Binding,const FTransform& MeshToWorld,int32 Side,
    double LiftCm,TArray<FTransform>& ComponentPose,FContactProjection& Out);
}
