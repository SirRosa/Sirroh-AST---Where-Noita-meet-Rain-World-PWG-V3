#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SaveGame.h"
#include "PWGv3J3Transport.h"
#include "PWGv3SandboxGameMode.generated.h"

namespace d32 { namespace terrain { namespace j3 { template<class Handle> struct VerifiedConnection; } } }
namespace PWGv3J3UE { struct FWeakNativeObject; }
namespace pwg { namespace field { namespace a2 { namespace f5 { class IRotationTrustSupervisor; } } } }
class FJsonObject;
class FPWGv3D2Runtime;
class FPWGv3SandboxPanelService;

// GP050 product admission only; legacy admission messages unchanged.
USTRUCT()
struct FPWGv3J3ProductOffer
{
    GENERATED_BODY()
    UPROPERTY() uint64 W0=0;
    UPROPERTY() uint64 W1=0;
    UPROPERTY() uint64 W2=0;
    UPROPERTY() uint64 W3=0;
    UPROPERTY() uint64 W4=0;
    UPROPERTY() uint64 W5=0;
    UPROPERTY() uint64 W6=0;
    UPROPERTY() uint64 W7=0;
    UPROPERTY() uint64 W8=0;
    UPROPERTY() uint64 W9=0;
    UPROPERTY() uint16 Tail=0;
    bool operator==(const FPWGv3J3ProductOffer& O)const{return W0==O.W0&&W1==O.W1&&W2==O.W2&&W3==O.W3&&W4==O.W4&&W5==O.W5&&W6==O.W6&&W7==O.W7&&W8==O.W8&&W9==O.W9&&Tail==O.Tail;}
};
// J2 content offer on the actual owner channel; no server native handles.
USTRUCT()
struct FPWGv3J3J2Offer {
    GENERATED_BODY()
    UPROPERTY() FPWGv3J3Admission Admission;
    UPROPERTY() FPWGv3J3ProductOffer Profile;
    UPROPERTY() FGuid Session;
    UPROPERTY() int32 FieldEpoch=0;
    UPROPERTY() int64 Generation=0;
    UPROPERTY() int64 Serial=0;
    UPROPERTY() int64 FirstWireSerial=0;
    UPROPERTY() int64 BaseTx=0;
    UPROPERTY() uint64 D0=0;
    UPROPERTY() uint64 D1=0;
    UPROPERTY() uint64 D2=0;
    UPROPERTY() uint64 D3=0;
    UPROPERTY() uint8 Version=1;
    bool Valid()const{return Version==1&&Admission.Valid()&&Session.IsValid()&&FieldEpoch==Admission.Epoch&&Generation>0&&Serial>0&&FirstWireSerial>0&&BaseTx>0&&BaseTx<=MAX_int32&&(D0||D1||D2||D3);}
    bool operator==(const FPWGv3J3J2Offer& O)const{return Admission==O.Admission&&Profile==O.Profile&&Session==O.Session&&FieldEpoch==O.FieldEpoch&&Generation==O.Generation&&Serial==O.Serial&&FirstWireSerial==O.FirstWireSerial&&BaseTx==O.BaseTx&&D0==O.D0&&D1==O.D1&&D2==O.D2&&D3==O.D3&&Version==O.Version;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;if(Ar.IsSaving()&&!Valid())return false;
        Ar<<Version<<Session<<FieldEpoch<<Generation<<Serial<<FirstWireSerial<<BaseTx<<D0<<D1<<D2<<D3;
        auto& A=Admission;Ar<<A.World<<A.Epoch<<A.Recipient<<A.Seed<<A.Bottom<<A.Thickness<<A.Half;
        for(auto* M:{&A.First,&A.Second})Ar<<M->Player<<M->Generation<<M->Capsule<<M->Radius<<M->Half<<M->Mass;
        auto& P=Profile;Ar<<P.W0<<P.W1<<P.W2<<P.W3<<P.W4<<P.W5<<P.W6<<P.W7<<P.W8<<P.W9<<P.Tail;
        if(Ar.IsError()||!Valid()){Ar.SetError();return false;}bOutSuccess=true;return true;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3J2Offer>:TStructOpsTypeTraitsBase2<FPWGv3J3J2Offer>{enum{WithNetSerializer=true,WithCopy=true};};
// Same cooperative actual NP readback schema, separately typed J2 lane.
// ReleaseFrame is zero for initial AP alignment, positive only for the
// server's subsequent native release and AP's final observation echo.
USTRUCT()
struct FPWGv3J3J2Alignment {
    GENERATED_BODY()
    UPROPERTY() FPWGv3J3PreparedAlignedReceipt Receipt;
    UPROPERTY() int32 ReleaseFrame=0;
    bool Valid()const{return Receipt.Valid()&&(ReleaseFrame==0||ReleaseFrame>Receipt.Authority.Frame);}
    bool operator==(const FPWGv3J3J2Alignment& X)const{return Receipt==X.Receipt&&ReleaseFrame==X.ReleaseFrame;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;if(Ar.IsSaving()&&!Valid())return false;
        auto& R=Receipt;
        for(auto* T:{&R.Offer,&R.Authority,&R.Output})Ar<<T->Serial<<T->Frame<<T->DigestA<<T->DigestB;
        Ar<<R.Epoch<<R.Generation<<R.Revision<<R.NativeOrigin<<R.Capsule<<R.Transaction<<ReleaseFrame;
        if(Ar.IsError()||!Valid()){Ar.SetError();return false;}bOutSuccess=true;return true;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3J2Alignment>:TStructOpsTypeTraitsBase2<FPWGv3J3J2Alignment>{enum{WithNetSerializer=true,WithCopy=true};};

UCLASS()
class AST_PWGV3_API UPWGv3ProbeSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FString Payload;
};

// Server-authored cosmetic snapshot only; no admission, NP or movement input.
USTRUCT()
struct FPWGv3CosmeticPhase
{
    GENERATED_BODY()
    UPROPERTY() uint32 Serial=0;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() FName Asset=NAME_None;
    UPROPERTY() float ServerTime=0;
    UPROPERTY() float Time=0;
    UPROPERTY() float Rate=0;
    UPROPERTY() float X=0;
    UPROPERTY() float VX=0;
    UPROPERTY() uint8 Mirror=0;
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess)
    {
        Ar<<Serial<<Epoch<<Asset<<ServerTime<<Time<<Rate<<X<<VX<<Mirror;
        bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3CosmeticPhase>:TStructOpsTypeTraitsBase2<FPWGv3CosmeticPhase>{enum{WithNetSerializer=true,WithCopy=true};};

UCLASS()
class AST_PWGV3_API APWGv3SandboxPlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated, BlueprintReadOnly) FString ConnectionId;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 PawnEpoch = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) FString ProfileId;
    UPROPERTY(Replicated, BlueprintReadOnly) FString PersistentPlayerId;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 PersistenceMarker = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) FString PersistenceRequestStatus;
    // Owner-only server-authored denial witness, not a grant or admission.
    UPROPERTY(Replicated) FString D2RoleDeniedReceipt;
    UPROPERTY(Replicated) FPWGv3CosmeticPhase CosmeticPhase;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

// F owns actual fixture application; these replicated observations are not a reset implementation.
UCLASS()
class AST_PWGV3_API APWGv3SandboxGameState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated, BlueprintReadOnly) bool bFixtureReady = false;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 EffectiveSeed = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) FString EffectiveScenario;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 ReadyEpoch = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) FString WorldId;
    UPROPERTY(Replicated, BlueprintReadOnly) FString SessionId;
    UPROPERTY(Replicated, BlueprintReadOnly) bool bPersistenceEnabled = false;
    // GP-020 bounded, authority-authored fixture event. Zero = unscheduled.
    UPROPERTY(Replicated) int32 PhysicsFixtureStartMs = 0;
    UPROPERTY(Replicated) int32 PhysicsDeniedRequests = 0;
    UFUNCTION(BlueprintCallable) bool BeginFixtureReset();
    UFUNCTION(BlueprintCallable) bool CommitFixtureReady(int32 Seed, const FString& Scenario);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
    bool bEverCommitted = false;
    bool bResetPending = false;
};

// Separate opt-in v1 tool intent; legacy J3 RPC/bytes remain unchanged.
USTRUCT()
struct FPWGv3GP050ToolRequest
{
    GENERATED_BODY()
    UPROPERTY() FGuid Session;
    UPROPERTY() int64 World=0;
    UPROPERTY() int64 FieldEpoch=0;
    UPROPERTY() int64 DomainEpoch=0;
    UPROPERTY() int64 Tx=0;
    UPROPERTY() int64 Tick=0;
    UPROPERTY() int64 Sequence=0;
    UPROPERTY() int32 PawnGeneration=0;
    UPROPERTY() int32 ToolId=1;
    UPROPERTY() int32 ToolRevision=1;
    UPROPERTY() int64 ChunkX=0;
    UPROPERTY() int64 ChunkZ=0;
    UPROPERTY() int32 CellX=0;
    UPROPERTY() int32 CellZ=0;
    UPROPERTY() int32 OffsetXmm=0;
    UPROPERTY() int32 OffsetZmm=0;
};

// Owner-only response to the existing tool channel. No write permission,
 // geometry, or client-supplied receipt enters the authoritative domain.
USTRUCT()
struct FPWGv3GP050ToolOutcome
{
    GENERATED_BODY()
    UPROPERTY() FGuid Session;
    UPROPERTY() int32 PawnGeneration=0;
    UPROPERTY() int64 DomainEpoch=0;
    UPROPERTY() int64 Sequence=0;
    UPROPERTY() uint64 RequestId=0;
    UPROPERTY() uint64 AcceptedTick=0;
    UPROPERTY() uint64 Tx=0;
    UPROPERTY() uint64 ActivationTick=0;
    UPROPERTY() uint8 Status=3;
    UPROPERTY() FString Root;
    UPROPERTY() FString Record;
};

UCLASS()
class AST_PWGV3_API APWGv3SandboxController : public APlayerController
{
    GENERATED_BODY()
public:
    APWGv3SandboxController();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnPossess(APawn* Pawn) override;
    virtual void AcknowledgePossession(APawn* Pawn) override;
    virtual void OnUnPossess() override;
    virtual void SetPawn(APawn* InPawn) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void PreProcessInput(const float DeltaTime,const bool bGamePaused) override;
    virtual void PostProcessInput(const float DeltaTime,const bool bGamePaused) override;
    virtual void SetControlRotation(const FRotator& NewRotation) override;
    void CloseSandboxPanel();
    // Native setup-only hitbox gate; no Blueprint or network entry.
    bool PermitInitialRoleBootstrapHit(FName Box);
    void AttachFixtureCamera();
    // Owner-only reliable J3 sandbox channel. No raw cells or player ID
    // are accepted in server RPCs; the server uses this actual controller.
    UFUNCTION(Client, Reliable) void ClientJ3Admission(const FPWGv3J3Admission& Admission);
    UFUNCTION(Client, Reliable) void ClientJ3TraversalAdmission(const FPWGv3J3Admission& Admission,uint8 Protocol);
    UFUNCTION(Server, Reliable) void ServerJ3TraversalReady(int32 Epoch,uint8 Protocol);
    UFUNCTION(Client, Reliable) void ClientJ3ProductAdmission(const FPWGv3J3Admission& Admission,uint8 Protocol,const FPWGv3J3ProductOffer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3ProductReady(int32 Epoch,uint8 Protocol,const FPWGv3J3ProductOffer& Offer);
    UFUNCTION(Client, Reliable) void ClientJ3TraversalDependency(const FPWGv3J3TraversalDependencyOffer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3TraversalDependencyAck(const FPWGv3J3TraversalDependencyAck& Ack);
    UFUNCTION(Client, Reliable) void ClientJ3AttachedAdmission(const FPWGv3J3AttachedOffer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3AttachedReady(const FPWGv3J3AttachedOffer& Offer);
    // Reset control stays on the same owning reliable channel, separate from gameplay.
    UFUNCTION(Client, Reliable) void ClientJ3ResetClose(const FPWGv3J3AttachedOffer& OldOffer,const FGuid& ResetId);
    UFUNCTION(Server, Reliable) void ServerJ3ResetClosed(const FPWGv3J3AttachedOffer& OldOffer,const FGuid& ResetId);
    UFUNCTION(Server, Reliable) void ServerJ3ResetReady(const FPWGv3J3AttachedOffer& Offer,const FGuid& ResetId);
    UFUNCTION(Server, Reliable) void ServerJ3ResetPartAck(const FGuid& ResetId,int32 Epoch,int64 Serial,uint16 Index);
    UFUNCTION(Server, Reliable) void ServerJ3ResetInstalled(const FPWGv3J3AttachedOffer& Offer,const FGuid& ResetId,int64 Serial,int64 Transaction,const TArray<uint8>& Field,const TArray<uint8>& Receipt);
    UFUNCTION(Client, Reliable) void ClientJ3ResetPrepareResume(const FPWGv3J3ResetResumePoint& Point);
    UFUNCTION(Server, Reliable) void ServerJ3ResetResumePrepared(const FPWGv3J3ResetResumePoint& Point);
    UFUNCTION(Client, Reliable) void ClientJ3ResetPrepareRelease(const FPWGv3J3ResetResumePoint& Point);
    UFUNCTION(Server, Reliable) void ServerJ3ResetReleaseAck(const FPWGv3J3ResetResumePoint& Point);
    UFUNCTION(Client, Reliable) void ClientJ3Part(const FPWGv3J3Part& Part);
    UFUNCTION(Client, Reliable) void ClientJ3R3Offer(const FPWGv3J3R3Offer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3R3Ready(const FPWGv3J3R3Offer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3R3Presented(const FPWGv3J3R3Offer& Offer);
    UFUNCTION(Client, Reliable) void ClientJ3R3PermitNeutral(const FPWGv3J3R3Offer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3R3Aligned(const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output);
    UFUNCTION(Client, Reliable) void ClientJ3R3Activated(const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output);
    UFUNCTION(Client, Reliable) void ClientJ3J2Offer(const FPWGv3J3J2Offer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3J2OfferAck(const FPWGv3J3J2Offer& Offer);
    UFUNCTION(Client, Reliable) void ClientJ3J2Barrier(const FPWGv3J3J2Control& Msg);
    UFUNCTION(Server, Reliable) void ServerJ3J2Aligned(const FPWGv3J3J2Alignment& Alignment);
    UFUNCTION(Client, Reliable) void ClientJ3J2Released(const FPWGv3J3J2Alignment& Alignment);
    UFUNCTION(Server, Reliable) void ServerJ3J2Control(const FPWGv3J3J2Control& Msg);
    UFUNCTION(Client, Reliable) void ClientJ3J2Fragment(const FPWGv3J3J2Fragment& Fragment);
    UFUNCTION(Client, Reliable) void ClientJ3PreparedContract(const FPWGv3J3PreparedContractOffer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3PreparedContractReady(int64 Serial);
    // Peer presentation report on its existing owned channel, not an auth
    // grant or a command to activate the solver.
    UFUNCTION(Server, Reliable) void ServerJ3PreparedPresented(int64 Serial);
    UFUNCTION(Client, Reliable) void ClientJ3PreparedPair(const FPWGv3J3PreparedPairOffer& Offer);
    UFUNCTION(Server, Reliable) void ServerJ3PreparedPairStaged(const FPWGv3J3PreparedPairTag& Tag);
    UFUNCTION(Client, Reliable) void ClientJ3PreparedPairCommit(const FPWGv3J3PreparedPairTag& Tag,int32 LiveFrame);
    UFUNCTION(Server, Reliable) void ServerJ3PreparedAligned(const FPWGv3J3PreparedAlignedReceipt& Receipt);
    UFUNCTION(Client, Reliable) void ClientJ3PreparedActivated(const FPWGv3J3PreparedAlignedReceipt& Receipt);
    UFUNCTION(Client, Reliable) void ClientJ3PreparedPart(const FPWGv3J3PreparedPart& Part);
    UFUNCTION(Server, Reliable) void ServerJ3PreparedPartAck(int64 Serial,uint16 Index);
    UFUNCTION(Server, Reliable) void ServerJ3Ready(int32 Epoch);
    UFUNCTION(Server, Reliable) void ServerJ3PartAck(int64 Serial,uint16 Index);
    UFUNCTION(Server, Reliable) void ServerJ3Installed(int64 Serial,int64 Transaction);
    UFUNCTION(Server, Reliable) void ServerJ3Resync(int64 Serial);
    UFUNCTION(Server, Reliable) void ServerJ3Removal(int64 Transaction,int64 Tick,int64 Nonce);
    UFUNCTION(Server, Reliable) void ServerGP050Tool(const FPWGv3GP050ToolRequest& Request);
    UFUNCTION(Client, Reliable) void ClientGP050ToolOutcome(const FPWGv3GP050ToolOutcome& Outcome);
    bool J3LocalWriterReady()const{return bWriterObservationValid&&!bLegacyWritersActive;}
    // Native local controller operation; no new RPC or Blueprint exposure.
    bool RequestLocalJ3Removal(bool bAdjacent=false);
    // D: call only from observed local writer lifecycle, never from launch flags.
    bool RecordWriterObservation(bool bLegacyActive, const TArray<FString>& PhysicalWriterPaths);
private:
    UFUNCTION(Server, Reliable) void ServerD2SaveDenialProbe();
    // No geometry/time payload is accepted from a remote player.
    UFUNCTION(Server, Reliable) void ServerGP020MutationProbe();
    TOptional<FPWGv3J3R3Offer> J3PendingR3Offer;
    bool bJ3R3AdmissionAccepted=false;
    TOptional<FPWGv3J3Admission> J3PendingAdmission;
    uint8 J3PendingTraversalProtocol=0;
    TOptional<FPWGv3J3ProductOffer> J3PendingProductOffer;
    TOptional<FPWGv3J3AttachedOffer> J3PendingAttached;
    bool bJ3AdmissionAccepted=false;
    int64 J3Nonce=0;
    TOptional<FPWGv3GP050ToolRequest> GP050RetryProbe;
    bool bGP050RetrySent=false;
    bool bGP020DeniedOnce=false;
    int32 GP020FpsCap=0;
    // Development-only isolated course driver. No desktop automation,
    // input RPC, console command, or movement-authority writes.
    void TickStepCourseAuto(bool bGamePaused);
    void StepCourseAutoRelease();
    // Separate R3 passage-only driver; archive/admission/mutation gates unchanged.
    void TickR3PassageAuto(bool bGamePaused);
    int32 R3AutoPhase=0,R3AutoPawnEpoch=INDEX_NONE;
    double R3AutoSince=0.,R3AutoStableSince=0.;
    bool bR3AutoToolAck=false;
    int32 StepAutoPhase=0,StepAutoPawnEpoch=INDEX_NONE;
    double StepAutoSince=0.,StepAutoStartX=0.,StepAutoPeakSpeed=0.;
    FKey StepAutoMoveKey,StepAutoSprintKey;
    bool bStepAutoSprintDown=false,bStepAutoCaptureA=false,bStepAutoCaptureB=false;
    // Optional bounded temporal observation of actual screenshot draws.
    FDelegateHandle StepTemporalHandle;
    TWeakObjectPtr<APawn> StepTemporalSubject;
    FString StepTemporalPending;
    uint64 StepTemporalRequestFrame=0;
    int32 StepTemporalPhase=0,StepTemporalIndex=0,StepTemporalLocalCount=0,StepTemporalRemoteCount=0;
    double StepTemporalNext=0.;
    bool bStepTemporalPeerArrived=false;
    int32 StepTemporalPeerRoute=3;
    bool ScheduleGP020Fixture();
    bool bD2SaveProbeSent = false;
    bool bAcceptingRoleWriterEvidence = false;
    TMap<FString,double> SeenRoleDenials;
    TSet<FString> ConsumedRoleDenials;
    int32 ObservedWriterPawnEpoch = INDEX_NONE;
    int32 ObservedWriterReadyEpoch = INDEX_NONE;
    double NextWriterPoll = 0;
    void PollD2WriterObservation(const APWGv3SandboxPlayerState& PS, const APWGv3SandboxGameState& GS);
    bool bClientProbe = false;
    bool bWriterObservationValid = false;
    bool bLegacyWritersActive = true;
    TArray<FString> ObservedWriterPaths;
    int32 PublishedReadyEpoch = INDEX_NONE;
    bool bPilotReadyPublished = false;
    bool bLoggedReady = false;
    double NextSampleTime = 0;
    int64 Sequence = 0;
    int64 PublicationFailures = 0;
    FString BridgeDir;
    TSharedPtr<FJsonObject> LastState;
    TWeakObjectPtr<APawn> BridgePawn;
    int32 LastReadyPawnEpoch = 0;
    bool bAwaitingPawnEpoch = false;
    bool bC2RespawnPending = false;
    void InvalidateReadiness(const TCHAR* Reason, bool bPossessionChanged);
    void C2RespawnProbe();
    void RefreshSandboxPanel();
    bool CanInitialRoleBootstrapPanel() const;
    bool bInitialRoleResetAttempted = false;
    bool bInitialRoleSaveAttempted = false;
    bool bPanelOpen = false;
    bool bPanelOldCursor = false;
};

namespace PWGv3J3UE { class FDeveloperInitialLoginUE; }
UCLASS()
class AST_PWGV3_API APWGv3SandboxGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APWGv3SandboxGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    FPWGv3SandboxPanelService* GetPanelService() const;
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal, const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual void Logout(AController* Exiting) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& Transform) override;
    static bool IsIsolatedSandbox(const UWorld* World, FString& Reason);
    bool IsGateOpen() const { return bGateOpen; }
    TSharedPtr<PWGv3J3UE::FDeveloperInitialLoginUE> GetDeveloperInitialLogin() const {return DeveloperInitialLogin;}
    // Server C++ only. Called by the approved authentication provider AFTER
    // independent exact-channel verification; never a reflected/client RPC.
    // This receives proof, it cannot authenticate or grant Login itself.
    bool AcceptJ3VerifiedConnection(const d32::terrain::j3::VerifiedConnection<PWGv3J3UE::FWeakNativeObject>& Proof);
    // Server C++ only: a separately provisioned independent trust authority.
    // No RPC, Blueprint or command-line trust bytes are accepted.
    bool BindR4Supervisor(TSharedPtr<pwg::field::a2::f5::IRotationTrustSupervisor> Provider);
    TSharedPtr<pwg::field::a2::f5::IRotationTrustSupervisor> TakeR4Supervisor();
private:
    TSharedPtr<pwg::field::a2::f5::IRotationTrustSupervisor> R4Supervisor;
    bool bR4SupervisorTaken=false;
    bool bGateOpen = false;
    TSharedPtr<FPWGv3D2Runtime> PersistenceRuntime;
    TSharedPtr<PWGv3J3UE::FDeveloperInitialLoginUE> DeveloperInitialLogin;
};
