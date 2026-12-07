#pragma once
#include "CoreMinimal.h"
#include "Traversal/ActionRuntime.h"

class UAnimInstance;
class UAnimMontage;
class UChooserTable;

namespace pwg::traversal {
// GT-only result of the original AST chooser and PoseSearch. Resolve the
// trusted definition/asset revision immediately; NEVER serialize this object.
struct FNativeAstAirSelection {
    TWeakObjectPtr<UAnimMontage> Montage;
    FTransform Interaction=FTransform::Identity;
    double StartTime=0;
    uint64 Section=0; // one-based section ordinal within the accepted asset revision
    uint8 InState=0,OutState=0,ClimbStyle=0,ParkourType=0;
    double Rate=1.; // actual Find Air Montage pin, not WantedPlayRate
};

enum class EAstAirCapture:uint8 { Captured, Invalid, Busy, NoChoice, NoPose, SchemaChanged };

// Call once for a new authenticated/predicted request, BEFORE any legacy
// PerformTraversalAction or RPC. The existing domain owner deduplicates
// request IDs and stores the accepted selection, Plan and ClipSample.
// Chooser and BPFL class must already be loaded on the GT by that owner.
// Geometry/style are from the admitted AST profile and exact target view,
// not a client transform. PreviousInteraction is the actual ABP value,
// captured by the owner; restores query-only mutation even on no match.
AST_PWGV3_API EAstAirCapture CaptureAstAirSelection(UAnimInstance* Anim,
    UChooserTable* Chooser,UClass* ASTLibrary,const FVector& FrontLedgeLocation,
    const FVector& FrontLedgeNormal,uint8 ClimbStyle,const FTransform& PreviousInteraction,
    FNativeAstAirSelection& Out);

// Invoke the original AnimBP interface, never the traversal component.
AST_PWGV3_API bool SetAstInteractionTransform(UAnimInstance*,const FTransform&);
AST_PWGV3_API bool ReadAstInteractionTransform(const UAnimInstance*,FTransform&);

// No independent identity scheme: the domain registry supplies trusted
// definition and the actual montage for that revision, and allocates Plan.
AST_PWGV3_API bool MakeAcceptedAstAirClip(const FNativeAstAirSelection&,
    const ActionDefinition&,UAnimMontage* TrustedMontage,const Plan&,const View&,ClipSample&);
}
