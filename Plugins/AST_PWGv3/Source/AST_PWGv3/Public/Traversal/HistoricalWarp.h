// GP-040: an exact-view seam for the existing Mover root-motion evaluator.
// No montage selection, movement controller, wire codec or persistent blackboard history.
#pragma once
#include "Traversal/NativeWarpTargets.h"
class UMoverBlackboard;
struct FMoverTimeStep;
namespace pwg::traversal {
struct FHistoricalWarpClock {
    uint64 DomainTick=0;
    int32 ServerFrame=INDEX_NONE;
    double BaseSimTimeMs=0,StepMs=0;
    // Actual domain h (e.g. 1/60), NOT integer NP StepMs/1000. Required by
    // NativeRootMotion when converting an extracted displacement to drive velocity.
    double DomainStepSeconds=0;
};
enum class EHistoricalWarpResult : uint8 { Evaluated, ConsumerRejected, Suspended, Invalid, WrongClock };
// Domain owner supplies Clock from its tick<->NP-frame mapping and a view leased for that tick.
// Caller owns the pawn's simulation step exclusively. Evaluate must be synchronous and must
// consume these Mover blackboard values (e.g. GenerateMove_Async), never call native BP/RPC.
// RequiredNames are derived from the chosen montage's active windows, NOT from client input.
// Missing active names reject instead of allowing the engine's unwarped fallback.
// The visual-relative transform must be recorded with this action/history, not fetched from live mesh.
AST_PWGV3_API EHistoricalWarpResult WithHistoricalWarpTargets(
    const Scope& ExpectedScope,uint64 ExpectedSequence,const Decision&,const View&,
    const FHistoricalWarpClock&,const FMoverTimeStep&,const FVector& Origin,
    const FTransform& VisualRelativeTransform,TConstArrayView<FWarpBinding>,
    TConstArrayView<FName> RequiredNames,UMoverBlackboard&,TFunctionRef<bool()> Evaluate);
}
