#pragma once
#include "CoreMinimal.h"
#include "Traversal/ActionRuntime.h"
#include <memory>
namespace d32::vaultowner { struct Definition11; struct DefinitionRun; }
namespace d32::vaultbraced { struct Definition5; }

class UAnimInstance;
class UAnimMontage;
class UChooserTable;
class UMotionWarpingComponent;
class APawn;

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

struct FNativeAstAirCandidate {
    TWeakObjectPtr<UAnimMontage> Montage;
    uint8 InState=0,OutState=0,ClimbStyle=0,ParkourType=0;
};
// Actual chooser + GameInstance array, no pose search or gameplay mutation.
AST_PWGV3_API EAstAirCapture ReadAstAirCandidates(UAnimInstance*,UChooserTable*,UClass*,uint8 ClimbStyle,
    TArray<FNativeAstAirCandidate>&);

// Exact authored Select Parkour Type chooser inputs. Geometry and current
// state must be supplied by the existing admitted domain owner; no legacy
// collision query or guessed default geometry is permitted.
struct FNativeAstGroundChooserInput {
    double WallHeight=0,WallDepth=0,VaultHeight=0,CharacterMovementSpeed=0;
    uint8 CurrentState=0,CurrentClimbStyle=0,NextClimbStyle=0,LedgeType=0;
    // Original Select Hang Parkour Type uses an authored enum literal,
    // not the current locomotion state getter. CurrentState must remain
    // zero/unused in this branch; only the existing attached owner may ask.
    bool bFromHang=false;
};
AST_PWGV3_API EAstAirCapture ReadAstGroundCandidates(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstGroundChooserInput&,TArray<FNativeAstAirCandidate>&);
// Exact Find Hop Montage chooser input from original AST. The caller must
// reconstruct both ledges from admitted geometry and use the accepted
// previous climb frame, never a current mesh or legacy spline on replay.
struct FNativeAstHopChooserInput {
    double HopDegrees=0;
    uint8 CurrentClimbStyle=0,NextClimbStyle=0;
};
// Original graph: relative target translation, Atan2Degrees(Y,Z).
// Selection-only helper; no request, target admission or movement.
AST_PWGV3_API bool NativeAstHopDegrees(const FTransform& LastClimbFrame,
    const FVector& TargetLocation,double& Out);
AST_PWGV3_API EAstAirCapture ReadAstHopCandidates(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstHopChooserInput&,TArray<FNativeAstAirCandidate>&);
AST_PWGV3_API EAstAirCapture CaptureAstHopSelection(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstHopChooserInput&,const FVector& FrontLedgeLocation,
    const FVector& FrontLedgeNormal,const FTransform& PreviousInteraction,FNativeAstAirSelection&);
// Original Back Hop chooser: destination climb style and signed yaw
// comparison against the actual controller rotation. Separate from HopDegrees.
struct FNativeAstBackHopChooserInput {
    uint8 DestinationStyle=0;
    bool bRight=false;
};
inline constexpr bool NativeAstBackHopAsset(uint64 Asset){return nativeBackHopAsset(Asset);}
AST_PWGV3_API EAstAirCapture ReadAstBackHopCandidates(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstBackHopChooserInput&,TArray<FNativeAstAirCandidate>&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstBackHopSelection(APawn&,const FVector& FrontLedgeLocation,
    const FVector& FrontLedgeNormal,uint8 DestinationStyle,FNativeAstAirSelection&);
// Original vertical wall run has two independent chooser tables. Start
// uses Far (Distance2D > 100 cm) and forces Braced; success uses the
// actual newly selected climb style. No motor authorization here.
struct FNativeAstVerticalChooserInput {
    bool bSuccess=false,bFar=false;
    uint8 DestinationStyle=0;
};
AST_PWGV3_API bool NativeAstVerticalStartInput(const FVector& ActorCenter,double CapsuleHalfHeight,
    const FVector& WallImpact,const FVector& WallNormal,FNativeAstVerticalChooserInput&,FVector& FrontLocation);
AST_PWGV3_API EAstAirCapture ReadAstVerticalCandidates(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstVerticalChooserInput&,TArray<FNativeAstAirCandidate>&);
AST_PWGV3_API EAstAirCapture CaptureAstVerticalSelection(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstVerticalChooserInput&,const FVector& FrontLocation,const FVector& FrontNormal,
    const FTransform& PreviousInteraction,FNativeAstAirSelection&);
// Selection-only. Caller must bind to actual action definition, exact
// geometry and all warp windows BEFORE admitting a physical command.
AST_PWGV3_API EAstAirCapture CaptureAstGroundSelection(UAnimInstance*,UChooserTable*,UClass*,
    const FNativeAstGroundChooserInput&,const FVector& FrontLedgeLocation,
    const FVector& FrontLedgeNormal,const FTransform& PreviousInteraction,FNativeAstAirSelection&);

// Actual single-window Catch variant: capture the native bone offset and
// visual-relative transform from the real animation adapter at admission.
// The owner must retain these immutable values with action history; never
// sample the live mesh during correction. This is not a physical motor.
struct FNativeAstAirWarpProfile {
    double WindowStart=0,WindowEnd=0,Length=0,RateScale=0;
    double RotationTimeMultiplier=0;
    FQuat AdditionalRotation=FQuat::Identity;
    FTransform RootRelativeToAttach=FTransform::Identity;
    FTransform VisualRelative=FTransform::Identity;
    FVector FrontWarpOffset=FVector::ZeroVector;
    // Only the two actual validated climb-up assets use planar projection.
    // The existing Catch profile and strict .5 cm policy stay unchanged.
    bool bPlanarHangUp=false;
    // Exact 78/79 diagnostic only; not enabled by the production catalogue.
    bool bPlanarLowerDrop=false;
    // Only the four original turning BackHop assets. X/Z root projection.
    bool bPlanarBackHop=false;
    // Exact 84..87 Vertical Run assets only, captured original profile.
    bool bPlanarVerticalRun=false;
    // Authored attach socket height relative to the upright capsule at
    // the exact original CheckLedge notify. Retained, not a live mesh read.
    std::optional<double> VerticalCheckAttachZ;
};
AST_PWGV3_API bool CaptureAstAirWarpProfile(UAnimMontage*,UMotionWarpingComponent*,FNativeAstAirWarpProfile&);
AST_PWGV3_API bool NativeAstVerticalRunMontage(UAnimMontage*,uint64 Asset);
// Immutable original clip and event timing. This is not a second solver,
// a published action, or a request to execute Blueprint anim notifies.
struct FNativeAstVerticalRunProfile {
    FNativeAstAirCandidate Candidate;
    FNativeAstAirWarpProfile Warp;
    double BranchStart=0,BranchEnd=0,CheckLedgeTime=-1,BlendStart=0,BlendEnd=0;
};
AST_PWGV3_API bool CaptureNativeAstVerticalRunProfile(const FNativeAstAirCandidate&,
    UMotionWarpingComponent*,FNativeAstVerticalRunProfile&);
AST_PWGV3_API bool NativeAstVerticalLedgeCheckCrossed(const FNativeAstVerticalRunProfile&,
    double From,double To);

// Immutable catalogue entries from the actual admitted pawn's original
// chooser, montage and mesh. Side is the outward direction of the ledge.
// Motor tuning is explicitly PWG physics policy, not an AST-authored force.
struct FNativeAstCatchDefinition {
    FNativeAstAirCandidate Candidate;
    FNativeAstAirWarpProfile Warp;
    ActionDefinition Definition;
    std::array<uint8_t,PhaseCount> Required{},Grips{};
    int OutwardSide=0;
    double RadiusCm=0,HalfHeightCm=0;
    // Vault has its own immutable three-window owner; never a Catch warp.
    std::shared_ptr<const d32::vaultowner::Definition11> Vault11;
    std::shared_ptr<const d32::vaultowner::DefinitionRun> VaultRun;
    std::shared_ptr<const d32::vaultbraced::Definition5> Vault5;
    std::shared_ptr<const FNativeAstVerticalRunProfile> VerticalStart;
    // 86/87 are successors only, never fresh ground/air catches.
    std::shared_ptr<const FNativeAstVerticalRunProfile> VerticalSuccess;
};
AST_PWGV3_API bool BuildNativeAstVerticalStartDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,
    FNativeAstCatchDefinition&);
AST_PWGV3_API bool BuildNativeAstVerticalSuccessDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,FNativeAstCatchDefinition&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstVerticalSuccessSelection(APawn&,const FVector&,const FVector&,uint8,FNativeAstAirSelection&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstVerticalStartSelection(APawn&,const FNativeAstVerticalChooserInput&,
    const FVector& FrontLocation,const FVector& FrontNormal,FNativeAstAirSelection&);
AST_PWGV3_API bool BuildNativeAstCatchDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,
    FNativeAstCatchDefinition&);
// Grounded stationary/run-to-braced/free climb (actual CHT_ParkourType rows 1/2/3/4).
// Separate admission contract from airborne Catch rows 94/95.
AST_PWGV3_API bool BuildNativeAstGroundCatchDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,
    FNativeAstCatchDefinition&);
inline constexpr bool NativeAstGroundCatchAsset(uint64 Asset){return Asset>=1&&Asset<=4;}
inline constexpr bool NativeAstHangUpAsset(uint64 Asset){return Asset==25||Asset==26;}
inline constexpr bool NativeAstHopAsset(uint64 Asset){return nativeVerticalHopAsset(Asset);}
inline constexpr bool NativeAstLedgeHopAsset(uint64 Asset){return nativeLedgeHopAsset(Asset);}
AST_PWGV3_API bool NativeAstBackHopMontage(UAnimMontage*,uint64 Asset);
AST_PWGV3_API bool BuildNativeAstBackHopDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,FNativeAstCatchDefinition&);
AST_PWGV3_API bool NativeAstBackHopPoseAt(UAnimMontage*,const FNativeAstAirWarpProfile&,int Side,double Position,FTransform&);
inline constexpr bool NativeAstLowerDropAsset(uint64 Asset){return nativeLowerDropAsset(Asset);}
inline constexpr bool NativeAstVault11Asset(uint64 Asset){return Asset==11;}
inline constexpr bool NativeAstStationaryVaultAsset(uint64 Asset){return Asset==11||Asset==6;}
inline constexpr bool NativeAstVaultRunAsset(uint64 Asset){return Asset==7||Asset==8||Asset==9||Asset==10||Asset==12||Asset==13||Asset==14||Asset==15;}
inline constexpr bool NativeAstVaultAsset(uint64 Asset){return NativeAstStationaryVaultAsset(Asset)||NativeAstVaultRunAsset(Asset);}
// Type5 enters from ground but remains a releasable attached Braced owner.
inline constexpr bool NativeAstVault5Asset(uint64 Asset){return Asset==5;}
inline constexpr bool NativeAstDeferredGroundAsset(uint64 Asset){return NativeAstGroundCatchAsset(Asset)||NativeAstVaultAsset(Asset)||NativeAstVault5Asset(Asset)||nativeVerticalStartAsset(Asset);}
inline constexpr bool NativeAstGroundStartAsset(uint64 Asset){return NativeAstDeferredGroundAsset(Asset)||NativeAstLowerDropAsset(Asset);}
// Ground-to-hanging only, distinct from an attached release. Not in live catalogue yet.
AST_PWGV3_API bool BuildNativeAstLowerDropDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,
    FNativeAstCatchDefinition&);
AST_PWGV3_API bool NativeAstLowerDropPoseAt(UAnimMontage*,const FNativeAstAirWarpProfile&,int Side,double Position,FTransform&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstLowerDropSelection(APawn&,const FVector&,const FVector&,
    uint8 DestinationStyle,FNativeAstAirSelection&);
// Original same-side vertical up definitions; never an inactive Catch.
AST_PWGV3_API bool BuildNativeAstHopDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,
    FNativeAstCatchDefinition&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstHopSelection(APawn&,const FNativeAstHopChooserInput&,
    const FVector& FrontLedgeLocation,const FVector& FrontLedgeNormal,FNativeAstAirSelection&);
// Terminal locomotion definition using original FrontLedge warp and
// montage tail. Same catalogue, not a second solver or action owner.
AST_PWGV3_API bool BuildNativeAstHangUpDefinition(const FNativeAstAirCandidate&,
    const FNativeAstAirWarpProfile&,int OutwardSide,double RadiusCm,double HalfHeightCm,double MassKg,
    FNativeAstCatchDefinition&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstHangUpSelection(APawn&,FNativeAstGroundChooserInput&,
    const FVector& FrontLedgeLocation,const FVector& FrontLedgeNormal,FNativeAstAirSelection&);
// Grounded pilot must leave an authenticated pre-start correction window.
// 12 ticks was shorter than the observed 15-frame correction cadence.
// Same constant on authority and AP; no wall-clock or new protocol.
inline constexpr uint64 NativeAstGroundOfferLeadTicks=30;
// Exact admitted catalogue identities: air 94/95, optional complete pairs 1/3 and 2/4.
AST_PWGV3_API bool NativeAstCatchCatalogueValid(const TArray<FNativeAstCatchDefinition>&);
AST_PWGV3_API EAstAirCapture CaptureNativeAstCatchCatalogue(APawn&,double RadiusCm,double HalfHeightCm,double MassKg,
    TArray<FNativeAstCatchDefinition>&);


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

// Authority forward selection only, actual admitted pawn and exact native ledge.
AST_PWGV3_API EAstAirCapture CaptureNativeAstCatchSelection(APawn&,const FVector&,const FVector&,uint8,FNativeAstAirSelection&);
// Original wide-ledge branch: read original current state and local result default.
AST_PWGV3_API EAstAirCapture CaptureNativeAstGroundSelection(APawn&,FNativeAstGroundChooserInput&,
    const FVector&,const FVector&,FNativeAstAirSelection&,bool bAuthoredMantle=false);

// Invoke the original AnimBP interface, never the traversal component.
AST_PWGV3_API bool SetAstInteractionTransform(UAnimInstance*,const FTransform&);
AST_PWGV3_API bool ReadAstInteractionTransform(const UAnimInstance*,FTransform&);

// No independent identity scheme: the domain registry supplies trusted
// definition and the actual montage for that revision, and allocates Plan.
AST_PWGV3_API bool MakeAcceptedAstAirClip(const FNativeAstAirSelection&,
    const ActionDefinition&,UAnimMontage* TrustedMontage,const Plan&,const View&,ClipSample&);
}
