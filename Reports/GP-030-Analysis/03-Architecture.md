# Architecture and ownership

Snapshot: 2026-12-06. Repo main 36d1d6469b57dac3955889baeab32c17a8c9738f; actual deployed GP-020 INT25 manifest candidate f7c1220de7d91f7dd6c45e2915d57772bd7aab91. Status: ANALYSIS CHECKPOINT, not stage acceptance. See 09-Evidence.md for provenance. No project/plan changes or new tests. Labels: VERIFIED = observed directly by analyst; REPORTED = pinned original report, not rerun; INFERENCE = source-based interpretation; OPEN = no sufficient proof. The user has declared GP-020 completed; prior test scope is not silently enlarged.

Binding: ASTRA A001–A009/A012; Foundation §§1–6, Physics §§1–4 at boundary. GP030 implements one terrain, not parallel field/physics/render worlds.
## Flow
Canonical signed integer X/Z address + registry/config -> immutable Chunk/Stamp -> FieldStore Snapshot -> contour/raster/feature derivation on full halo -> J1FieldOwner staged ContentLease (ContentId, owner manifest, full FeatureKey, removed ledger) -> J1RenderOwner hidden batch -> coordinator-owned activation tick/BoundLease (ActivationId) -> JointBoundary seal renderer/field, native geometry + traversal invalidation receipts -> active bundle, visible frame and physics/NP admission -> host transport / independently derived client root and local native binding. Old history references exact geometry or explicit resync. UObject operations on owner game thread; workers pure data; no independently mutable occupancy. Durability must join same irreversible commit boundary when required (F5 prototype presently separate).
## Boundaries
| State / owner | Responsibilities / not owner |
|---|---|
| Material Field (A-owned FieldStore/Lifecycle/J1FieldOwner) | Canonical cells, schema/config/registry, immutable revisions, CAS, prepared transactions; no second clock or solver |
| Coordinator/Session32/World32 (physics integration) | One fixed tick, commands, membership, topology, Box2D contacts and prediction history; exact geometry at tick; no canonical cell writer outside permit |
| JointBoundary32/JointRuntime32 | Commit permit, seals, stage/discard, activation tick and active bundle, feature binding; no alternate field store |
| J1RenderOwner / FJ1Backend UE | Hidden textures/mesh, stage/poll/seal/publish/retire, fence vs actual viewport; visual Y only, NoCollision |
| J3 FAuthorityPeer/transfer window | Authority/recipient admission, exact field snapshot/delta & cutover, pacing/ACK/resync; no client-supplied authoritative field |
| FReplica/ClientReplica/GeometryClosure | Independently decode and derive native local geometry; gate on presentation+NP+LatestTx; local binding IDs not transferable |
| Traversal query (C prototype) | Query-only candidates, profile and full FeatureKey validate exact current owner+lease; no solver movement, no actors per edge; AST remains action owner |
| Durable journal (B prototype) | Canonical field record, commit/manifest, receipt and independent acknowledged head, recovery; not yet integrated with live native writer/CAS |
## Actual limits vs target
Current FJ1Backend buildHidden rejects side !=128 or render.size !=2; two components/two textures per batch and max active+staged/retired. GeometryClosure::deriveVerified validates side128, <=12 resident chunks, two owners, 1..128 runs, full config and tick/lease identity. J3 wire limits coupled to these; R01 F6 four-owner 256 radial 240 runs exceeds current J3 admission; not a defect if explicitly rejected. Portable FieldStore defaults chunks256/edited16/unitEdges65536/totalRuns65536, side powers of two 4..512. These are fixture/config limits, not product SLA or universal scale. A2 Lifecycle states and budgets separate DataReady/DerivedReady/Active. Need proof that native generalized life-cycle uses same atomic external consumer contract; portable state alone insufficient.
## Compatibility contracts
- Key int64 x,z; floor divide for negative cell indices, rational cm conversion after origin subtraction; origin revision in dependent history. Unknown halo must never become air.
- Material IDs stable independent color; uniform chunk compression canonical hash of logical cells; world/schema/generator config and registry hash must be stable; durable UUID/region epoch and migration remain product-level gaps.
- Solid-left contour, full nine stamps, ghosts and native one-sided orientation; preserve topological constraints thin bridge/diagonal/hole, support clearance.
- ContentId/ActivationId and full descriptor identity; runtime-only FeatureRef/local b2 key not persisted or sent as stable global ID. Check invalid handle and exact lease even if canonical-equal foreign root.
- Authority request identity+range+epoch/revision/nonce; one writer; host attached anchor-loss fixture explicit opt-in, not arbitrary remote destruction. Acknowledge only exact install; stale/duplicate/lost/gap/resync bounded; history must not replay old step against latest geometry.
- Async jobs full stamps & limits, no publish stale epoch, no actor per cell, no GT waiting on worker/disk, no source changes without user ownership.
- F5 durable head requires independent trust source; coherent field/physics/render activation and journal ordering; no ack lost silently and no duplicated matter. Full loot/DetachedBody beyond minimal proof.

## Aktualizacja końcowa — 2026-12-06 (po Tester04)

**Delta:** rzeczywisty ordinary J3 MP potwierdza wspólną publikację pola/renderu/kolizji po removal, zgodny digest i alignment obu ról. Stary lease/feature/native key wycofany. GP040 FieldTraversalView używa Snapshot/ConsumerA1; cztery zależności Field.h, Contour.h, Publication.h, ConsumerA1.h na historycznym pinie fa3f40ec są blob-identyczne z main 4423ee94. Zachować te granice, nie budować nowego właściciela świata/solver/transport. Pełny gameplay gate, profile i action hook wymagają integracji GP040, nie wymiany pola.
