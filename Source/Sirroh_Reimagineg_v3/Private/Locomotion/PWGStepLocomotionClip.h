#pragma once
#include "CoreMinimal.h"
class UAnimSequence;
struct FReferenceSkeleton;

namespace PWGStepPose
{
// Cached samples of the authored locomotion, not a new movement solver.
// Only the pelvis and lower body are authored by this layer. The root
// is never moved, and hands/upper-body local pose remain from the AnimBP.
struct FLocomotionClip
{
    static constexpr int32 SampleCount=128;
    static constexpr int32 JointCount=9; // pelvis + 2 x thigh/calf/foot/ball
    struct FFrame {FTransform Local[JointCount];FVector Feet[2];};
    TArray<FFrame> Frames;
    FName Names[JointCount];
    int32 PhaseStart[2]={0,0},PhaseSpan[2]={0,0};
    FString Source;
    bool Build(UAnimSequence& Sequence);
    bool Apply(const FReferenceSkeleton& Target,int32 SourceLeg,double Progress,double Alpha,TArray<FTransform>& Locals)const;
};
const TCHAR* AuthoredLocomotionPath(bool bRun);
}
