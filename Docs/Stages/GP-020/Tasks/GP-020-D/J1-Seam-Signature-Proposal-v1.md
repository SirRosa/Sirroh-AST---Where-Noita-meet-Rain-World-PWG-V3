# GP-020 / GP-030 — J1 seam signature proposal v1
Status **DRAFT_FOR_A_REVIEW / NOT_AUTHORIZED / NO SOURCE CHANGE**. D4 executor; 2026-12-01. Implements no code. Binding documents GP022-D4-Decision03.md, GP022-GP030-F2-F3-Agreement01.md and GP-030-A/Decision-J1.md (DEC-007). Main read 30d8d012d1e7d1cb970cfa85a0fab9cbbbb7dfb3. D base e884325dc7c5809a13074e33266413499564e542; A source a172a796b4c59b4be4c7bda943f5a6ee5aa24560; A evidence c9a48e2109d818550c32426309bcad15d0837e5d. Manifest blob e59152c148493d19a4ed9210ae9b7d250982048f. Current D head a2177a0cbefeb9ce3a18e13d35028391b66a87f6 differs from D source only by two documentation files. Full Git-tree comparison independently verifies 74/74 retained D pins at source AND HEAD; 17/17 A pins exact and all destinations absent. No combined branch exists or is authorized by this proposal.

## 1. Ownership and intended header
Propose one D4-owned shared declaration header:
Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Integration/GP020GP030J1.h
Namespace pwg::j1. New path requires both conductors' confirmation in J1 assignment; no header is created now. It depends only on A's existing WorldField public types + standard C++20, not D private native handles or UE UObject types. A owns implementations inside WorldField Lifecycle/Publication/Consumer/renderer; D4 owns coordinator, physics, support map and composition. After joint START, D4 supplies a reviewed exact header blob; A can compile against that pinned declaration as a read-only test dependency, with no second writable copy or overlapping implementation. A delivers only A-owned path delta on its branch; D4 imports reviewed blobs to single integration branch. Existing A3 isolated mode remains regression only; preserve legacy primitive D path.

These are proposed C++ signatures, not compilable delivered code. Names may be jointly changed before either writes overlapping implementation. Concrete owner implementations may use private PIMPL/state; no mutable FieldStore, writable Prepared or render component pointer is exposed. All opaque handle constructors/private payload access restricted to the indicated owner. No boolean supplied by a caller may stand in for a solver/render readiness receipt.

## 2. Shared immutable data and proposed signatures

```cpp
namespace pwg::j1 {
using Root = std::shared_ptr<const field::Snapshot>;
using Origin = field::a1::Origin;
using Digest = std::array<uint8_t,32>;
using RequestId = uint64_t;
struct RequestKey {
    uint64_t world, fieldEpoch, domainEpoch;
    RequestId id;                 // monotonic, per authority epoch
};
struct RemoveCell {
    field::Address address;
    field::Stamp expectedOwner;
    field::MaterialId expectedSolid; // must match base, replace with 0 only
};
struct Request {
    RequestKey key;
    uint64_t authorityPlayer, intentTick; // from validated runtime owner
    uint64_t baseTransaction;
    std::vector<RemoveCell> cells;         // canonical sorted, unique
};
struct FixtureLimits {
    size_t maxOwners = 2, maxResidentChunks = 12;
    size_t maxRuns = 128, maxCells = 512*1024;
    size_t maxPendingRequests = 1; // proposed bounded J1 fixture only
};
struct OwnerManifest {
    field::Key key;
    field::Stamp owner;
    std::array<field::Stamp,9> halo;
};
struct FeatureKey {
    uint64_t fieldEpoch;
    field::Key owner;
    std::array<field::Stamp,9> halo;
    field::Point start;
    uint8_t direction;
    uint64_t originRevision;
};
// Actual feature validity additionally requires full exact descriptor +
// current lease, not merely an integer index or hash.
struct ContentId {
    RequestKey request;
    uint64_t baseTx, nextTx, job, geometryRevision;
    Origin origin;
    Digest digest;
};
struct ActivationId {
    ContentId content;
    uint64_t completedDomainTick, activationTick;
    int64_t nativeOutputFrame;
};
struct SinkCount { field::MaterialId id; uint64_t removed; };
struct ContentView {
    ContentId id;
    Root base, unboundPreview; // owner-charged immutable leases
    std::vector<OwnerManifest> owners; // ALL derived owners
    std::vector<field::a1::GeometryPacket> geometry;
    std::vector<field::a1::RenderPacket> render;
    std::vector<FeatureKey> invalidated;
    std::vector<SinkCount> sink; // exact per-ID counts
    size_t chargedBytes, totalCells, totalRuns;
};
using ContentLease = std::shared_ptr<const ContentView>;
struct BoundView {
    ActivationId id;
    ContentLease source;
    Root finalRoot; // exact root which sole CAS will install
};
using BoundLease = std::shared_ptr<const BoundView>;
enum class Code {
    Ok, Pending, Busy, Backpressure, Invalid, Stale, Conflict,
    WrongTick, MissingHalo, NotReady, DuplicateCommitted,
    ExpiredRequest, Cancelled, Poisoned
};
struct Outcome { Code code; std::optional<ActivationId> committed; };
struct CandidateResult { Code code; ContentLease lease; };
struct BindResult { Code code; BoundLease lease; };
class CommitPermit;        // noncopyable, private D4 construction
class ReadySet;            // validated D4-owned full set of actual receipts
class FieldCommitToken;    // noncopyable, A-created; consumes exact bound root
class RenderToken;         // noncopyable, A-created opaque staged resources
struct SealResult;         // Code + owner-issued FieldCommitToken
struct RenderStageResult;  // Code + owner-issued RenderToken
struct RenderSealResult;   // Code + owner-issued bound render receipt
struct RenderReceipt;     // read-only exact ActivationId, lease/token identity
struct RenderObservation; // committed revision, frame IDs, actual evidence kind

class IFieldOwner {
public:
    virtual ~IFieldOwner() = default;
    // Owner-thread only; submit schedules PURE bounded worker preparation.
    virtual Outcome beginInitial(uint64_t domainEpoch, Origin,
                                 const FixtureLimits&) = 0;
    virtual Outcome submit(const Request&) = 0;
    virtual CandidateResult poll(RequestKey) = 0;
    virtual Code cancel(RequestKey) = 0;
    // ONLY StepDomain with permit can bind actual next tick. No contour/raster
    // rebuild. Verify complete immutable content, final-root identity and budget.
    virtual BindResult bind(const CommitPermit&, const ContentLease&) = 0;
    // Complete all fallible lifecycle/metadata/root lease/dedup allocations.
    virtual SealResult seal(const CommitPermit&, const BoundLease&,
                            const ReadySet&) = 0;
    // Exactly one FieldStore CAS, no retries. None/Ok means committed.
    // Normal success path has NO fallible allocation or external callbacks.
    // Non-Ok MUST mean no canonical publication. Ambiguity is fatal.
    virtual Code commit(const CommitPermit&, FieldCommitToken&) noexcept = 0;
    virtual void finalizeCommitted(FieldCommitToken&) noexcept = 0;
    virtual void discard(FieldCommitToken&) noexcept = 0;
    // Exact read-only feature resolution; never nearest-wall substitution.
    // Called with active bundle lease, no staged root exposed to gameplay.
    virtual bool resolveFeature(const Root& active,
        const FeatureKey&, field::Run& out) const noexcept = 0;
};
class IRenderOwner {
public:
    virtual ~IRenderOwner() = default;
    virtual RenderStageResult stage(const ContentLease&) = 0;
    virtual Code pollReady(RenderToken&) = 0;
    virtual RenderSealResult seal(RenderToken&, const CommitPermit&,
                                 const BoundLease&) = 0;
    // Preallocated logical cutover only; no fallible normal-path preparation.
    // false denotes UNEXPECTED failure after CAS; stop/recover committed bundle.
    virtual bool publishCommitted(RenderToken&, const BoundLease&) noexcept = 0;
    virtual void discard(RenderToken&) noexcept = 0;
    virtual RenderObservation observeCommitted() const noexcept = 0;
    // Retirement/GC/fence processing occurs later outside commit path.
    virtual Code pollRetirement() = 0;
};
} // namespace pwg::j1
```

Opaque tokens move-only, bounded lifetime; proposed concrete result wrappers own std::unique_ptr to opaque owner state, created during precommit. FieldCommitToken binds exact permit, BoundLease and ReadySet identity. RenderToken binds exact ContentLease, resource generation, owner and stage state. No object creation after successful CAS. SealResult/RenderStageResult/RenderSealResult and ReadySet/CommitPermit concrete declarations to be reviewed by A, but their required payload and transitions below are part of this proposal. ReadySet must be minted only by D4 after verifying actual participants. A field owner checks it again before CAS. Public callers cannot construct permit or claim readiness. Owner-thread confinement, permit noncopyable/nonreusable and scoped to one StepDomain invocation; not a thread synchronization primitive. Worker receives immutable inputs only, not these capabilities.

## 3. Tick binding and root identity: exact proposed resolution
Existing FieldStore::prepare requires tick greater than prior tick, Prepared is move-only, and commit compares exact base root, next root and tick. Existing Lifecycle::editOffline immediately commits; Lifecycle::publish pushes root metadata AFTER CAS. Neither path is valid for joint gameplay. Do not expose store or call editOffline.

A owns one internal unbound prepared representation using existing immutable chunk/contour payload and canonical root, plus lifecycle pending metadata. It may internally prepare a provisional candidate with a legal placeholder tick (e.g. base field tick + 1), but that tick is not an authoritative activation tick. Pure worker derives all geometry/raster from that exact immutable content; old active bundle remains playable. When renderer ready, D4's permit identifies actual completed N, target N+1, current native output frame, domain epoch and old active bundle. A owner binds activation exactly once for this attempt: produce final immutable Snapshot header and Prepared with target tick while sharing EXACT existing registry/chunk/contour objects, no repeated expensive geometry build. Proposed A-only internal helper:
```cpp
// Private FieldStore/Lifecycle integration detail, not an external setter.
PrepareResult bindPreparedTick(const Prepared& source, uint64_t actualTick);
```
Only permitted before publication, exact owner/base/root provenance, target > base field tick and actual target N+1. If binding cannot be achieved safely with existing invariants, reject/reprepare rather than mutate published root or time. It may allocate a shallow snapshot header/maps BEFORE CAS and charge them. Validate exact config/registry and every chunk/contour pointer+stamp/dependency equals unbound content; root pointer changes solely because header carries actual tick. All staged A1 packet dependencies continue to reference unboundPreview; A validates them against that root, then explicitly seals receipt against finalRoot with this pointer-equivalence proof. Do not rewrite Dependency.root or let existing matches() pretend two roots equal. D4 validates finalRoot equivalent content and bound receipt. Root pointer alone is not digest. Bound activation tick and native output frame are in receipts, separate from digest. Cancel or failed binding releases attempt-specific resources; old root remains authoritative. Never retain a sealed token for later N.

Initial: field root tx0/tick0 is data-only (not playable). Solver completed tick0, initial derive/collision/render staged; first permitted StepDomain activates at tick1 then exactly one step. No invented second initial tick or pre-existing hidden static floor; initial capsule admission only after actual geometry/clearance staged in same world and before publication. If original initialization must change to handle no Session before admitted capsule, D4 owns composition and must prove no earlier observable gameplay. Review with A; no local proof yet.

## 4. Content identity and bounds
Use canonical SHA-256 digest proposal (not implemented; A owns actual derivation, D4 independently recomputes/checks canonical inputs in portable tests; no crypto authentication claim). Canonical little-endian byte stream, fixed domain tag/version, count-prefixed arrays; integer fields fixed width. Include:
- all Config fields and full material registry sorted by MaterialId, explicit solid bool and density/resistance/traversal/reaction (A needs read-only canonical registry enumeration, existing FNV hash alone insufficient for full digest); region fieldEpoch, tx identity and signed origin chunk/revision/radius;
- sorted entire resident root chunks by field::Key, stamp, side and logical material IDs row-major including homogeneous data; every derived owner sorted, nine stamps in existing Halo order (-1,-1) through (+1,+1) x fastest, all integer ghostBefore/a/b/ghostAfter and direction in canonical run order; verify geometry conversion and render indices against these exact data;
- explicit material sink sorted by ID and invalidation identity list. Activation tick/native frame and job are separate exact ContentId/ActivationId fields, no digest circularity. No addresses, padding, native handles, platform floats or unordered iteration. Use exact config rational cell scale and existing A1 metre conversion; digest of integer contours does not prove actual float collider parity, D4 separately checks actual shape/ghost endpoints.
Request dedup: one authority request in flight (proposal); monotonic request IDs with bounded outcome cache (propose 64 committed outcomes + high-water per epoch), same ID/same canonical request returns existing result, same ID/different payload rejects; below high-water outside retained history -> ExpiredRequest, never apply again. Rejected retry only if same canonical request still valid and has not been committed; new job generation for reprepare, no old worker commit. Initial internal request gets explicit reserved ID in same monotonic namespace agreed with A. Worker output generation, cancel, epoch and exact base root checked on owner thread. No implicit unknown air. Count sink per material and removed 2D area from rational cell size; volume/mass only with explicit depth/volume contract; density units kg/m^3 alone do not establish depth.

Common cap <=128 total one-sided runs (not per chunk), matches accepted wire validator; no truncation. J1 128-side, proposed 10cm, x=-1/0 edited owners, 4x3 resident halo =12 chunks, complete nine dependencies per owner. Entire resident cell count and stage/render budget checked; 512Ki cells upper cap, lifecycle existing charged root/job/output limits additionally apply. D4 checks actual World::maxRecords, ID overflow and descriptor/body/joint budgets before stage. Fixed origin, non-empty terrain initial fixture, no solid addition/streaming/rebase/live terrain joint destruction. This is proposed fixture budget not resource admission threshold or production scale. Actual gap/floor thickness/peer offsets/tolerances depend on scaled AST capsule/skin/gravity and later approved J2 fixture manifest.

## 5. Participant receipts and support mapping
Every sealed receipt binds exact ContentId AND ActivationId (world/field/domain epoch, request, base/next tx, job, origin, geometry revision, digest, completed/activation tick, native output), exact local BoundLease token and actual candidate root; compare by values AND local lease identity. Include participant-specific evidence:
- A Field: complete owner/halo/geometry/render counts, accounted sink, lifecycle preimage/final metadata and lease charge; owner-issued seal.
- A Renderer: staged resource generation, exact complete render keys and dependency coverage, bounded nonblocking resource readiness, prepared logical swap/retirement reservation; no mock receipt in UE. Actual presented frame observation separate from ready/sealed. If visibility API may fail/allocate at cutover, return NotReady before CAS or provide explicit failure gate; never call fallible creation after CAS.
- D4 Physics: exact native stage snapshot + records/allocator/support/history/events preimages, actual collider/key map for ALL candidate contours, actual native object/binding closure, no duplicate segments/second floor, native joint rejection, registry/geometry/origin/job/tick stamp, prepared no-fail final swaps. No staged native reads except privileged validation.
- D4 Traversal: actual revision-bound support mapping + invalidated keys/caches and closed gameplay read gate; no fake K hit or nearest-feature remap. A resolves FeatureKey against exact active root and descriptor. Map feature identity (full halo + owner, run start/direction and origin) to D4 monotonic Key; keep unchanged key ONLY if exact full dependency and geometry descriptor unchanged, else retire/new ID, reject old support. Whole-bundle geometry revision may change while exact unchanged feature remains; leases must be current and revalidated. Current replace-all candidate must be extended; no claim done.
- Durability: explicit EPHEMERAL_TEST_NO_SAVE and exact material sink in fixture; not a durable success receipt.
- D4 staged authority registry/receipt: real topology includes actual terrain keys and participants and exact active geometry stamp, reuse AuthorityReceipt32/TopologyWire32; hardcoded geometry=1 removed only in new opt-in fixture. No UE transport or F4 claim.

Unified World high-water is authoritative; runtime NextId no independent allocation. All staged ID reservations provisional, rollback restores previous unpublished high; never reuse any published ID. D4 prepares replacement metadata, history and events before CAS. ActiveBundle contains BoundLease, immutable physics/support/registry metadata + render logical receipt; one coordinator publishes preallocated handle via no-throw swap. Gameplay and old K queries require current active lease and read-gate; no external mutable store/solver pointer. Workers may only read charged immutable old/content leases, not observe staged world. Exact immutable support identities and no replay across confirmed terrain barrier. D4 owns real AST/NP clock, admission, native action and Mover output; A never advances it.

## 6. StepDomain sequence and failure semantics
1. While old bundle playable, bounded submit/worker/poll/stage/pollReady. Owner-thread stage hidden renderer; no invalidation of old visible render. Only exact current root/dependencies/job survive. Timeout/cancel discards staged resources/leases; no waiting on game thread. No new field owner commit outside StepDomain in joint fixture.
2. On native output frame matching Clock.nextNative, completed tick N. Validate membership/lifecycle and pending retire conflicts before staging; no concurrent join/rig mutation within transaction. Close gameplay observer gate and create one-use CommitPermit for N+1. Bind final tick, seal render, stage actual same-world collision and support with snapshot rollback. Validate all actual receipts, prepare active bundle, event/history/registry/allocator and field metadata. A seal verifies ReadySet, no extra CAS. Any failure before commit restores exact native/app/allocator/support/history and old field/visible renderer, discards staged only; rollback failure -> poison/stop. CAS conflict caused by externally injected competing root must never pretend old root is still current: preserve observed canonical root and stop/recover if it differs from active bundle; no second writer in production fixture.
3. D4 calls A.commit exactly once (A performs sole CAS). A finalizeCommitted and D4 physics/registry/history/active-bundle swaps and renderer logical publish use prepared memory only; no callbacks that can see partial state. No ad hoc rollback after CAS. Unexpected postcommit error -> stop/pause coherent committed-bundle recovery, explicit failure; not retry or continue with old collision. A's commit/finalize semantics must specify no allocation and no normal-path fallible operation. Keep old resources charged until renderer/leases safely retire.
4. Only privileged coordinator consumes newly committed bundle, advances actual single StepDomain at N+1 and emits actual authoritative Mover/NP state; no extra per-pawn tick. Native step failure is fatal, not successful transaction/gameplay. Gameplay gate must not admit normal interaction while field/collision and displayed revision differ; renderer reports first presented revision separately. A3 actual pixels not proved by command/fence. If coherent cutover cannot be guaranteed or actual displayed revision misses bounded J2 readiness, do not skip/duplicate native frame, hold interactive fixture closed and fail/stop (not indefinite game-thread block or arbitrary NP cursor change). J1 portable mock demonstrates contract only; actual scheduling and visibility policy must be approved and proven at J2.
5. On rejection retain old bundle and one ordinary old-geometry step if coherent and healthy; no phantom events, no activation of rejected candidate. On reset/epoch teardown invalidate all tokens/jobs/leases and destroy staged resources with owner lifetime/fence rules. No resync across unvalidated geometry.

## 7. A review checklist / explicit remaining decisions
A to confirm or propose exact amendments to this one interface before START: (a) placement/name and shared declarations; (b) internal unbound/final bound root provenance and one-use permit; (c) seal/commit/finalize no-allocation contract + actual renderer receipt/retirement types; (d) 128-run cap, digest canonicalization and registry enumeration; (e) feature invalidation/lease accounting, sink area/depth, request dedup; (f) actual StepDomain initial tick1 and cutover failure policy. Then both conductors confirm identical interface version/pins/path manifest and START. A-owned new implementation paths only after approval. No J1 branch creation/CI/source changes now.

After authorized START: D4 sole writer imports17 exact blobs from A3 into integration branch from approved D code pin; confirm all74/17 again, no unexpected paths, both original refs preserved. J1 combined Windows/Linux ASan/UBSan actual solver + worker tests: same root/digest/tick receipts, stale/partial/duplicate/unknown/reused ID, wrong halo/job/origin, unbound activation while N advances, missing readiness, forced install fail and CAS conflict, exact rollback/old visible mock receipt, one tick/allocator/history/lease/bounds, changed-risk regression only. J2 real AST/Mover traversal and peer/async/render/physical fall remain separately authorized, F2/F3 not accepted, F4 wire integration separate. Native Pendulum and SP follow-up remain separate gates. No local work authorized.
