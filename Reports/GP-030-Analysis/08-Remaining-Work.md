# Remaining work — dependencies, evidence and exclusion

Snapshot: 2026-12-06. Repo main 36d1d6469b57dac3955889baeab32c17a8c9738f; actual deployed GP-020 INT25 manifest candidate f7c1220de7d91f7dd6c45e2915d57772bd7aab91. Status: ANALYSIS CHECKPOINT, not stage acceptance. See 09-Evidence.md for provenance. No project/plan changes or new tests. Labels: VERIFIED = observed directly by analyst; REPORTED = pinned original report, not rerun; INFERENCE = source-based interpretation; OPEN = no sufficient proof. The user has declared GP-020 completed; prior test scope is not silently enlarged.

Analyst proposed dependency order, not owner assignment. Every task must use actual baseline, exact pins, scope and changed-risk proof.
| ID | Task | Dependencies / completion |
|---|---|---|
| T00 | Preserve exact source/manifest and reconcile A/B/C/D/CP127 | Local INT25 124/124; produce full source/branch diff and import manifest, no overwrite |
| T01 | Audit address/registry/schema/material/dirty representation vs Foundation §1–2 | T00; inventory current exact code, preserve negative seams/order invariants, explicit missing schema/UUID/epoch/dirty microtile contract; implement only GP030 need |
| T02 | Choose minimal supported native chunk/owner/halo/scale scope | T01, F6 measured physical comparisons; explicit candidate not premature final scale, aligned renderer/collider/transport/history budgets |
| T03 | Integrate general native lifecycle with staged resources/geometry and active revision | T02; load/retire/reload, stale/unknown halo/budget rejection, real geometry and actual displayed frame. Preserve single writer/clock |
| T04 | Reconcile native client FeatureKey resolver + C query-only adapter | T00, current descriptor/lease contracts and T03 as needed; actual game-thread pre/post presentation+NP, unique binding independent witness and stale support/foreign lease denial |
| T05 | Minimal true AST action/seam where required by Foundation F2/F3 | T04, actual AST profile and owner; real input/abort/fall, no full GP040 action suite |
| T06 | Representative field-derived visual base | T01–03; palette/material channels, organic sample silhouette, world-scale texture/erosion, simple parallax, readable pawn; no gameplay collision in Y, no full GP060 generator |
| T07 | F5 minimal durable transaction integration design/proof | T00+T03 commit contract, B journal and independent head; explicit host-only writer, bounded recovery across partial commit; no lost ACK or duplication; full GP050 later |
| T08 | Reuse valid J3 evidence; decide minimal new canonical witness | T00, current J3 codec/receipt/pacing, actual INT25 TX2 vs old R07 MIN. If required port CP127/simpler actual payload route; exact build/private namespace, independent decode/re-encode; no guessed payload |
| T09 | F6 native benchmark and real MP stress of compatible configuration | T02/03/06/08; use existing F6 48 samples, R01 visuals, INT25/26 scoped perf. Measure actual end-to-end GT/solver/worker/raster/upload/fence/memory/queue and movement; state missing GPU timings. Do not raise limits just for PASS |
| T10 | Final GP030 requirement/acceptance evidence & rollback | T01–09 according to explicit scope; identical base hashes, real seam movement, coherent visible terrain/collision, representative style, actual table trade-offs. Final approval user; exact stage status no arbitrary percent |
Parallel independent preparation: B durable contract review, C native resolver source diff, A visual/benchmark planning and material audit. Serial integration into one baseline only; preserve legacy/GP020 and protected saves. Do not start late join/full GP040/050/full GP060, new engine or full chemistry. Historical accepted tests retained, new tests only changed-risk.

## Aktualizacja końcowa — 2026-12-06 (po Tester04)

**Delta kolejności:** zwykła native SP/MP kompatybilność podstawy po GP020 potwierdzona, nie ponawiać. Pozostałe: wybrać na podstawie pomiarów D-02 i reprezentatywny profil; uogólnić aktywne chunki/kolizję/render tylko tam, gdzie wymagane; właściwa bazowa oprawa; domknąć F5 native i minimum read-side F2/F3, F6 performance. Nie traktować świeżego scoped PASS jako akceptacji F1–F6. GP040 action integration i GP050 late join/destrukcja są kolejnymi etapami, nie powodem blokowania rozpoczęcia GP030.
