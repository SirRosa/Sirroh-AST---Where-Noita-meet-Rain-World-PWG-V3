# GP-010 — Final Report
2026-11-30 | **ACCEPTED_WITH_LIMITATIONS** (DEC-016, explicit user decision). Native reference build 463bb7e7f622392f0c9e5766e6c8c577e1f9f880, DLL SHA256 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, UE5.8.1 CL56057345. Integrated G main 2659343409599c6c39a7709a7fa2fdccc9933d93; user protocol update main 5e4be8fc568486537f45a5269a55da8bcb2bc9cf. No new native change in closure.

A/B/C/D/E/F/G scoped deliveries accepted; exact evidence and historical outcomes in GP-010-Progress.md and E2 FinalDelivery.md, G FinalReport.md. Actual AST pawn/Mover/IMC/animations, isolated standalone and loopback MP, X/Z constraints, fixture/reset, physical input and capture, authoritative persistence, real reconnect and SP restart/import, baseline SP/MP measurements and controlled focus loss demonstrated. Conductor rehashed E2 733/733, B2b final398/398, current candidate+IMC42/42, original saves3/3; G independent sample hashes3/3 and CSV6/6 (26,888 frames); G runtime NOT_RUN justified, no redundant test loop. Scope not production generator or full traversal/combat.

| T | Outcome |
|---|---|
| T01 | PARTIAL: actual standalone/build; PIE BLOCKED |
| T02–04 | VERIFIED_SCOPED; movement existence/axis/collision, MP loopback/reconnect; not full AST gait speed/traversal |
| T05 | PARTIAL: same-build SP restart/import/negative format, MP save/load/reconnect; same-build MP server restart NOT_RUN |
| T06 | PARTIAL: persistent reset/fixture; ephemeral lifecycle failure, controlled three resets and resource growth incomplete |
| T07 | PARTIAL: actual focus loss safety PASS_EXPECTED_NEGATIVE; injected crash NOT_RUN |
| T08 | PARTIAL: 800x600 baseline triplicates SP/MP, segmented movement, single overhead trials; controlled cold/warm/reset and v2 matched unavailable |
| T09 | BLOCKED safe copied v2 smoke |
| T10 | PARTIAL/BLOCKED scoped file rollback and integrity, no full detach/re-enable runtime |

BUG-GP010-04/06/09 OPEN. Preserve historical FAIL and BLOCKED. User accepted remaining GP-010 limits, requested repair of separate FIX-001 locomotion before further implementation. No GP-020 start. Read [Execution](Docs/Fixes/FIX-001-Locomotion/Execution.md) and [handoff](GP-010-ConductorHandoff.md).
