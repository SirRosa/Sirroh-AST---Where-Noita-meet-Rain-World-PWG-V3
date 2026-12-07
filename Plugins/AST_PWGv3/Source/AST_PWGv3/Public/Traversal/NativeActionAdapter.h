#pragma once
#include "Traversal/ActionRuntime.h"
#include "Traversal/NativeRootMotion.h"
#include "Traversal/NativeMontagePresentation.h"
class UMotionWarpingComponent;
namespace pwg::traversal {
struct FNativeActionStep {
    ActionStep Action;
    FRootStepResult Root;
};
// Invoke from D5's fixed simulation callback; Old is restored NP state, not the
// last rendered state. Caller commits returned state/command atomically with D5.
AST_PWGV3_API FNativeActionStep AdvanceNativeAction(const ActionState& Old,
    const View&,Phase,bool Finish,const ClipSample&,const Provider&,UAnimMontage*,
    const FHistoricalWarpClock&,const FMoverTickStartData&,const FMoverTimeStep&,
    const FVector& Origin,const FTransform& HistoricalVisualRelative,
    TConstArrayView<FWarpBinding>,UMoverBlackboard&,bool NoMotionTransition=false,
    const FNativeAstAirWarpProfile* AirProfile=nullptr);

enum class EActionPresentation:uint8 { Published, Suspended, Stale, Invalid, Busy, Conflict };
struct FPresentedIK {
    std::array<Anchor,RoleCount> Targets{};
    uint8 Mask=0;
    float Weight=0;
};
// One render consumer per opted-in pawn. It owns no simulation history. Do not
// attach a second Mover montage player to this action. Existing v2 path stays separate.
class AST_PWGV3_API FNativeActionPresentation {
public:
    EActionPresentation Publish(UAnimInstance*,UAnimMontage*,UMotionWarpingComponent*,
        uint64 Serial,const ActionStep&,const View&,SampleKind,float Weight,
        const FVector& Origin,TConstArrayView<FWarpBinding>);
    // Final presentation only, including after correction/replay. No selection,
    // simulation tick, RPC, event dispatch or modification of restored state.
    EActionPresentation PublishRestored(UAnimInstance*,UAnimMontage*,UMotionWarpingComponent*,
        uint64 Serial,const ActionState&,const View&,const Provider&,SampleKind,float Weight,
        const FVector& Origin,TConstArrayView<FWarpBinding>);
    const FPresentedIK& IK()const{return LastIK;}
    const ClipUpdate& CosmeticRange()const{return LastRange;}
private:
    FNativeWarpTargets Warp;
    FNativeMontagePresentation Montage;
    FWarpLease Lease;
    TWeakObjectPtr<UMotionWarpingComponent> CurrentWarp;
    uint64 LastSerial=0;
    FPresentedIK LastIK;
    ClipUpdate LastRange;
};
}
