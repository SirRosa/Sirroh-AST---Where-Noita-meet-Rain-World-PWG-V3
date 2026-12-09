# CP410 — actual native build MP, 128/10

User decision CP406 applies. Direct D:/PWG build, no separate project copy. Protected saves remain unchanged. No PowerShell policy change.

## R01
- Candidate `7a01a27bfa538ce1cf0a50afcc72f4b1904f26a4`; plugin DLL SHA256 `f83deb146a7afcc125478fc5f804e08e0920e46b78b2ea8cca3cfc7d1c5103fd`.
- Real host PID 6800, client PID 36028; connected, reset passed, bilateral writer and possession receipts accepted (player IDs 256/257; host authority, client autonomous; pawn epoch 2).
- Host x=-1000, client x=-800, both y=0,z=126, velocity zero, half-height 86, dynamic owner inactive, grounded=false. The probe incorrectly required grounding before native owner activation. No activation/NP10 agreement attempted in R01. FAIL_RUNTIME `timeout both grounded stationary`; not evidence of NP10 production failure or success.
- Both UE processes exit 0; faults empty; slotReleased=true, protectedSavesUnchanged=true, inputsUnchanged=true. Runner exit 2.
- Local evidence: `D:/0 Sirro/Reports/GP-040-A/CP407-NP10-MP-128-R01/runtime-result.json`, host/client UE logs SHA256 `8d367cc820e934ce2de315ed4270834c0f3c652ced5e6ce35708ac3f0427b678` / `fcaf0ef400df380ede959df4c864e78fe1f0f261a09f06f58cf5b7a64eaf7201`.

## R02
Probe correction `f5c84a11b16f931b7660827958c8ddfe66f6074b`: before activation require exact inactive stationary reset spawns; retain grounding check after actual field alignment. Product candidate and native gates unchanged. Started real R02 runner PID 14356 on same candidate/profile; result not yet known at report creation. Manual Catch/relative grip/release/visual acceptance and 256/5 remain open.
