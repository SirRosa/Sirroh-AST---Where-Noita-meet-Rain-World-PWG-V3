# GP-060: local foothold tolerance on ordinary generated terrain

## Verified in Unreal
- Ordinary generated field 1415, profile 128/10, field `597cbd1291713b47`, 2399 original contours. Developer no-save standalone, explicit opt-in `PWGv3GP060GeneratedUnevenFooting`; no geometry prototype or edited cells.
- Run `3412d12f`, build SHA-256 `3adac8148dd74ab891c4bd2083ca5aa7764818cd780055c214956912ac005ba5`: launcher and game exit 0, 15/15 exact receipts. Original AST caught `(-220,250)`, transitioned to HangUp, finished at its independently bound support 1187 and resumed Walking near `(-172.68,325.993)`. Actual support at z=240; the observed continuous footprint was 110 cm wide with 30 cm relief.
- Exact capsule clearance, real lower foot contact, grip identity, original authored action and motion constraints were retained. No bypass, teleport, change to AST assets or contamination of saves. Previous manual build restored. The local integration is not merged to this branch or main; this commit does not activate the flag here or establish MP behavior.

## Bounded generator-side candidate
`G6GentleLedgeCut.h` enumerates only a single exposed layer, at most three existing cells, behind a face. It prefers keeping a valid natural ledge, never raises the level, and must be accepted by full capsule clearance, grounded lower support and connectivity before publication. It rejects cases that would require filling a void or flattening a tall step. Portable regression passed on a capped shoulder and its mirror; flat, hollow, tall protrusion and invalid bounds remain unchanged.

Neither unchanged 3367 nor 1415 produced an eligible failed-lip trim within the narrow scan. This proves the guardrails, not a deployed terrain change or visual acceptance. No flattening is enabled in the ordinary generated field. Reuse this alongside the existing G4 validator only on a demonstrated need. Do not copy the failed 5150 staircase substitutes.

## Original approved 3367 without the generated return stamp
The unmodified basin candidate `bad74e9eb43756ef` loaded in the actual game (run `b0665c0d`, `d092433a048fa1b9309d99d8ad48c04658925127f88a5ab05b9d0d5ac9175d70`). 10 collision owners / 2512 contours, actual player support at spawn x=-400 floor z=10, 1600×900 viewport, 111 decorations, no generated return corridor, no change to protected saves. The owned readiness probe stopped after handing off control; no test movement. The previous manual build was restored and hash-checked. A local no-save manual launcher is available; its archive/rollback pins were checked without opening a second session.

Portable G4/capsule probe at original natural lip `(910,-570)`: continuous support 120 cm wide with 30 cm relief, expected lower footing near `(849,-550)`, zero edits. This is candidate geometry, **not** a proven climb or full cave round trip in 3367. Next proof is a real AST climb of that natural ledge, not another readiness or staircase trial.

## Full AST path gate for new uneven-footing mode
The local no-save 128/10 opt-in uses the existing full authored G4 witness for each admitted uneven HangUp offer before replacing the old grip. A clear standing capsule is necessary but not sufficient. Exact support is recovered from the current real top collision, not copied from the grasped edge; flat-path and MP/replay defaults still use their original selection. No modified clip, path correction, collision filtering or start-pose override.

Both native checks used local build SHA-256 `8e3db635e339f57be41b9c9babfb7a21ba363f417277cbf3d32dab3ce5c1db44`:
- 1415, `a319359e`: **16/16**. Clear authored movement passes preflight and completes on lower original support 1187, no terrain edits.
- Original 3367, `41ac4f4a`: **18/18**. Handhold at (910,-570), 120 cm connected lower foot space, but obstructed authored move is refused before a new motor starts. Original native grip retains x=962.321/z=-647.860; no forced climb, fall, or modified save. This is a safe rejection, **not** a successful climb or exit on this ledge.
- The two-cap test `d3103da9` got past the original obstruction but contacted another riser later during the same authored clip. The experimental field is not included in this branch change. The positive and negative outcomes are separate from art review, a full basin exit and multiplayer acceptance.

The branch includes only the proven version-2 Developer opt-in support and its scope guards, not the failed bevel or alternate-route control flags. The evidence is from the in-project local build; the exact published branch tree has not had a separate engine build. Default and main are unchanged.
