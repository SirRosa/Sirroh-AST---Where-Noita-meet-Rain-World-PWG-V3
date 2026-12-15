// GP-020-C: one authoritative Box2D world, opt-in sandbox only.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Physics2D/PWGv3MoverPhysics2D.h"
#include "PWGv3J3Transport.h"
#include "MoverSimulationTypes.h"
#include "PWGv3DynamicPlayground.generated.h"
namespace d32 { namespace terrain { namespace j3 { template<class Handle> struct VerifiedConnection; } } }
namespace PWGv3J3UE { struct FWeakNativeObject; struct FPreparedClientContract; class FDeveloperInitialLoginUE; }
class UNetConnection;
class UPoseableMeshComponent;
class APWGv3SandboxGameMode;
class FJsonObject;
class AGameModeBase;
class APWGv3SandboxGameState;
class AController;
class APlayerState;
class APWGv3SandboxController;
struct FPWGv3GP050ToolRequest;
struct FPWGv3J3ProductOffer;
struct FPWGv3J3J2Offer;
struct FPWGv3J3J2Alignment;
class FPWGv3SandboxPanelService;
struct FPWGv3D32SyncState;
struct FPWGv3AstVisual;
struct FPWGv3ContinuousStepRead;
struct FPWGv3AstBeamRead;
struct FPWGv3DynamicWorld;
struct FPWGv3D32Clock;
struct FPWGv3D32Prediction;
struct FPWGv3J3Client;
struct FPWGv3D32ClockState;
class FGP040RideViewport;
// Waiting does not own a physics step; NP must supply an authoritative correction.
enum class EPWGv3D32PredictResult : uint8 {Solved, AwaitAuthority, Rejected};

USTRUCT()
struct FPWGv3DynamicSample
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=0;
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() FVector Velocity=FVector::ZeroVector;
    UPROPERTY() float Angle=0;
    UPROPERTY() float AngularVelocity=0;
    UPROPERTY() float HalfX=0;
    UPROPERTY() float HalfZ=0;
    UPROPERTY() bool bBall=false;
    UPROPERTY() int32 Contacts=0;
    UPROPERTY() float Impulse=0;
    UPROPERTY() float Mass=0;
    UPROPERTY() int32 SnapshotSequence=0;
    UPROPERTY() bool bPawn=false;
    UPROPERTY() int32 PlayerId=INDEX_NONE;
    UPROPERTY() int32 WorldFrame=0;
    UPROPERTY() int32 WorldRevision=0;
    UPROPERTY() int32 WorldEpoch=0;
    UPROPERTY() bool bDriveIntent=false;
    UPROPERTY() float MinSeparation=0;
    UPROPERTY() float JointErrorCm=0;
    UPROPERTY() float ConstraintForceN=0;
    UPROPERTY() float DriveApplied=0;
    UPROPERTY() float DriveBudget=0;
    UPROPERTY() float PreVx=0;
    UPROPERTY() float AfterMotorVx=0;
    UPROPERTY() float TargetX=0;
    UPROPERTY() float PeakForceN=0;
    UPROPERTY() float PeakBudgetN=0;
    UPROPERTY() float PeakSpeedCm=0;
    UPROPERTY() int32 SupportId=0;
    UPROPERTY() int32 CommittedWorldFrame=INDEX_NONE;
    UPROPERTY() int32 NativeFrame=INDEX_NONE;
    UPROPERTY() FVector CommittedPosition=FVector::ZeroVector;
};
// Server-authored visual snapshot, never a simulation seed or input.
// Exactly 23 mapped world transforms, nine 16-bit values each.
// Position in half-centimeters, angles in 16-bit turns, scale in .001.
USTRUCT()
struct FPWGv3RigPose78 {
    GENERATED_BODY()
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() int32 Frame=0;
    UPROPERTY() int32 Revision=0;
    UPROPERTY() int32 Player=0;
    UPROPERTY() int32 Generation=0;
    UPROPERTY() bool bActive=false;
    UPROPERTY() TArray<int16> Packed;
    bool Valid()const;
    bool NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess);
    bool operator==(const FPWGv3RigPose78& A)const{
        return Epoch==A.Epoch&&Frame==A.Frame&&Revision==A.Revision&&Player==A.Player&&
            Generation==A.Generation&&bActive==A.bActive&&Packed==A.Packed;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3RigPose78>:TStructOpsTypeTraitsBase2<FPWGv3RigPose78>{
    enum{WithNetSerializer=true,WithIdenticalViaEquality=true};
};
UCLASS(Transient)
class APWGv3DynamicPlayground : public AActor
{
    GENERATED_BODY()
public:
    APWGv3DynamicPlayground();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static bool Requested();
    static bool NativeOnly();
    static bool J1Requested();
    static bool J3Requested();
    static bool J3AttachedRequested();
    static uint8 TraversalNPProtocolRequested();
    static bool TraversalNPRequested();
    static bool GP050ProductRequested();
    static bool R3PairRequested();
    static bool R3PairLiveRequested();
    bool AcceptJ3R3Offer(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer);
    bool J3R3Ready(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer);
    bool J3R3Presented(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer);
    bool J3R3PermitNeutral(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer);
    bool GP050R3OutcomeDomainMatches(const APWGv3SandboxController& Controller,int64 DomainEpoch)const;
    bool J3R3Aligned(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output);
    bool J3R3Activated(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output);
    // Native owner callbacks; no RPC or separate membership reservation.
    // C++ owner observation only; not an RPC or operator authorization.
    bool J2OperatorOwnerReady(const PWGv3J3UE::FDeveloperInitialLoginUE& Login)const;
    uint64 J2OperatorFieldRevision(const PWGv3J3UE::FDeveloperInitialLoginUE& Login)const;
    bool J2LivePreflight(const PWGv3J3UE::FDeveloperInitialLoginUE& Login,const FString& Options)const;
    bool J2LiveReserve(PWGv3J3UE::FDeveloperInitialLoginUE& Login,UNetConnection& Conn,const FString& Options);
    bool J2LiveSpawnTransform(PWGv3J3UE::FDeveloperInitialLoginUE& Login,APWGv3SandboxController& PC,const APawn& PawnClassDefault,const FTransform& Proposed,FTransform& Out);
    bool J2LiveBind(PWGv3J3UE::FDeveloperInitialLoginUE& Login,APWGv3SandboxController& PC);
    bool J2LiveCancel(PWGv3J3UE::FDeveloperInitialLoginUE& Login,const PWGv3J3UE::FWeakNativeObject& Channel);
    bool J2LiveCancelController(PWGv3J3UE::FDeveloperInitialLoginUE& Login,APWGv3SandboxController& PC);
    bool J2HostOfferAck(APWGv3SandboxController& Controller,const FPWGv3J3J2Offer& Offer);
    bool J2ClientOffer(APWGv3SandboxController& Controller,const FPWGv3J3J2Offer& Offer);
    bool J2ClientBarrier(APWGv3SandboxController& Controller,const FPWGv3J3J2Control& Msg);
    bool J2HostAligned(APWGv3SandboxController& Controller,const FPWGv3J3J2Alignment& Alignment);
    bool J2ClientReleased(APWGv3SandboxController& Controller,const FPWGv3J3J2Alignment& Alignment);
    bool J2HostControl(APWGv3SandboxController& Controller,const FPWGv3J3J2Control& Msg);
    bool J2ClientFragment(APWGv3SandboxController& Controller,const FPWGv3J3J2Fragment& Fragment);
    bool J1Interactive() const;
    bool NativeAstInputAdmitted(const APawn& Pawn,int32* Reason=nullptr)const;
    bool NativeAstVisual(const APawn& Pawn,FPWGv3AstVisual& Out,bool bPresentationOnly=false)const;
    bool ReadContinuousStep(const APawn& Pawn,FPWGv3ContinuousStepRead& Out)const;
    bool ReadContinuousStaticFloor(const APawn& Pawn,uint64 Frame,double XCm,double& ZCm,uint64& SurfaceKey)const;
    bool NativeAstBeam(const APawn& Pawn,double Right,double Forward,FPWGv3AstBeamRead& Out,bool bPresentationOnly=false)const;
    bool J3ResetBlocked() const{return J3ResetPhase!=EJ3ResetPhase::Idle;}
    bool ObserveJ3ResetHeldAP(UMoverComponent& M,const FSimulationTickParams& Params);
    void PublishJ3ResetHeldAuthority(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out,
                                     double MinGroundNormal,bool bWalking,FName WalkMode,FName AirMode);
    bool RequestJ1Removal(AController* Controller);
    bool AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission,uint8 TraversalProtocol=0,const FPWGv3J3ProductOffer* Product=nullptr);
    bool AcceptJ3AttachedAdmission(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer);
    bool J3AttachedReady(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer);
    bool ReceiveJ3Part(APWGv3SandboxController& Controller,const FPWGv3J3Part& Part);
    bool ReceiveJ3PreparedPart(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPart& Part);
    bool J3PreparedPartAck(APWGv3SandboxController& Controller,int64 Serial,uint16 Index);
    // Server owner starts only after independent client reservation pins
    // have been established. Not a client RPC or authorization.
    bool BeginJ3PreparedTransfer(APWGv3SandboxController& Controller,int64 Serial);
    // Non-reflected owner endpoints only. No raw offer/part establishes trust.
    bool DescribeJ3PreparedClient(APWGv3SandboxController& Controller,int64 Serial,PWGv3J3UE::FPreparedClientContract& Out)const;
    bool J3PreparedFieldPresented(APWGv3SandboxController& Controller,int64 Serial)const;
    bool J3PreparedResourcesReady(APWGv3SandboxController& Controller,int64 Serial)const;
    bool J3Ready(APWGv3SandboxController& Controller,int32 Epoch,uint8 TraversalProtocol=0,const FPWGv3J3ProductOffer* Product=nullptr);
    bool ReceiveJ3TraversalDependency(APWGv3SandboxController& Controller,const FPWGv3J3TraversalDependencyOffer& Offer);
    bool AckJ3TraversalDependency(APWGv3SandboxController& Controller,const FPWGv3J3TraversalDependencyAck& Ack);
    bool J3PartAck(APWGv3SandboxController& Controller,int64 Serial,uint16 Index);
    bool J3Installed(APWGv3SandboxController& Controller,int64 Serial,int64 Transaction);
    bool J3Resync(APWGv3SandboxController& Controller,int64 Serial);
    bool J3Removal(APWGv3SandboxController& Controller,int64 Transaction,int64 Tick,int64 Nonce);
    bool J3RemovalStamp(int64& Transaction,int64& Tick)const;
    bool GP050BuildToolRequest(const APWGv3SandboxController& Controller,FPWGv3GP050ToolRequest& Request,bool bAdjacent=false)const;
    bool GP050Tool(APWGv3SandboxController& Controller,const FPWGv3GP050ToolRequest& Request);
    static APWGv3DynamicPlayground* Find(UWorld* World);
    // Read-only readiness for the original standalone course input fixture.
    bool InitialStepCourseClockReady() const;
    bool Activate();
    // Called only by the authority Sandbox reset admission, before pawn destruction.
    bool PrepareD32FixtureReset(const APWGv3SandboxGameState& GS);
    bool SpawnNativeReference();
    bool IsReference() const{return bReference;}
    bool IsActive() const{return bActive;}
    bool Resolve(UMoverComponent& M,const FSimulationTickParams& Params,bool bWalking,double MinGroundNormal,PWGv3MoverPhysics2D::FResolvedTick& Out);
    bool ResolveD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,PWGv3MoverPhysics2D::FResolvedTick& Out,FPWGv3D32SyncState& Seed,bool& HostOnlyLocal,const FMoverSyncState& NativeOutput);
    static EPWGv3D32PredictResult PredictD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,PWGv3MoverPhysics2D::FResolvedTick& Out,FPWGv3D32SyncState& Seed);
    static bool AllowsScaledTransferWait(UMoverComponent& M,const FPWGv3D32SyncState& Prior);
    void Observe(FJsonObject& State) const;
    bool IsPendingD32Pawn(UMoverComponent& M) const;
    // Local Mover post-commit witness only; no RPC or authority grant.
    void ObservePreparedAlignedMoverOutput(UMoverComponent& M,const FMoverSyncState& Actual,int32 NativeFrame,bool bResim);
    // Standalone RIG: actual mode commit, followed by the supported Mover finalizer.
    void ObserveDesignedSPCommit64(UMoverComponent& M,const FMoverSyncState& Actual,int32 NativeFrame);
    bool IsDesignedRigActive66()const;
    bool IsDesignedRigMover77(const UMoverComponent& M)const;
    bool PublishDesignedRigOutput66(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out);
    bool IsRetiredJoiningD32Pawn(UMoverComponent& M,const FPWGv3D32SyncState* Prior) const;
    void TickD32Domain(int32 NativeFrame,int32 StepMs);
    // Driver state belongs only to the local NP scheduling model, not replicated physics.
    void InitializeSimulationState(FPWGv3D32ClockState* State,void* Aux);
    void FinalizeFrame(const FPWGv3D32ClockState*,const void*){}
    void RestoreFrame(const FPWGv3D32ClockState*,const void*){}
private:
    friend class APWGv3SandboxGameState;
    friend class APWGv3SandboxController;
    friend class FPWGv3SandboxPanelService;
    enum class EJ3ResetPhase : uint8 {Idle, AwaitOldAck, OldClosed, ApplyingFixture, NewFixtureReady, BootstrapPending, SnapshotTransfer, SnapshotInstalled, ResumeProposed, ResumeAgreed, ResumeCommitted, ClientClosed, ClientBootstrap, ClientSnapshotInstalled, ClientResumePrepared, ClientReleasePrepared, ClientAwaitAuthority, Failed};
    struct FResetParticipant {
        TWeakObjectPtr<APWGv3SandboxController> PC;
        TWeakObjectPtr<APlayerState> PS;
        TWeakObjectPtr<UObject> Pawn;
        TWeakObjectPtr<UObject> Channel;
        FString Connection;
        int32 Player=0, Generation=0;
        bool bLocal=false;
    };
    TArray<FResetParticipant> J3ResetParticipants;
    FString J3ResetScenario;
    bool bJ3ResetFixtureConsumed=false;
    bool bJ3ResetNativeAPEchoed=false;
    bool bJ3ResetResumeSent=false;
    EJ3ResetPhase J3ResetPhase=EJ3ResetPhase::Idle;
    TOptional<FPWGv3J3AttachedOffer> J3ResetOffer;
    TOptional<FPWGv3J3ResetResumePoint> J3ResetResumePoint;
    FGuid J3ResetId;
    TWeakObjectPtr<APWGv3SandboxController> J3ResetPeer;
    double J3ResetDeadline=0.;
    // Only the private opt-in local diagnostic entry may start this barrier.
    // The public fixture reset remains closed.
    void TryJ3ResetPilot(APWGv3SandboxController& Host);
    bool BeginJ3ResetBarrier(const APWGv3SandboxGameState& GS);
    bool CloseJ3ResetClient(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id);
    void AckJ3ResetClosed(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id);
    bool J3ResetPairCurrent()const;
    bool J3ResetRosterCurrent(bool bNew)const;
    bool CanApplySealedJ3Fixture(const APWGv3SandboxController& Operator)const;
    bool StartJ3NewFixture();
    bool PumpJ3ResetBootstrap();
    bool CanReceiveJ3ResetOffer(const APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer)const;
    bool IsJ3ResetClientTransfer(const APWGv3SandboxController& PC,int32 Epoch)const;
    void AckJ3ResetReady(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id);
    void AckJ3ResetPart(APWGv3SandboxController& PC,const FGuid& Id,int32 Epoch,int64 Serial,uint16 Index);
    void AckJ3ResetInstalled(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id,int64 Serial,int64 Tx,const TArray<uint8>& Field,const TArray<uint8>& Receipt);
    bool ResetResumeHostCurrent(const FPWGv3J3ResetResumePoint& Point,int32 ActiveNativeFrame=INDEX_NONE)const;
    bool ResetResumeClientCurrent(const FPWGv3J3ResetResumePoint& Point,int32& LastServerFrame)const;
    void PrepareJ3ResetResume(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point);
    void AckJ3ResetResumePrepared(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point);
    void PrepareJ3ResetRelease(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point);
    void AckJ3ResetRelease(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point);
    void FailJ3Reset(const TCHAR* Reason);
    void PumpJ3ResetBarrier();
    // Only the existing owning controller's future verified server RPC
    // handler may dispatch this endpoint. No public gameplay/part caller.
    bool ReceiveJ3PreparedContract(APWGv3SandboxController& Controller,const FPWGv3J3PreparedContractOffer& Offer);
    bool J3PreparedContractReady(APWGv3SandboxController& Controller,int64 Serial);
    bool J3PreparedPresented(APWGv3SandboxController& Controller,int64 Serial);
    bool ReceiveJ3PreparedPair(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPairOffer& Offer);
    bool J3PreparedPairStaged(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPairTag& Tag);
    bool PermitJ3PreparedPairCommit(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPairTag& Tag,int32 LiveFrame);
    bool J3PreparedAligned(APWGv3SandboxController& Controller,const FPWGv3J3PreparedAlignedReceipt& Receipt);
    bool J3PreparedActivated(APWGv3SandboxController& Controller,const FPWGv3J3PreparedAlignedReceipt& Receipt);
    bool AcceptJ3PreparedClient(APWGv3SandboxController& Controller,UNetConnection& VerifiedServer,
        const PWGv3J3UE::FPreparedClientContract& Contract,int32 RemainingMs);
    friend class APWGv3SandboxGameMode;
    bool AcceptJ3VerifiedConnection(APWGv3SandboxGameMode& Mode,
        const d32::terrain::j3::VerifiedConnection<PWGv3J3UE::FWeakNativeObject>& Proof);
    UFUNCTION()
    void OnDesignedSPFinalize64(const FMoverSyncState& SyncState,const FMoverAuxStateContext& AuxState);
    TWeakObjectPtr<UMoverComponent> DesignedFinalizeMover64;
    void UnbindDesignedSPFinalize64();
    TSharedPtr<FPWGv3DynamicWorld> Physics;
    TSharedPtr<FPWGv3D32Clock> D32Clock;
    TSharedPtr<FPWGv3D32Prediction> D32Prediction;
    TSharedPtr<FPWGv3J3Client> J3Client;
    FDelegateHandle D32LogoutHandle;
    FDelegateHandle J2PostFlushHandle;
    void PumpJ2AfterNetwork(UWorld* World,ELevelTick TickType,float Delta);
    int32 D32ClosedReadyEpoch=INDEX_NONE;
    int32 J3SendTraceSamples=0; double J3SendTraceNext=0.;
    void OnD32Logout(AGameModeBase* Mode,AController* Exiting);
    UPROPERTY(Replicated) bool bActive=false;
    UPROPERTY(Replicated) bool bReference=false;
    bool bSpawnedReference=false;
    UPROPERTY(Replicated) int32 Sequence=0;
    UPROPERTY(Replicated) TArray<FPWGv3DynamicSample> Samples;
    UPROPERTY(Replicated) FPWGv3RigPose78 RigPose78;
    TWeakObjectPtr<UPoseableMeshComponent> RigReplicaView78;
    TWeakObjectPtr<APawn> RigReplicaPawn78;
    TArray<FTransform> RigReplicaLocal78;
    int32 RigReplicaEpoch78=0,RigReplicaFrame78=0,RigReplicaRevision78=0;
    bool bRigReplicaOwnsTag78=false;
    double RigReplicaLastRx78=0;
    void ReleaseRigReplica78();
    void PresentRigReplica78();
    UPROPERTY(Replicated) float StepUs=0;
    UPROPERTY(Replicated) float BacklogMs=0;
    UPROPERTY(Replicated) int32 BodyCount=0;
    UPROPERTY(Replicated) int32 ContactCount=0;
    UPROPERTY(Replicated) int32 ReadyEpoch=0;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> BeamMeshView=nullptr;
    void PresentBeamMesh();
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> RidePlatformView=nullptr;
    TSharedPtr<FGP040RideViewport> RideViewport;
    int32 RideVisualEpoch=0,RideVisualFrame=0;
    void PresentRidePlatform();
    void ClearRidePlatform();
    void Draw() const;
};
