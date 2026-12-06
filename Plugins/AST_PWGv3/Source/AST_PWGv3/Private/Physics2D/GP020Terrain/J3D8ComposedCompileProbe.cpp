// CP70: off-plugin compile-only template probe. No runtime entry point.
// Only a separately approved temporary UE transaction may stage this file.
#if defined(PWG_D8_PORTABLE_COMPILE_ONLY)
#include <cstdint>
namespace GP020D8CompileOnly {
struct FHandle {
    uint64_t Id=0;
    bool valid() const noexcept { return Id!=0; }
    bool operator==(const FHandle&) const=default;
};
}
#else
#include "CoreMinimal.h"
#if !PWGV3_WITH_BOX2D32
#error CP70 requires the existing pinned Box2D 3.2.0 build configuration
#endif
#include "Physics2D/GP020Terrain/J3NativeRegistryUE.h"
namespace GP020D8CompileOnly {
using FHandle=PWGv3J3UE::FWeakNativeObject;
}
#endif
#include "Physics2D/GP020Terrain/J3SessionCapability32.h"
#include "Physics2D/GP020Terrain/J3ClientJoinReplica32.h"
#include "Physics2D/GP020P3/RigBoundary32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3AttachedFixture32.h"
#if !defined(PWG_D8_PORTABLE_COMPILE_ONLY)
#include "Physics2D/GP020Terrain/J3AuthorityUE.h"
#include "Physics2D/GP020Terrain/J3ReplicaUE.h"
#include "Physics2D/GP020HybridPendulum/GP020HybridPendulumPresentation.h"
#endif
#include <type_traits>

// Force dependent member bodies through the compiler, including unused
// methods. No object instances, UObject reflection, callbacks, registration,
// initializer, entry point, network sends, game mode or runtime owner.
namespace d32::terrain::j3 {
using D8CompileHandle=GP020D8CompileOnly::FHandle;
template struct NativeObjects<D8CompileHandle>;
template class NativePeerRegistry<D8CompileHandle>;
template struct ClientAdmissionWitness<D8CompileHandle>;
template class NativeJoinOwner<D8CompileHandle>;
template class SessionReconnectCapability<D8CompileHandle>;
template class RejoinAdmissionGate<D8CompileHandle>;
template class DormantJoinReceiver<D8CompileHandle>;
template class ClientJoinReplica<D8CompileHandle>;

// Instantiate the member template too. This callable is not bound or
// invoked; it cannot emit bytes and is NOT a transport implementation.
struct D8CompileRejectEmit {
    bool operator()(const PartHeader&, std::span<const uint8_t>, std::span<const uint8_t>) const noexcept {
        return false;
    }
};
template JoinPartSend NativeJoinOwner<D8CompileHandle>::sendNext<D8CompileRejectEmit>(
    const PeerConnection&, const NativeObjects<D8CompileHandle>&,
    const NativeObjects<D8CompileHandle>&, D8CompileRejectEmit&&,
    std::chrono::steady_clock::time_point);

static_assert(!std::is_copy_constructible_v<NativeJoinOwner<D8CompileHandle>>);
static_assert(!std::is_move_constructible_v<NativeJoinOwner<D8CompileHandle>>);
static_assert(!std::is_copy_constructible_v<SessionReconnectCapability<D8CompileHandle>>);
static_assert(!std::is_copy_constructible_v<DormantJoinReceiver<D8CompileHandle>>);
static_assert(!std::is_copy_constructible_v<ClientJoinReplica<D8CompileHandle>>);
}
