# GP-050 CP107 — MAIN8 SP course handoff

Source commit: c328c5788150f081ba7fb7aa9076cc3fa0c81b18. Parent CP106: 4ff6393455f0c04503c4c7d2693c6f0b099b1fbd.
Decision: DEC-050-015. User reserves heavy runtime SP/MP for himself with executor monitoring. No runtime launched.

## Evidence
- Canonical 128/10 terrain: 256 added cells, 20 transitions, 44 collision contour runs, 2 owners, 2 atomic reject cases; native C++ test exit 0.
- First UBT failed with two C2181 errors in UE_LOG branches. Fixed braces. Final UBT exit 0, Result: Succeeded, 23.25 seconds, log SHA256 13c2ccd0f43e24b0c3b4371854c2a3f9283a25f052b6ddf5037df421683d9c88.
- Plugin SHA256 222db7731d19ff976a42b079ebd517fda46557b56d9c0b46ab3cd7f4d83822d8; game SHA256 6d7830b92dd23a7e51a8e9cfe572832ed7ec557462af61a036bf2ef2b2ab3cb4.
- Exact 9 changed-source Git blobs match local files; DLL hashes, module build IDs, original saves match. Read-only preflight exit 0, no conflicts. Backup CP106 DLLs, module manifests, and changed source preimages only at D:/PWG/Docs/Backups/GP050-MAIN8-CP107. No PDB archived.
- No changes to Mover, base animation graphs, collision owner or original save data. SP-only scoped terrain/writer witness. Render traces record raw foot/ball bone positions, ground hit, gap, pelvis and actor; raw bone gap is NOT proof of sole contact and traces do not individually identify canonical terrain. No claims of actual SP/MP or visual acceptance.

## Operator test
Use D:/PWG/START-STEP-COURSE-SP.cmd only when Paweł authorizes and is available for monitoring. Default Python mode is read-only. Unique role save root; no automatic input or F5/persistence. Wait for native writer readiness, F9 once, then walk in both directions across 10/20/30/40 cm rises and dense steps without jumping; inspect running separately. Close normally. Evidence: per-run UE.log, bridge/state.json, attempt/result.json. Observe GP050_STEP_COURSE_READY and GP050_STEP_RENDER_FRAME/CONTACT/READBACK; compare physics position/grounded, stance foot drift across time, pelvis relative to actor, actual visual smoothness and foot penetration. Do not treat successful launch or observation as acceptance. MP after SP verified. No autonomous heavy runtime.
