# GP-030 portable foundation — partial implementation
Base: 530cf26f988069a55c08d3b936271831ba9713b7. Branch: work/gp-030-astra.
Scope: A-005–009 / Foundation §§1–4. Independent of GP-020 D3; no main/D3/live/UE changes.

## Delivered
Public/WorldField/Field.h: signed int64 chunk/local addressing, checked offsets and bounded origin-relative conversion (no global multiplication), stable material registry/hash, immutable uniform/dense uint16 material chunks, revisions and deterministic integer control fixture.
Contour.h: occupancy boundaries with solid on LEFT, lossless collinear merging, holes, 4-connected solid diagonal policy, one owner per exposed edge, neighbor continuation/ghost vertices; complete immutable 3x3 halo required. UNKNOWN is not air. No lossy simplification or actor per cell.
Publication.h: worker preparation from immutable snapshot; multi-chunk edits + all affected published halo consumers rebuilt; single atomic root publication using compare/exchange. Stale jobs (even disjoint commits) rejected conservatively. This deliberately trades concurrency for correctness. Readers retain old snapshots safely.

## Contract / integration seam
- Units: integer cell vertices; cell scale is rational centimeters. Solver adapter subtracts local origin, applies scale and cm-to-SI. No origin stored in contours, so rebase does not invalidate their content.
- Registry0 is empty; stable IDs are not palette indexes. Hash is canonical little-endian FNV, NOT crypto/security. density is kg/m^3; 2D layer thickness and mobile phases are not implemented.
- Chunks start DataReady. derivedReady means contour descriptor ready, NOT PhysicsReady/AST/renderer ready.
- Contour feature identity includes all9 dependency stamps, not owner revision alone: a neighbor edit may expose an edge without changing the owner chunk revision. Snapshot::feature/resolve provides a runtime-only handle which rejects a replaced bundle, including neighbor-only invalidation. Do not serialize it; persistent/network feature IDs need the full stamp bundle.
- Prepare accepts explicit expected epoch/revision, unique cells/chunks and finite limits. Commit requires assigned tick, original root and originating store. Exact repeated commit is idempotent while its published root remains current; older retries are rejected, not a durable request deduplication protocol.
- Worker preview MUST NOT be installed in gameplay before commit. External Box2D shapes, rendering, traversal invalidation and durability still need one coordinator-owned tick-boundary integration. This library does not claim atomicity across external consumers.
- At chunk coordinate numeric limits missing/overflow halo rejects activation. No wrapping. Logical world has no designed bottom.
- Inputs are immutable after factory creation; caller must use the SAME read() snapshot for all related queries in a tick. at()/Halo local sampling have validated-coordinate preconditions.
- Config world ID is currently a nonzero uint64 handle, not the final persistent UUID/wire schema. No serialization or private solver snapshot format established.
- No unload/reload/regeneration API yet; epochs are validated, not advanced here. Persistent journal, AOI/network and job scheduler are subsequent scope.

## Tests / status
Portable C++17 CMake target; GitHub workflow Linux (ASan+UBSan) and Windows (MSVC), no third-party dependency. Cases: INT64 boundaries, negative division, registry ordering, storage, generation order, diagonal cells/holes, randomized seam raster oracle and real ghost edges, stale publication, epoch mismatch, atomic two-chunk changes, neighbor-only invalidation, budgets, missing halo and concurrent reader.
Tested code: `3449442cc98779117e146f3368ee2e437c0a0210`. [Actions 46540812527](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46540812527): Windows/MSVC and Linux/GCC with ASan+UBSan both PASS, **24515 checks each**, warnings-as-errors enabled, no compiler warnings or reported sanitizer failure. Job logs independently read:142278683192 /142278682695. Includes runtime FeatureRef invalidation, negative seam raster oracle and a fixed cross-platform generator hash vector. Earlier checkpoint c2d2cac also passed; no new runtime/gameplay evidence implied. No local compiler in PATH. No local UE/build/runtime; no GP-030 acceptance claim.

## Continue (ordinary ChatGPT / D3 boundary)
1. Resolve any CI failure first; keep tests with independent raster oracle. Add workload benchmark128/256/512 (uniform, cave-like, checkerboard) before selecting grid. std::set edge construction is correct baseline, not optimized throughput.
2. Coordinate descriptor-to-Box2D adapter with D3. Confirm required front-face orientation; reverse directed runs if the API expects opposite solid side. Do not silently drop ghost data. Test actual AST capsule across seam and one-cell support.
3. Build renderer from the same immutable field root (palette/material channels), Rain World prototype; separate visual Y. Add no actor per cell.
4. Integrate external readiness/commit barrier, then one real seam destruction + stale traversal handle + host/client test. Durable save and net revision protocol remain GP-050 work.
5. Add loading/retirement and bounded job ownership before streaming. This store is a bounded working set (default256 chunks), not a map of the entire discovered world; root map copies and retained snapshots must enter the memory budget. Current whole-root CAS intentionally rejects unrelated concurrent updates; optimize only with equivalent dependency validation.
