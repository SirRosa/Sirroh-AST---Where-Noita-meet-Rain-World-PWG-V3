#pragma once
#include "CoreMinimal.h"
#include "Persistence/PWGv3SandboxPersistence.h"
#include "SandboxPanel/PWGv3FixtureCore.h"

class APWGv3SandboxGameMode;
class APWGv3SandboxGameState;
class APWGv3SandboxController;
class APWGv3FixtureBlock;
class APWGv3DynamicPlayground;

// C2/D2 own actual AST/Mover lifecycle and identity/marker cache. F never
// teleports a Pawn, synthesizes an observation, replaces it, or binds input.
// All hooks are synchronous on the authority game thread; otherwise F2/D2
// must provide an explicit pending-operation implementation before integration.
struct FPWGv3FixtureLifecycle
{
    using FRequest = PWGv3Fixture::Request;
    using FSnapshot = FPWGv3SandboxPersistence::FSnapshot;
    // Prepare is observation/validation only, retains rollback data in owner.
    TFunction<bool(const FRequest&, const FSnapshot*)> Prepare;
    TFunction<bool()> Quiesce;
    // Reset: local operator StartX/Z; one remote peer StartX+200/Z, no Y lanes.
    // Apply safe authoritative X/Z spawn/restore for all peers and markers;
    // verify actual Mover/possession, capsule clearance, input and Y constraints.
    TFunction<bool(const FRequest&, const FSnapshot*)> ApplyAndObserve;
    TFunction<bool()> FinishAndObserve;
    TFunction<bool()> Rollback;
    // D2-owned all-known-profile marker/disconnect cache, not client data.
    TFunction<bool(std::vector<FPWGv3SandboxPersistence::FPlayer>&)> GatherServerPlayers;
    // Observational B bridge hooks only. End input_ready belongs to actual C/B
    // input-ready verification, NOT this fixture commit. No file I/O in F1.
    TFunction<void(const FString&, double)> ResetStarted;
    TFunction<void(const FString&, int32, double)> FixtureCommitted;
    TFunction<void(const FString&, PWGv3Fixture::Status, double)> ResetFailed;
    bool Ready() const {
        return Prepare && Quiesce && ApplyAndObserve && FinishAndObserve && Rollback;
    }
};

// One instance owned by C2/D2 GameMode; no auto-init, RPC, subsystem or storage.
// Owner and D outlive this instance. Call Shutdown explicitly during EndPlay
// before destroying D, after stopping panel use; detach HUD before teardown.
class AST_PWGV3_API FPWGv3SandboxPanelService final
{
public:
    using FRequest = PWGv3Fixture::Request;
    using FSnapshot = FPWGv3SandboxPersistence::FSnapshot;
    using FPlan = PWGv3Fixture::Plan;
    using EStatus = PWGv3Fixture::Status;
    using FOperation = FPWGv3SandboxPersistence::FOperation;
    FPWGv3SandboxPanelService(APWGv3SandboxGameMode& InOwner,
        FPWGv3SandboxPersistence& InPersistence, FPWGv3FixtureLifecycle InLifecycle);
    FPWGv3SandboxPanelService(const FPWGv3SandboxPanelService&) = delete;
    FPWGv3SandboxPanelService& operator=(const FPWGv3SandboxPanelService&) = delete;
    EStatus Reset(APWGv3SandboxController& Operator, const FRequest& Request);
    FOperation Save(APWGv3SandboxController& Operator);
    FOperation Load(APWGv3SandboxController& Operator);
    bool Shutdown();
    bool IsPersistenceEnabled() const { return Persistence.IsEnabled(); }
    bool ConsumeRoleSaveEvidence(const APWGv3SandboxController& Operator,
                                 const FString& OperationId,const FString& PhysicalFile)
    { return !IsBusy()&&!bStopped&&Persistence.ConsumeRoleSaveEvidence(Operator,OperationId,PhysicalFile); }
    const std::optional<FRequest>& EffectiveRequest() const { return Effective; }
    TOptional<int32> ObservedFixtureCount() const;
    TOptional<double> LastResetMs() const { return ResetMs; }
    const FString& LastStatus() const { return StatusText; }
    bool IsBusy() const { return bOperationActive || Transaction.IsBusy(); }
private:
    friend struct FPWGv3PanelTransactionHooks;
    friend class APWGv3DynamicPlayground;
    EStatus ResetSealedJ3(APWGv3SandboxController& Operator,const APWGv3DynamicPlayground& Dynamic);
    using FBlocks = TArray<TWeakObjectPtr<APWGv3FixtureBlock>>;
    PWGv3Fixture::Access AccessFor(const APWGv3SandboxController& Operator) const;
    EStatus ApplyAuthorized(APWGv3SandboxController& Operator,
        const FRequest& Request, const FSnapshot* Restore);
    bool SpawnBlocks(const FPlan& Plan, FBlocks& Out);
    bool ObserveBlocks(const FPlan& Plan, const FBlocks& Blocks) const;
    bool DestroyBlocks(FBlocks& Blocks);
    bool VerifyRestore(const FSnapshot& Restore) const;
    bool VerifyPlayers(const APWGv3SandboxController& Operator, const FRequest& Request,
        const TSet<FString>& ExpectedPeers, bool bRestore, bool bRequireInput) const;
    bool CapturePeers(TSet<FString>& Out) const;
    APWGv3SandboxGameMode& Owner;
    FPWGv3SandboxPersistence& Persistence;
    FPWGv3FixtureLifecycle Lifecycle;
    PWGv3Fixture::Transaction Transaction;
    FBlocks Owned, Staged;
    std::optional<FRequest> Effective;
    std::optional<FPlan> CurrentPlan;
    TOptional<double> ResetMs;
    FString StatusText = TEXT("NOT_READY: awaiting actual fixture");
    bool bPendingReady = false;
    bool bOperationActive = false;
    bool bStopped = false;
};
