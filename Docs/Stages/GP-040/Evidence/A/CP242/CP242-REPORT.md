# CP242 — GP-040-A16 / LEDGE
2026-12-08, Europe/Warsaw. Parent checkpoint CP237 9b00dbde83cb0a5a4a64453d00d88cefae23483f. Read main AGENTS.md, DEC-040-024, assignment A16, CompletionChecklist.md and CP237. No restart of NP:131 or CP237 tests.

## C08 — original graph / applicability
Actual BPC export D:/PWG/Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/exports/32599a603cc2fd7fcba7.json SHA256 0CBC8B955BC51680B59FE1CC9485C90EA9E6EDCB5AD9C18E79B66AD560C3B91B; 2551 nodes, 2955 connections. Local read-only audit CP242-c08-audit.py PID 35928 exit 0.
- LedgeMovement: 810C3B19 Ledge Rotation -> A8AF6EFC GetForwardVector -> F843993C vector multiply, horizontal input drives the authored spline tangent. Get Ledge Movement Location uses distance along spline (8443CCE9), transform at distance (2C3A7E6C).
- Get Current Ledge Transform: 44425088 nearest spline rotation -> C6F49A73 GetRightVector -> 9EFD55F0 multiply -1 -> F995D1C5 MakeRotFromX -> EF6246D5 returned rotation.
- Original In/Out Corner traces 3F47971A / AF74F7EC: sphere radius25; both gates absolute dot of wall normals <0.15 (397647BE / 0217D10E). 
- Native static contour admission: BoundFieldTraversal::outward accepts convex endpoints of horizontal top run with vertical ghost; authored wall normal is +/-X (NOT the top anchor's +Z normal). With upright pawn and wall-facing direction, horizontal tangent is +/-Y, XZ projection zero; abs(dot) of all four pairs of admitted static wall normals is 1. Thus original horizontal shimmy and perpendicular corner are not applicable to that static XZ subset. No invented vertical shimmy or depth movement. C08 remains open for disposition/possible distinct POI/body geometry; no gameplay PASS.

## C06/C07 code
- CP238 7dedc99b41e9b30ebdc4a8a79bae09b467b03dea: Lower Drop candidate classification before profile-specific clearance; both style profiles queried, deterministic nearest/tie handling, same selected style in host/AP validation. Unknown/Incomplete fail closed.
- CP239 abe55806b8ddc5a425747e2fe4774a85b456e870: new portable J1 style regression source.
- CP240 5cb0e75c32c6dbf9de0a1e4f7eeebfeadc54002a: BackHop geometry discovery uses four authored offsets, style filter, dedup and deterministic ordering; exact chosen montage terminal capsule/obstacle validation before offer; preserve predecessor and existing replay/ACK/root witness. No new motor. Bounded query budget per variant; cost still to be measured.
- CP241 d3e3d5031ad68f48e0d6144b47a75add7f0c3711: regression extension, real J1/Box2D fixture source for Braced/Free, mirrored Lower Drop and BackHop destinations, 128/10 and 256/5. Not executed. BackHop source is not a retest of CP237 motor.
- Local stage D:/0 Sirro/Reports/GP-040-A/CP238-Stage. CP241-stage.py PID41488 exit0 checked actual D:/PWG preimages before writing isolated copies; live sources unchanged.
  - BoundFieldTraversal.h pre 78265677a76c1fa5db124ba21c67fa0d68686a57 -> staged 54978900c7a05328bd23f5447070d4da7f460ab4
  - Runtime32.inl pre 46d1f80b9921eab5f3774bc361fd48431a399894 -> staged 1153442281624a44e86976c89c481c21842df6bb
  - LowerDropStyleTests.cpp staged 2ffe7f003c3d8581814b3456e3d19614be73edcc
- Build/portable regression/live MP/visual all NOT_RUN on new source. Prior scoped evidence retained, not transferred automatically to new candidate. D:/PWG still CP237 preimages for two edited files. No main changes.

## Checklist
| ID | state after CP241 |
|---|---|
| C01 | deferred by DEC-040-024; existing scoped evidence, MP dependency open |
| C02 | previous scoped Catch/Hang/release; live visual open |
| C03 | NeoStack separate IK/RIG task; no duplication |
| C04 | existing near Braced upward 36/38 only; real BPC/MP still open; actual other style montage files observed but exact chooser rows require admission, no guessing |
| C05 | prior scoped vault evidence; moving actual MP open |
| C06 | IMPLEMENTED delta CP238, regression staged NOT_RUN; missing actual gameplay |
| C07 | IMPLEMENTED delta CP240, regression staged NOT_RUN; missing actual gameplay |
| C08 | STATIC_XZ_NOT_APPLICABLE evidence; no blanket PASS, POI/body distinction pending |
| C09–C12 | previous state; no new evidence |
| C13 | CP78 denial preserved; no replay/bypass |
| C14–C15 | previous state; no new evidence |
| C16 | CP227 scoped native, real presentation open |
| C17–C22 | previous state; no new evidence / formal acceptance and synchronization open |

## Slot / next
First safe UE/BUILD window reserved for GP-040-NEOSTACK; no competing local build or UE launched by A16. No confirmation of receipt by NeoStack in this chat; do not assume completion from empty process census. Parallel K8C allowed. After explicit return of slot, recheck both live preimages and stage hashes, deploy only owned source delta with backups, compile existing target, run new LowerDropStyleTests.cpp and relevant targeted regression; use true human input for gameplay MP, not automated input. C08 static restriction for conductor/user disposition; continue independent C04/LEDGE then WORLD according to DEC-040-024. No full GP-040 claim.
