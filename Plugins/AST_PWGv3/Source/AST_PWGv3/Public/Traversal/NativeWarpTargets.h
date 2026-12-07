// GP-040: game-thread projection of a verified ticket into native Motion Warping.
// No tick, RPC, montage playback, root-motion source or physical movement owner.
#pragma once
#include "CoreMinimal.h"
#include "Traversal/TargetTicket.h"
class UMotionWarpingComponent;
namespace pwg::traversal {
struct FWarpLease {
    Scope ScopeId;
    uint64 Sequence=0, Generation=0;
    bool IsValid() const { return ScopeId.valid() && Sequence && Generation; }
};
struct FWarpBinding {
    FName Name;
    Role SourceRole=Role::Front;
    FQuat Rotation=FQuat::Identity; // native action's orientation, not inferred from surface normal
    FVector Offset=FVector::ZeroVector; // action-local X/Z offset; never a second support velocity
};
enum class EWarpPublish : uint8 { Published, Suspended, Conflict, Invalid, Stale };
// One instance per pawn. Noncopyable, game thread only, destroyed before its world.
// A lease is a presentation lifetime, NOT replicated or restored with NP state.
class AST_PWGV3_API FNativeWarpTargets {
public:
    FNativeWarpTargets();
    ~FNativeWarpTargets();
    FNativeWarpTargets(const FNativeWarpTargets&)=delete;
    FNativeWarpTargets& operator=(const FNativeWarpTargets&)=delete;
    // Refuses implicit takeover. Release the old lease before acquiring a new one.
    FWarpLease Acquire(UMotionWarpingComponent* Warp,const Scope& ScopeId,uint64 Sequence);
    // Serial is allocated when a final presentation command is produced, not at callback execution.
    // Increasing Serial may project an OLDER sim tick after correction. Do not feed intermediate replay.
    // Bindings are action data; e.g. FrontLedge and VaultLedge may both use Role::Front.
    EWarpPublish Publish(const FWarpLease&,uint64 Serial,const Decision&,const View&,
                        const FVector& Origin,TConstArrayView<FWarpBinding> Bindings);
    bool Release(const FWarpLease&,uint64 Serial);
    // Synchronous cancellation by the current owner. Invalidates the lease;
    // outstanding publications cannot resurrect it. Does not invent a serial.
    bool ResetOwned(const FWarpLease&);
    uint32 OwnedAnchorCount() const;
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
} // namespace pwg::traversal
