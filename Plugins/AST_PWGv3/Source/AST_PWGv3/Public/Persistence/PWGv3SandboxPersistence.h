#pragma once
#include "CoreMinimal.h"
#include "Persistence/PWGv3PersistenceCore.h"

class APWGv3SandboxGameMode;
class APWGv3SandboxController;
class FJsonObject;

// Native-only seam: owned by one authoritative Sandbox GameMode on its game thread.
// No UObject/subsystem auto-activation, RPC, Blueprint binding or v2 dependency.
class AST_PWGV3_API FPWGv3SandboxPersistence final
{
public:
    using FSnapshot = PWGv3Persistence::Snapshot;
    using FPlayer = PWGv3Persistence::Player;
    using EStatus = PWGv3Persistence::Status;
    struct FOperation
    {
        PWGv3Persistence::Result Storage;
        double DurationMs = 0.0;
        bool bLifecycleComplete = false;
    };

    // Call once after C2's actual physical probe/gate and verified map/net mode.
    // WorldId is chosen/provisioned by the trusted server, never a remote URL option.
    explicit FPWGv3SandboxPersistence(APWGv3SandboxGameMode& InOwner);
    EStatus Initialize(const FGuid& WorldId);
    bool IsEnabled() const { return bInitialized && bEnabled; }
    const FGuid& GetSessionId() const { return SessionId; }

    // D2 trusted supervisor verifies the test principal, provisions a 256-bit
    // random single-use token privately, and targets the actual server PC.
    // No RPC/URL/role-based profile selection. Redeem derives ConnectionId from PC.
    EStatus IssueBindingGrant(APWGv3SandboxController& PC, const FString& Token,
                              const FGuid& ProfileId, const FGuid& PersistentPlayerId);
    EStatus RedeemBindingGrant(APWGv3SandboxController& PC, const FString& Token);
    EStatus Unbind(APWGv3SandboxController& PC);
    EStatus Resolve(APWGv3SandboxController& PC, FPlayer& Out) const;

    // D2 private supervisor transport only: approved exact bytes, independent SHA256
    // verification, fresh process/root, before any identity binding; no path parameter.
    // Import does not apply the fixture and is not an input-ready or gameplay PASS.
    PWGv3Persistence::Result ImportVerified(const TArray<uint8>& Bytes);

    // F: native local-server operator gate for fixture-only reset/seed/scenario.
    // Validation only; no fixture changes and absolutely no storage side effects.
    EStatus ValidateFixtureRequest(const APWGv3SandboxController& Operator,
                                  int32 Seed, const FString& Scenario) const;

    // ServerPlayers comes from server-owned marker/disconnect cache (all known
    // profiles). Online X/Z and effective seed/scenario are captured here from UE.
    // FixtureMarker is an observed server fixture value, not an RPC payload.
    FOperation Save(APWGv3SandboxController& Operator, std::vector<FPlayer> ServerPlayers,
                    int32 FixtureMarker);
    // Native, in-memory, single-use witness; independent scope evidence is still mandatory.
    bool ConsumeRoleSaveEvidence(const APWGv3SandboxController& Operator,
                                 const FString& OperationId,const FString& PhysicalFile);

    // ApplyAndVerify is a native trusted D/F callback. It must return true only
    // after real successful fixture, markers, and pawn application/readback.
    // For asynchronous application D2 must extend lifecycle to finish at actual
    // readiness; do not pretend synchronous success or mark a queued load PASS.
    FOperation LoadAndApply(APWGv3SandboxController& Operator,
                            TFunctionRef<bool(const FSnapshot&)> ApplyAndVerify);

private:
    bool CheckContext() const;
    bool IsOperator(const APWGv3SandboxController& PC) const;
    bool IsServerPeer(const APWGv3SandboxController& PC) const;
    EStatus ObserveOnline(FSnapshot& Snapshot, bool bVerifyOnly) const;
    bool AppendLifecycle(const FString& OperationId, const TCHAR* Operation,
                         const TCHAR* Event, double MonoMs,
                         const PWGv3Persistence::Result* Result = nullptr,
                         double DurationMs = 0.0,
                         const TSharedPtr<FJsonObject>& RoleEvidence = {}) const;
    APWGv3SandboxGameMode& Owner;
    PWGv3Persistence::Store Store;
    PWGv3Persistence::Root Root;
    FGuid WorldId, SessionId;
    FString Nonce;
    bool bInitialized = false;
    bool bEnabled = false;
    bool bBusy = false;
    TFunction<bool(const APWGv3SandboxController&,const FString&,const FString&)> RoleSaveMatch;
};
