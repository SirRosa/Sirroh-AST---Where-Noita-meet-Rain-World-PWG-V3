#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SaveGame.h"
#include "PWGv3J3Transport.h"
#include "PWGv3SandboxGameMode.generated.h"

class FJsonObject;
class FPWGv3D2Runtime;
class FPWGv3SandboxPanelService;

UCLASS()
class AST_PWGV3_API UPWGv3ProbeSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FString Payload;
};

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
    virtual void SetControlRotation(const FRotator& NewRotation) override;
    void CloseSandboxPanel();
    // Native setup-only hitbox gate; no Blueprint or network entry.
    bool PermitInitialRoleBootstrapHit(FName Box);
    void AttachFixtureCamera();
    // Owner-only reliable J3 sandbox channel. No raw cells or player ID
    // are accepted in server RPCs; the server uses this actual controller.
    UFUNCTION(Client, Reliable) void ClientJ3Admission(const FPWGv3J3Admission& Admission);
    UFUNCTION(Client, Reliable) void ClientJ3Part(const FPWGv3J3Part& Part);
    UFUNCTION(Server, Reliable) void ServerJ3Ready(int32 Epoch);
    UFUNCTION(Server, Reliable) void ServerJ3PartAck(int64 Serial,uint16 Index);
    UFUNCTION(Server, Reliable) void ServerJ3Installed(int64 Serial,int64 Transaction);
    UFUNCTION(Server, Reliable) void ServerJ3Resync(int64 Serial);
    UFUNCTION(Server, Reliable) void ServerJ3Removal(int64 Transaction,int64 Tick,int64 Nonce);
    bool J3LocalWriterReady()const{return bWriterObservationValid&&!bLegacyWritersActive;}
    // D: call only from observed local writer lifecycle, never from launch flags.
    bool RecordWriterObservation(bool bLegacyActive, const TArray<FString>& PhysicalWriterPaths);
private:
    UFUNCTION(Server, Reliable) void ServerD2SaveDenialProbe();
    // No geometry/time payload is accepted from a remote player.
    UFUNCTION(Server, Reliable) void ServerGP020MutationProbe();
    TOptional<FPWGv3J3Admission> J3PendingAdmission;
    bool bJ3AdmissionAccepted=false;
    int64 J3Nonce=0;
    bool bGP020DeniedOnce=false;
    int32 GP020FpsCap=0;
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
private:
    bool bGateOpen = false;
    TSharedPtr<FPWGv3D2Runtime> PersistenceRuntime;
};
