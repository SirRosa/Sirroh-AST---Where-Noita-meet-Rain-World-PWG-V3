#pragma once
#include "CoreMinimal.h"
#include "MovementMode.h"
#include "MoverTypes.h"
#include "MoverSimulationTypes.h"
#include "PWGv3PlanarMode.generated.h"
class UMoverComponent;
class APawn;
class AController;
class FJsonObject;
namespace d32::terrain::j3 { class ExactReceiptInbox; }

// Raw one-frame AST input intents, never a target, accepted action,
// physical command or authority claim. Stored in the existing Mover NP input.
USTRUCT()
struct FPWGv3AstInputCmd : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 AirCheck=0;
    UPROPERTY() uint8 DropCheck=0;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3AstInputCmd(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override{
        const auto& A=static_cast<const FPWGv3AstInputCmd&>(AuthorityState);
        return AirCheck!=A.AirCheck||DropCheck!=A.DropCheck;
    }
    virtual void Interpolate(const FMoverDataStructBase&,const FMoverDataStructBase&,float)override{AirCheck=DropCheck=0;}
    virtual void Merge(const FMoverDataStructBase&)override{} // do not repeat an old edge
    virtual void Decay(float)override{AirCheck=DropCheck=0;}
};
template<> struct TStructOpsTypeTraits<FPWGv3AstInputCmd>:TStructOpsTypeTraitsBase2<FPWGv3AstInputCmd>{enum{WithNetSerializer=true,WithCopy=true};};

// Ground witness uses a distinct Mover data type. Never change the bit
// length of the existing air/drop command based on a command-line flag.
USTRUCT()
struct FPWGv3AstGroundCheckCmd : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 GroundCheck=0;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3AstGroundCheckCmd(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override{
        return GroundCheck!=static_cast<const FPWGv3AstGroundCheckCmd&>(AuthorityState).GroundCheck;
    }
    virtual void Interpolate(const FMoverDataStructBase&,const FMoverDataStructBase&,float)override{GroundCheck=0;}
    virtual void Merge(const FMoverDataStructBase&)override{}
    virtual void Decay(float)override{GroundCheck=0;}
};
template<> struct TStructOpsTypeTraits<FPWGv3AstGroundCheckCmd>:TStructOpsTypeTraitsBase2<FPWGv3AstGroundCheckCmd>{enum{WithNetSerializer=true,WithCopy=true};};

// Distinct one-bit original ledge intent. Do not extend existing Air/Drop or Ground bit lengths.
USTRUCT()
struct FPWGv3AstHopCheckCmd : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 HopUp=0;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3AstHopCheckCmd(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override{
        return HopUp!=static_cast<const FPWGv3AstHopCheckCmd&>(AuthorityState).HopUp;
    }
    virtual void Interpolate(const FMoverDataStructBase&,const FMoverDataStructBase&,float)override{HopUp=0;}
    virtual void Merge(const FMoverDataStructBase&)override{}
    virtual void Decay(float)override{HopUp=0;}
};
template<> struct TStructOpsTypeTraits<FPWGv3AstHopCheckCmd>:TStructOpsTypeTraitsBase2<FPWGv3AstHopCheckCmd>{enum{WithNetSerializer=true,WithCopy=true};};

// Separate original down edge; retain the existing up/air/drop wire layouts.
USTRUCT()
struct FPWGv3AstHopDownCheckCmd : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 HopDown=0;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3AstHopDownCheckCmd(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override{
        return HopDown!=static_cast<const FPWGv3AstHopDownCheckCmd&>(AuthorityState).HopDown;
    }
    virtual void Interpolate(const FMoverDataStructBase&,const FMoverDataStructBase&,float)override{HopDown=0;}
    virtual void Merge(const FMoverDataStructBase&)override{}
    virtual void Decay(float)override{HopDown=0;}
};
template<> struct TStructOpsTypeTraits<FPWGv3AstHopDownCheckCmd>:TStructOpsTypeTraitsBase2<FPWGv3AstHopDownCheckCmd>{enum{WithNetSerializer=true,WithCopy=true};};

// Far Hop preserves the existing command formats. Direction is the real
// held original LedgeMovement sample, confirmation the exact preview token
// on an original CheckParkour edge. No confirmation is carried on decay.
USTRUCT()
struct FPWGv3AstReachCmd : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 Direction=0; // 0 neutral, 1 up, 2 down
    UPROPERTY() uint64 Confirm=0;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3AstReachCmd(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override{
        const auto& A=static_cast<const FPWGv3AstReachCmd&>(AuthorityState);
        return Direction!=A.Direction||Confirm!=A.Confirm;
    }
    virtual void Interpolate(const FMoverDataStructBase&,const FMoverDataStructBase&,float)override{Direction=0;Confirm=0;}
    virtual void Merge(const FMoverDataStructBase&)override{}
    virtual void Decay(float)override{Direction=0;Confirm=0;}
};
template<> struct TStructOpsTypeTraits<FPWGv3AstReachCmd>:TStructOpsTypeTraitsBase2<FPWGv3AstReachCmd>{enum{WithNetSerializer=true,WithCopy=true};};

// BackHop has its own command: 0 neutral, 1 new original BPC edge, 2 held.
// Do not change the existing Air/Ground/vertical Hop wire layouts.
USTRUCT()
struct FPWGv3AstBackHopCheckCmd : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 Intent=0;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3AstBackHopCheckCmd(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override{
        return Intent!=static_cast<const FPWGv3AstBackHopCheckCmd&>(AuthorityState).Intent;
    }
    virtual void Interpolate(const FMoverDataStructBase&,const FMoverDataStructBase&,float)override{Intent=0;}
    virtual void Merge(const FMoverDataStructBase&)override{}
    virtual void Decay(float)override{Intent=0;}
};
template<> struct TStructOpsTypeTraits<FPWGv3AstBackHopCheckCmd>:TStructOpsTypeTraitsBase2<FPWGv3AstBackHopCheckCmd>{enum{WithNetSerializer=true,WithCopy=true};};

// Native Mover sync data: carry and clock survive prediction rollback.
USTRUCT()
struct FPWGv3PlanarSyncState : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() bool bClockValid=false;
    UPROPERTY() double WorldOffsetMs=0;
    UPROPERTY() double EndWorldMs=0;
    UPROPERTY() int32 Revision=1;
    UPROPERTY() FVector Carry=FVector::ZeroVector;
    UPROPERTY() int64 SupportId=0;
    UPROPERTY() int32 SupportRevision=0;
    UPROPERTY() FVector Anchor=FVector::ZeroVector;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3PlanarSyncState(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override;
    virtual void Interpolate(const FMoverDataStructBase& From,const FMoverDataStructBase& To,float Pct)override;
};
template<> struct TStructOpsTypeTraits<FPWGv3PlanarSyncState>:TStructOpsTypeTraitsBase2<FPWGv3PlanarSyncState>{enum{WithNetSerializer=true,WithCopy=true};};

// Compact, frame-bound dynamic world seed, only emitted by the opt-in D32 pilot.
// This is a portable pose/command reconstruction, NOT a native Box2D snapshot.
USTRUCT()
struct FPWGv3D32BodySeed
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=0;
    UPROPERTY() uint8 Kind=0; // 0 box, 1 sphere, 2 pawn
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() FVector Velocity=FVector::ZeroVector;
    UPROPERTY() float HX=0;
    UPROPERTY() float HZ=0;
    UPROPERTY() float Mass=0;
    UPROPERTY() float Angle=0;
    UPROPERTY() float Omega=0;
    UPROPERTY() float Target=0;
    UPROPERTY() float Jump=0;
    UPROPERTY() int32 LastCommandFrame=0;
    UPROPERTY() bool bActive=false;
};
USTRUCT()
struct FPWGv3D32SyncState : public FMoverDataStructBase
{
    GENERATED_BODY()
    UPROPERTY() uint8 ProtocolVersion=2;
    UPROPERTY() bool bAuthorityBundle=false;
    bool bColdReseed=false; // local diagnostic only
    int32 LocalResyncTicks=0; // local NP history; not a new physics frame or wire data
    int32 J3LastAuthorityFrame=0; // local-only receipt horizon, never serialized
    TWeakPtr<d32::terrain::j3::ExactReceiptInbox> J3ExactInbox; // bound to this actual local AP, never serialized
    UPROPERTY() int32 GeometryRevision=1;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() int32 Frame=0;
    UPROPERTY() int32 NativeOrigin=INDEX_NONE;
    UPROPERTY() int32 Revision=0;
    UPROPERTY() int32 OwnId=0;
    UPROPERTY() float PendingTarget=0;
    UPROPERTY() float PendingJump=0;
    UPROPERTY() bool bPendingActive=false;
    // Development traversal NP9 extension: next fixed-frame disposition.
    // No target/asset/force supplied by input or another replication path.
    enum : uint8 { AstNone=0,AstStart=1,AstContinue=2,AstRelease=3 };
    UPROPERTY() uint8 PendingAstTransition=AstNone;
    UPROPERTY() TArray<FPWGv3D32BodySeed> Bodies;
    // Protocol 3: bounded existing TopologyWire32 receipt. Protocol 2 stays byte-for-byte unchanged.
    UPROPERTY() TArray<uint8> J3Topology;
    bool Valid() const;
    virtual UScriptStruct* GetScriptStruct() const override{return StaticStruct();}
    virtual FMoverDataStructBase* Clone() const override{return new FPWGv3D32SyncState(*this);}
    virtual bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess) override;
    virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState)const override;
    virtual void Interpolate(const FMoverDataStructBase& From,const FMoverDataStructBase& To,float Pct)override;
};
template<> struct TStructOpsTypeTraits<FPWGv3D32SyncState>:TStructOpsTypeTraitsBase2<FPWGv3D32SyncState>{enum{WithNetSerializer=true,WithCopy=true};};

// Adapter registered only in the opt-in Sandbox simulation FSM.
// The real AST mode instances stay in UMoverComponent::MovementModes and
// remain the owner of all BP settings, speed/gait, transition and intent logic.
UCLASS(Transient)
class UPWGv3PlanarMode : public UBaseMovementMode, public IMoverInputProducerInterface
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient)
    TObjectPtr<UBaseMovementMode> Original;
    bool bWalking=false;
    FName ModeName;
    // Diagnostic ring only; never drives simulation or contacts.
    struct FPredictedPose{int32 Frame=INDEX_NONE; double TimeMs=-1; FVector Position=FVector::ZeroVector;};
    TArray<FPredictedPose> Predicted;
    int32 RollbackCount=0,MatchedCorrections=0,ResimTicks=0;
    double MaxCorrectionCm=0;
    double ObservedEventMs=0; // diagnostic receipt guard, not simulation state
    double D32AwaitSince=0; // watchdog only; never drives a solver tick
#if PWGV3_WITH_BOX2D32
    // Per-pawn native initialization receipt, not a D32 seed or a network correction.
    TOptional<FMoverSyncState> D32NativeInitialState;
    bool bD32NativeTickSeen=false;
    bool bD32NativeBootstrapUsed=false;
    // Opt-in repair receipt: same newly installed AP instance, one pre-input callback.
    bool bD32PreInputArmed=false,bD32PreInputAttempted=false;
    int32 D32PreInputPawnEpoch=INDEX_NONE,D32PreInputReadyEpoch=INDEX_NONE,D32PreInputFrame=INDEX_NONE;
    TWeakObjectPtr<const UObject> D32PreInputLiaison,D32PreInputUpdated;
    // Opt-in observational reset probe; never read by simulation/hold logic.
    int32 D32ProbePawnEpoch=INDEX_NONE,D32ProbeReadyEpoch=INDEX_NONE;
    TWeakObjectPtr<const UObject> D32ProbeLiaison,D32ProbeUpdated;
    int32 D32ProbeRecords=0,D32ProbeLastOffset=INDEX_NONE;
    uint32 D32ProbeLastMask=0;
#endif
    // Pending local event belongs to this single existing producer. Cleared
    // on every ProduceInput, possession/epoch mismatch or reset; never read by sim.
    bool bAstAirCheck=false,bAstRouteReported=false,bAstProduceReported=false;
    bool bAstDropCheck=false,bAstGroundCheck=false;
    uint64 AstReachConfirm=0;
    int8 AstHopCheck=0,AstHopHeld=0; // signed original direction, one request per edge
    bool bAstBackHopCheck=false,bAstBackHopHeld=false;
    uint64 AstLastBackHopSampleFrame=MAX_uint64;
    uint64 AstLastLedgeScheduleFrame=MAX_uint64; // bounded local fallback attempt, not replicated
    TWeakObjectPtr<AController> AstHopController;
    int32 AstHopPawnEpoch=INDEX_NONE,AstHopReadyEpoch=INDEX_NONE;
    uint64 AstLastDropFrame=MAX_uint64;
    uint64 AstLastIntegratedHangFrame=MAX_uint64;
    int32 AstLastGate=INDEX_NONE,AstLastSchedule=INDEX_NONE;
    TWeakObjectPtr<AController> AstInputController;
    int32 AstInputPawnEpoch=INDEX_NONE,AstInputReadyEpoch=INDEX_NONE;
    virtual void ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult) override;
    virtual void OnRegistered(const FName Name,const FMoverSimContext& Context) override;
    virtual void OnUnregistered(const FMoverSimContext& Context) override;
    virtual void Activate(const FMoverEventContext& Context,FName Prev,const FMoverSimContext& SimContext,const FMoverTickStartData& Start,FMoverSyncState* Sync,FMoverAuxStateContext* Aux) override;
    virtual void Deactivate(const FMoverEventContext& Context,FName Next,const FMoverSimContext& SimContext) override;
    virtual void Activate_External(const FMoverEventContext& Context) override;
    virtual void Deactivate_External(const FMoverEventContext& Context) override;
    virtual void GenerateMove_Implementation(const FMoverSimContext& Context,const FMoverTickStartData& Start,const FMoverTimeStep& Time,FProposedMove& Out) const override;
    virtual void SimulationTick_Implementation(const FSimulationTickParams& Params,FMoverTickEndData& Out) override;
    virtual bool HasGameplayTag(FGameplayTag Tag,bool bExact) const override;
    virtual void GetGameplayTags(FGameplayTagContainer& Tags) const override;
};
namespace PWGv3PhysicsRuntime {
bool InstallAstInputHooks(const void* Module);
void RemoveAstInputHooks(const void* Module);
bool NativeAstInputRequested();
void PlaceIntegratedAstProducerLast(APawn* Pawn);
bool IsRequested();
bool IsProbeRequested();
void Observe(APawn* Pawn,UMoverComponent& Mover,FJsonObject& State,double FrameMs);
bool Install(APawn* Pawn,UMoverComponent& Mover);
bool IsInstalled(const UMoverComponent& Mover);
}
