# GP-060: local foothold tolerance on ordinary generated terrain

## Verified in Unreal
- Ordinary generated field 1415, profile 128/10, field `597cbd1291713b47`, 2399 original contours. Developer no-save standalone, explicit opt-in `PWGv3GP060GeneratedUnevenFooting`; no geometry prototype or edited cells.
- Run `3412d12f`, build SHA-256 `3adac8148dd74ab891c4bd2083ca5aa7764818cd780055c214956912ac005ba5`: launcher and game exit 0, 15/15 exact receipts. Original AST caught `(-220,250)`, transitioned to HangUp, finished at its independently bound support 1187 and resumed Walking near `(-172.68,325.993)`. Actual support at z=240; the observed continuous footprint was 110 cm wide with 30 cm relief.
- Exact capsule clearance, real lower foot contact, grip identity, original authored action and motion constraints were retained. No bypass, teleport, change to AST assets or contamination of saves. Previous manual build restored. The local integration is not merged to this branch or main; this commit does not activate the flag here or establish MP behavior.

## Bounded generator-side candidate
`G6GentleLedgeCut.h` enumerates only a single exposed layer, at most three existing cells, behind a face. It prefers keeping a valid natural ledge, never raises the level, and must be accepted by full capsule clearance, grounded lower support and connectivity before publication. It rejects cases that would require filling a void or flattening a tall step. Portable regression passed on a capped shoulder and its mirror; flat, hollow, tall protrusion and invalid bounds remain unchanged.

Neither unchanged 3367 nor 1415 produced an eligible failed-lip trim within the narrow scan. This proves the guardrails, not a deployed terrain change or visual acceptance. No flattening is enabled in the ordinary generated field. Reuse this alongside the existing G4 validator only on a demonstrated need. Do not copy the failed 5150 staircase substitutes.
