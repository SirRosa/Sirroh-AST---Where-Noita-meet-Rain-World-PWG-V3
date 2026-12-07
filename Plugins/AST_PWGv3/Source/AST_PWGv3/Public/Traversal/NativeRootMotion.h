#pragma once
#include "Traversal/HistoricalWarp.h"
#include "Traversal/TraversalDrive.h"
class UAnimMontage;
struct FMoverTickStartData;
namespace pwg::traversal {
enum class ERootStep : uint8 { Evaluated, Suspended, Invalid, UnsupportedWarp, MissingTarget, EvaluatorRejected };
struct FRootStepResult {
    ERootStep Status=ERootStep::Invalid;
    Vec2 Velocity; // world X/Z intent only; D5 must convert to its support-relative convention
    FName UnsupportedProperty;
    FName WarpTarget;
};
// One contiguous, forward montage range captured in simulation history. Split
// section jumps/loops into separate ranges; never extract across a discontinuity.
// Does not queue a layered move or poll the visual montage/AnimInstance.
AST_PWGV3_API FRootStepResult EvaluateNativeRootStep(
    UAnimMontage*,float From,float To,const Decision&,const View&,
    const FHistoricalWarpClock&,const FMoverTickStartData&,const FMoverTimeStep&,
    const FVector& Origin,const FTransform& HistoricalVisualRelative,
    TConstArrayView<FWarpBinding>,UMoverBlackboard&);
}
