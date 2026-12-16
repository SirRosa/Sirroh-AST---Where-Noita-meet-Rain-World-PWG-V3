// GP-050 D1 -> D2/D3: server-only value contract, not a network ABI.
#pragma once
#include "WorldField/Field.h"
#include <cstdint>
#include <string>

namespace pwg::gp050 {
struct GameplayRequestKey {
    uint64_t principal=0; // existing admitted member, server-derived
    std::string connectionIncarnation; // exact server-owned connection identity
    uint64_t pawnGeneration=0,sequence=0;
    std::string sessionEpoch; // exact server-owned session ID, not hash
    uint64_t domainEpoch=0;
    bool operator==(const GameplayRequestKey&) const=default;
};
struct ToolTarget {
    field::Address cell{};
    // Millimetres from cell's lower X/Z edges, each in [0,cellSizeMm).
    uint16_t offsetXmm=0,offsetZmm=0;
};
struct ToolDefinition {
    uint32_t id=1,revision=1;
    uint32_t rangeMm=2000,radiusMm=250;
    uint32_t cooldownTicks=15,maxCells=512;
    uint32_t cost=0; // Sandbox v1; no progression or paid tool yet
};
inline constexpr ToolDefinition SandboxRemovalV1{};
struct ValidatedIntent {
    GameplayRequestKey key;
    uint64_t world=0,fieldEpoch=0,baseTx=0,intentTick=0,acceptedTick=0;
    ToolTarget target;
    ToolDefinition tool; // copied from server registry, never supplied by client
};
// Validation and request outcomes are distinct. Accepted does not imply Tx.
enum class IntakeCode : uint8_t {
    Accepted, WrongOwner, WrongEpoch, WrongTool, StaleTick, NotReady,
    NotAlive, NoPermission, OutOfRange, Occluded, Cooldown, InvalidTarget,
    DuplicateOrOld
};
}
