# D5 import proposal v1 — Native Pendulum, review only
Dependency commit 9980a0a66e3aaefe307c21cb2e8ef43e28f9c4fd. D5 sole writer. No shared source edits or merge. Proposed changes below are textual and require rebase-by-review against D5 current head; fail closed on mismatched preimage. Shared asset/C++ approval remains separate. ASTRA A-001–004/A-012.
## Pinned actual source
Paths under Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D:
| file | exact Git blob at dependency | action |
|---|---|---|
| GP020D32/Runtime32.inl | 1e47511dec72ed7ac73217ea2f1f6454163f1e94 | factory/receipt/provider proposal |
| GP020D32/World32.h | 703a88c769ad000c5d920bca0b983fda239e5bbc | mass-data guard, optional future descriptor/release |
| GP020D32/Session32.h | 87d83f5681295a18d9d70f0c12e1c4ab08d9a1ef | owner journal/barrier proposal |
| GP020D32/Coordinator32.h | c24ad794e56c648a8851e82b420969dbb34133fa | authorized mutation intake proposal |
| GP020Native/AuthoredCrateReview.h | 9668d3ca13b79ec6c89c82df9e055249faf78c81 | read only; split template/live |
| GP020Native/CrateProjection32.h | 4a483c226c826aab43ec0f8f6ed7430943569c2a | reuse projection, no changes |
| GP020Topology/JointedSeed32.h | 4bd38522c8f00e40732d268c07995bf4d49e3ec9 | v1 physical/topology limits |
| GP020Topology/AuthorityReceipt32.h | b2204a70a3189b7d838d3bf5875656f33db08266 | physical representability guard |
| GP020Wire/TopologyWire32.h | 9b0d98aa761f35c88335aefd02edf619480f5447 | v1 codec no custom mass data/detached group |
| GP020D32/Prediction32.h | 118fbd8bf084725a0a269824c98791d9a7859ffd | no native partial primitive seed |
| GP020Terrain/J3ReplicaDomain32.h | 456bef28fd2ea4fcea9dba9b331e7c99cb387f23 | reference only; don't change GP030 ownership |

## 1. Replace Runtime32 PrepareNative lines512–565, PreparedPayload32 lines43–48, Descriptor32 lines49–55
Current load is original BP_Pendulum; PayloadClass original; original hooks missing; calls PrepareExternalPlanarPayload then Descriptor32 on deferred payload before SCS root construction. PreparedPayload32 scans root actor only, rejects legitimate overlap triggers indiscriminately, accepts missing child data. FinishSpawning then compares broad mesh bounds to projected collision extent, not same measurement. Registers 5 keys using guessed 3kg rod, h=4cm, candidate mass, two idealized anchors; no measured inertia/damping/COM or true frames. At lines289–291 bNativeRequested and Joint are exclusive, Session/Clock constructed after factory. At 86 PrepareJoint explicitly rejects native flag. At 328–329 current admission excludes joining while native requested. Do not lift these guards without complete topology/member closure and actual role safety.
Proposed replacement sequence (textual pseudodiff anchored to exact current functions):
```cpp
// PRECONDITION: actual signed/reviewed shared changes and reference receipt.
if (!NativePilotApproved || Joint || !Owner.HasAuthority()) return false;
const UClass* BasePendulum = LoadExactOriginalPendulumClass();
const UClass* BaseCrate = LoadExactOriginalCrateClass();
const UClass* ExternalPendulum = LoadExactApprovedPendulumDerivative();
const UClass* ExternalCrate = LoadExactApprovedCrateDerivative();
if (!VerifyExactDerivativeDefaultsAndPayload(BasePendulum, BaseCrate,
                                           ExternalPendulum, ExternalCrate)) return false;
auto tmpl = ReadResolvedTemplateClosureAndDescriptor(ExternalCrate, ExternalPendulum);
if (!tmpl || !VerifyReferenceAndApprovedPhysicalMapping(*tmpl, IndependentReference)) return false;
// no spawn or hook on deferred SCS root before this point
FNativeStagingTransaction Stage(Owner, *Solver); // proposed rollback guard
auto* candidate = Stage.SpawnCrateDeferred(ExternalCrate, PlannedBobPose);
if (!candidate || !Stage.FinishCrateAndVerifyLiveClosure(*tmpl, candidate)) return false;
// same not-yet-active solver; stable keys; mass/COM/inertia and damping actual
if (!Stage.RegisterMeasuredBodiesAndLocalJoints(IndependentReference, ApprovedMapping)) return false;
auto* pend = Stage.SpawnPendulumDeferred(ExternalPendulum, PlannedAnchorPose);
if (!pend || !Stage.ConfigureOwnerPayloadFinishAndVerify(pend,candidate,*tmpl)) return false;
if (!Stage.ValidateClearanceExactShapeJointClosureAndReceipt()) return false;
return Stage.CommitOwnerRegistration(); // otherwise destroy staged candidates
```
Names above proposed, not existing APIs. No reuse of partially mutated live solver. During initial factory pre-Session, failure destroys whole candidate solver and candidate actors, does not destroy original or revert another worker's state. Do not add rod/bob Objects/registry or expose actor/traversal until commit. Client receives derivative class identity preconstruction and verifies local live descriptor/children independently before pair admission. If late join/unknown component/pair unavailable, block external query/actions and resync; never enter native path. Need owner-side proof of no side effects during FinishSpawning/Super/child creation; not accomplished by transaction rollback alone. Use actual measured rod, payload, anchor-local transforms and angular velocity; preserve authored length/InitialSpeed semantics, not fixed fake clearance/mass; validate candidate geometry clearance against terrain, props, pawns and initial joints. Exact measurement may invalidate current rectangular representation.

## 2. Actual physical-state gap; first minimal D5 guard
AuthorityReceipt32::bodyBase rejects nonzero linear/angular damping, locks x/y, nonunit gravity. body() exports mass but neither local COM nor rotational inertia; FrozenDomain::fromAuthority reconstructs using World::box/circle/capsule density. v1 Body has no COM/inertia/damping fields. In portable CI 40/40 at 20354e612f08e441a50ab0c6b1da75797914e1b1, both OS actual Box2D pin: projected uniform fixture 60kg, 40.0901 kg m², COM0; modifying actual native rotational inertia +25% is still accepted by current AuthorityReceipt::capture. This test passes by detecting the gap; not an approved custom mass representation. Custom COM is denied by proposed review oracle; nondefault angular damping500 refused by both current receipt and oracle. Authored .01/500 mismatch default zero remains real reference gate, not evidence that Chaos damping number maps 1:1 to Box2D.

Minimal v1 guard for D5 review, after actual shape descriptor extraction and before returning Body in AuthorityReceipt32::body:
```cpp
if (b.shape == Shape::Box && !b.lock) {
    auto md = b2Body_GetMassData(r.body);
    // half in cm, actual inertia in kg*m^2; centered uniform rectangle
    const float inertia = b.mass * (b.half.x*b.half.x+b.half.z*b.half.z)*.0001f/3.f;
    if (!near(md.mass,b.mass,.001f) || !zeroVec(md.center)
        || !near(md.rotationalInertia,inertia,.001f)) return {};
}
```
This proposed guard targets unlocked rectangular bodies (rod, bob, rig); static, capsule/circle/locked-box risk requires shape-specific audit of representability and tolerances, no blind generalization. Compare actual measured inertia about COM per Box2D pinned b2MassData definition. Current near/zeroVec default tolerance may be insufficiently scale-aware for production; test bounds and no silent acceptance. In existing v1 require explicitly approved measured physical mapping and representability, or refuse. If true native reference is nonuniform/offset/damped, **do not** zero it for compatibility. Separate vNext descriptor proposal: versioned mass kg, local COM metres (converted once from UE body-local X/Z), inertia kg*m² about planar COM, damping parameters calibrated from reference, local joint frames/limits; strict finite ranges and authority trusted manifest; canonical serialization with version bump, validated independently on both roles. Set body mass data after shape creation and before joints/first step, verify native readback and history/rebind. Contact/point velocity uses COM, not actor origin. v1 cannot silently consume vNext; explicit negotiate/reject or bounded authoritative resync. Full shape/limit/damping equivalence not assumed; ASTRA requires measured semantics. No protocol mutation here.

## 3. MakeSeed and transport proposal
Runtime32:340–359 AuthorityRegistry includes Anchor, Rod/Bob Objects, HingeA/B and NativePendulum group; CaptureAuthorityReceipt uses actual registry. 360–376 optional log probe does not alter primitive seed refusal at 377; J3 branch only if Joint&&bJ3, calls field-coupled Joint->capture, v3 uses J3Topology. Native branch must never send primitive four-prop seed or fabricate a GP030 GeometryStamp to satisfy v1. Options for D5 review: isolated native fixture authority receipt envelope with independently pinned fixture geometry identity, or explicit shared versioned domain envelope with tagged fixture vs Material Field geometry; keep existing J3 field path/transport unchanged unless separately approved. Need real full topology membership and geometry dependencies, stable generation/keys, trusted descriptor manifest constructed from approved classes/reference and actual solver, not decoded packet. Existing TopologyWire32 Packet requires world/fieldEpoch/transaction/job/activationTick/digest. Do not set dummy field stamp; encode only actual independently verified compatible geometry lease. Use full receipt / exact same recipient, origin/frame, topology/geometry revisions; explicit install acknowledgement, bounded gap/reseed and old packet/epoch rejection. FrozenDomain cold rebuild not exact native contact history; local snapshots and application packet distinct. PredictPersistent32 at ~590+ enforces four fixture props and capsule-only closure; preserve that path for legacy, never pass native group there. D5 proposes actual native domain alignment and provider against bounded history or explicit authority-only/reseed, no fake exact reconstruction. No new clock per Pawn.

## 4. Anchor loss and lifecycle
Current World32::remove body removes touching joints from records, increments revision; Session::advance accepts journaled Remove command, Coordinator::advance builds f with inputs only, no general mutation ingress. Current JointedSeed32::valid NativePendulum group strictly 3 bodies/2 joints in chain, no orphan joint; cannot encode detached rod/bob still linked by HingeB. Existing bNativeRequested Tick path at 496–498 only tests actors/presentation, no actual anchor liveness/identity gate. D5 should add owner-authenticated queued loss (stable anchor feature/key, expected epoch/revision, tx/event id, activation tick, new topology revision) into existing coordinator transaction phase before sole solver step. Reject stale, duplicate/conflict, wrong owner and missing closure; do not independently remove HingeA and Anchor in same batch (World32 rejects endpoint+joint). Preserve remaining mass/momentum and physical rod/bob/hingeB rather than evaporating mass. Existing fixture anchor static, not actual terrain feature; true terrain anchor must be Chunk/epoch/revision/feature or entity/local anchor, invalidated in same GP030 geometry transaction without speculative replacement. If assembly loss means full isolated pilot teardown, explicitly deny/resync and remove all pilot participation atomically; cannot claim gameplay anchor loss. For true detach create explicit versioned detached two-body/one-joint topology or supported authoritative barrier until new trusted closure installed (not partial native seed or hidden collision). During transaction invalidate provider support/warp and paired publication lease, journal stable loss EventId; no double release on replay. Revoke stale pair and client interaction eligibility immediately at new revision; preserve history needed for exact preconfirmation replay or explicit barrier, no cross-revision latest geometry. Existing review gate models logical invalidation only; actual solver anchor test uses direct Session journal injection, not production Coordinator ingress or asset. No GP030 change.
## 5. Integration boundaries
D5 may import only versioned reviewed new test files and document, or implement narrow guard after assessing changed-risk in its branch; do not wholesale merge. Do not import proposed UE signatures as code. Native class/graph/reference gap blocks actual approval-ready integration. D5 can continue independent J3 work without this package. User alone approves shared C++/BP edits after exact graph/measurement readback. GP023 must coordinate minimal isolated reference slot and later actual paired runtime tests. 
