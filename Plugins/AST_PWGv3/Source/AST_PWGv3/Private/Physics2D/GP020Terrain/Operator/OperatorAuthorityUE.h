#pragma once
#include "CoreMinimal.h"
class APWGv3SandboxGameMode;
namespace PWGv3J3UE {
// Host-owned, non-reflected, local-only. No RPC or command-line approval.
class FOperatorSession final {
    struct FImpl;
    TUniquePtr<FImpl> Impl;
public:
    explicit FOperatorSession(APWGv3SandboxGameMode& GM);
    ~FOperatorSession();
    void Begin(bool reconnect);
    void Poll();
};
}
