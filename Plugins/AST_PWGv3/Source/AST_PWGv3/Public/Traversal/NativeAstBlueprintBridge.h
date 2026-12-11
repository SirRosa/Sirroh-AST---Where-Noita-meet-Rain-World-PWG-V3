#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NativeAstBlueprintBridge.generated.h"

class APawn;
class UActorComponent;
class UAnimInstance;

UENUM(BlueprintType)
enum class EPWGv3AstInput : uint8 {
    CheckParkour, CheckParkourDrop, AirParkourCheck, LedgeMovement
};

// Final, local presentation values only. Enum values must come from the
// accepted AST definition/state, not guessed from a generic traversal phase.
// No UObject, gameplay event, network command or stored simulation state.
USTRUCT(BlueprintType)
struct FPWGv3AstVisual {
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) bool bValid=false;
    UPROPERTY(BlueprintReadOnly) FTransform ClimbPoint=FTransform::Identity;
    UPROPERTY(BlueprintReadOnly) FTransform ClimbStartPoint=FTransform::Identity;
    UPROPERTY(BlueprintReadOnly) float IKWeight=0.f;
    UPROPERTY(BlueprintReadOnly) uint8 ParkourState=0;
    UPROPERTY(BlueprintReadOnly) uint8 ApproachState=0;
    UPROPERTY(BlueprintReadOnly) uint8 ClimbStyle=0;
    // Derived only from the accepted ticket/lease, never inferred from an
    // AnimBP state or a previously displayed target.
    bool bAttached=false;
    bool bHasClimbStartPoint=false;
    // Local identity of the already published event-free montage. It is
    // neither replicated nor a physical admission/ownership token.
    int32 MontageInstanceId=INDEX_NONE;
    double MontagePosition=-1.;
    // Local read-only witness receipt from the accepted presentation sample.
    // These are not replicated or used to admit/drive an action.
    uint64 WitnessPlayer=0,WitnessPawnEpoch=0,WitnessSequence=0,WitnessTick=0,WitnessTx=0,WitnessBody=0;
    // Presentation token only; never a physical action or network receipt.
    uint64 ReachSequence=0;
    int8 ReachDirection=0;
    double ReachDegree=0.;
};

// Read-only result of the existing native Beam owner. No replicated state,
// physical admission or state mutation is carried by this Blueprint result.
USTRUCT(BlueprintType)
struct FPWGv3AstBeamRead {
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) bool bReady=false;
    UPROPERTY(BlueprintReadOnly) bool bSupported=false;
    UPROPERTY(BlueprintReadOnly) bool bCanEnter=false;
    UPROPERTY(BlueprintReadOnly) bool bAtEnd=false;
    UPROPERTY(BlueprintReadOnly) FVector Direction=FVector::ZeroVector;
};

namespace pwg::traversal {
struct FPresentedIK;
enum class Role:uint8_t;
enum class EAstInputRoute:uint8 { Legacy, NoAction, Consumed, Suppressed, AttachedRelease };

// Same read-only transition policy used by the original StateManager
// caller and native owner regression. No synthetic gameplay state writer.
enum class EAstBeamTransition:uint8 { None, Enter, Exit };
inline EAstBeamTransition BeamTransition(const FPWGv3AstBeamRead& Read,bool bGround,bool bBeam,bool bWalk){
    if(!Read.bReady)return EAstBeamTransition::None;
    if(bBeam)return (!Read.bSupported||Read.bAtEnd)?EAstBeamTransition::Exit:EAstBeamTransition::None;
    return !bWalk&&bGround&&Read.bSupported&&Read.bCanEnter&&!Read.bAtEnd?
        EAstBeamTransition::Enter:EAstBeamTransition::None;
}

// These are routes to the EXISTING Runtime32/NP owner; this bridge holds no
// request queue, input state, action registry, history, tick or replication.
// Static function pointers have module lifetime; owner resolves the actual
// pawn/world/epoch on every call. Register before opted-in pawn admission;
// remove only after all such pawns are released. No callback during replay.
struct FNativeAstBlueprintHooks {
    bool (*Owns)(const APawn&)=nullptr;
    EAstInputRoute (*Route)(APawn&,EPWGv3AstInput)=nullptr;
    bool (*Visual)(const APawn&,FPWGv3AstVisual&)=nullptr;
    // Partial input migration must not enable unrelated gameplay/IK guards.
    // Optional, exact per-intent ingress ownership independent of Owns.
    bool (*InputOwns)(const APawn&,EPWGv3AstInput)=nullptr;
    void (*LedgeIntent)(APawn&,int8,double)=nullptr; // original signed vertical and horizontal axis sample; not an action
    bool (*Beam)(const APawn&,double,double,FPWGv3AstBeamRead&)=nullptr;
    bool (*BeamPresentation)(const APawn&,FPWGv3AstBeamRead&)=nullptr;
};
AST_PWGV3_API bool InstallAstBlueprintHooks(const void* Owner,const FNativeAstBlueprintHooks&);
AST_PWGV3_API bool RemoveAstBlueprintHooks(const void* Owner);
// Call only the actual authored parameterless automatic Air Parkour Check,
// from the existing local Mover producer, after the exact ownership gate.
// Result: 0 invoked, 3 no exact component, 4 schema/permission, 5 CanAirClimb false.
AST_PWGV3_API int32 InvokeOriginalAstAirCheck(APawn& Pawn);
// Original parameterless X action, invoked ONLY on an actual local
// input edge within the already admitted Catch's partial ownership.
AST_PWGV3_API int32 InvokeOriginalAstDropCheck(APawn& Pawn);
// Original parameterless Check Parkour, single bool output. Only invoked
// on an actual local Space edge when the existing native hang owns it.
AST_PWGV3_API int32 InvokeOriginalAstHangCheck(APawn& Pawn);
// Recover the missing native LedgeMovement ingress using the original BPC's
// own Get Movement Y/X, Aim Input and Weapon State pins. No legacy spline/RPC
// execution and no synthetic key/motor command. The admitted local producer
// calls this only with a fresh normal input and an accepted attached grip.
AST_PWGV3_API int32 ScheduleOriginalAstLedgeInput(APawn& Pawn);
// Automatic authored Check Beam Walk at the existing admitted local producer.
AST_PWGV3_API int32 InvokeOriginalAstBeamCheck(APawn& Pawn);
// Read the actual Get Reach Ledge output (Reach Alpha), without modifying it.
AST_PWGV3_API bool OriginalAstReachReady(APawn& Pawn,double ExpectedDegree);

// Original rig consumes two WORLD-space ledge transforms plus its own curves.
// Rotations and local offsets are supplied by the actual AST definition, not
// inferred from a terrain normal (spline and warp orientations may differ).
struct FNativeAstIKBinding {
    Role SourceRole{};
    FQuat Rotation=FQuat::Identity;
    FVector LocalOffset=FVector::ZeroVector;
};
AST_PWGV3_API bool ProjectAstIKPoint(const FPresentedIK&,const FVector& Origin,
    const FNativeAstIKBinding&,FTransform& Out);
}

UCLASS()
class AST_PWGV3_API UPWGv3AstBlueprintBridge : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    // TRUE -> original BPC returns without invoking legacy Perform/RPC.
    // CheckParkour's boolean result still controls native ordinary jump.
    // FALSE -> unchanged legacy path (including explicitly retained POI).
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static bool RouteNativeAstInput(UActorComponent* Parkour,EPWGv3AstInput Intent,bool& bParkourSuccess);
    // Wire at the original LedgeMovement entry before legacy spline/RPC writes.
    // Values come from the original Get Movement Y/X, Aim and weapon enum comparison.
    // TRUE -> return the original zero movement vector; unsupported native directions fail closed.
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static bool RouteNativeAstLedgeMovement(UActorComponent* Parkour,double Horizontal,double Vertical,bool bAim,bool bWeaponAllowed);

    // Bind only at the two original Beam graphs. Right/Forward are the
    // authored axes (raw StateManager for Check; swapped BPC Y/X for Walk).
    // TRUE means native scope; bReady=false forbids state change/legacy writes.
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static bool ReadNativeAstBeam(UActorComponent* Parkour,double Right,double Forward,FPWGv3AstBeamRead& Result);

    // Original Check Beam Walk / BeamMovement boundary. Reads the actual
    // authored input and calls the original StateManager setter only for
    // verified native Ground <-> Beam transitions. No new motor or RPC.
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static bool RouteNativeAstBeam(UActorComponent* Parkour,bool bWalk,FVector& Direction);

    // Used exclusively on the non-Narrow 35cm capsule write in the original
    // StateManager. True only inside the verified synchronous Beam setter.
    UFUNCTION(BlueprintPure,Category="PWGv3|AST")
    static bool PreserveNativeBeamRadius(UActorComponent* StateManager);

    // Query only: used in guarded legacy side-effect paths, not to route input.
    UFUNCTION(BlueprintPure,Category="PWGv3|AST")
    static bool IsNativeAstOwned(UActorComponent* Parkour);

    // GT Animation Update only, NEVER thread-safe AnimGraph/worker evaluation.
    // TRUE -> owned path, even if sample invalid. In that case IKWeight=0
    // and the graph must not read legacy targets. FALSE -> unchanged legacy.
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static bool ReadNativeAstVisual(UAnimInstance* Anim,FPWGv3AstVisual& Visual);

    // Directly updates the actual linked AST IK instance, not the replicated
    // BPC fields. Bind PWGv3NativeIKWeight to existing Control Rig Alpha.
    // True means bypass legacy BPC target copy, even while no sample exists.
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static bool UpdateNativeAstIK(UAnimInstance* Anim);

    // Actual ABP_ParkourSystemLayer presentation variables only. Never invoke
    // StateManager gameplay setters (they also resize the capsule).
    UFUNCTION(BlueprintCallable,Category="PWGv3|AST")
    static void UpdateNativeAstLayer(UAnimInstance* Anim);
};
