#pragma once
#include "CoreMinimal.h"
#include "Traversal/MontageTimeline.h"
class UAnimInstance;
class UAnimMontage;
namespace pwg::traversal {
enum class EClipPublish : uint8 { Published, Stale, Invalid, Conflict, Busy, InstanceLost };
// Render consumer only. Call before mesh animation update, on the game thread.
// The instance deliberately has no AnimInstance event owner and is not registered
// in the asset-keyed active montage map. AST gameplay state comes from simulation.
// No Montage_Play, native notify dispatch, root-motion extraction or traversal RPC.
class AST_PWGV3_API FNativeMontagePresentation {
public:
    FNativeMontagePresentation();
    ~FNativeMontagePresentation();
    FNativeMontagePresentation(const FNativeMontagePresentation&)=delete;
    FNativeMontagePresentation& operator=(const FNativeMontagePresentation&)=delete;
    // Asset is resolved by the trusted local action registry for sample.asset/revision.
    // Weight is final presentation weight (including blend), not a simulation input.
    // Visible samples require Weight > ZERO_ANIMWEIGHT_THRESH. Send Finished/
    // Suspended to remove an invisible instance; resurrection uses Correction.
    // Cosmetic range is returned as data only; caller may dispatch allowlisted cosmetics.
    EClipPublish Publish(UAnimInstance*,UAnimMontage*,uint64 Serial,const ClipSample&,
                         SampleKind,float Weight,ClipUpdate& Applied);
    // Serial/generation watermarks are retained, so stale publications cannot resurrect clips.
    bool Release();
    bool IsBusy() const;
    // An equal sim tick is not an equal snapshot after a correction or AnimInstance reinit.
    bool HasLiveInstance(UAnimInstance*,UAnimMontage*) const;
    bool IsCurrent(UAnimInstance*,UAnimMontage*,const ClipSample&,float Weight) const;
    const ClipCursor& Cursor() const;
    int32 InstanceId() const;
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
}
