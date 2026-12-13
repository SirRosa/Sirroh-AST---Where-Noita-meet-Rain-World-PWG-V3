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
};
struct FResult
{
    double PelvisDipCm=0,PelvisShiftCm=0,StanceErrorCm=0;
    int32 StanceLeg=INDEX_NONE;
    FVector RequestedWorld=FVector::ZeroVector,SolvedWorld=FVector::ZeroVector;
};
bool Solve(const FBinding& Binding,const FRequest& Request,TArray<FTransform>& ComponentPose,FResult& Out);
}
