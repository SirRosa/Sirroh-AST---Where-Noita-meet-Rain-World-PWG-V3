#pragma once
#include "CoreMinimal.h"

class APWGv3SandboxController;
class FPWGv3SandboxPanelService;

// Read-only observations. Optional means unavailable, never invented zero.
// B/E can consume these fields on their native cadence, no writes by F1.
struct AST_PWGV3_API FPWGv3SandboxPanelObservation
{
    TOptional<FVector> PositionCm;
    TOptional<double> YDriftCm, CapsuleRadiusCm, CapsuleHalfHeightCm;
    TOptional<double> AppDeltaMs, FixtureApplyMs, PingMs;
    TOptional<bool> PersistenceEnabled;
    FString ProfileId, PersistentPlayerId;
    TOptional<bool> Possessed, Grounded, PlaneEnabled, FixtureReady;
    TOptional<int32> PawnEpoch, ReadyEpoch, EffectiveSeed, FixtureCount, HandlerCount;
    FString CollisionMode, MovementMode, NetRole, ConnectionId, EffectiveScenario;
    TArray<FString> PeerIds;
    bool bPeersObserved=false;
    // Explicit limitations: no traversal action telemetry, no persistent
    // identity replication from F, no native CPU/GPU/memory/network counters.
    static FPWGv3SandboxPanelObservation Collect(const APWGv3SandboxController& PC,
        const FPWGv3SandboxPanelService* Service);
};
