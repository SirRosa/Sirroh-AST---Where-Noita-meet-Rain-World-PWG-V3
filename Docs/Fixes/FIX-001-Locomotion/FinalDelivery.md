# FIX-001 — Final delivery (scoped)

Status: CAUSE_CONFIRMED / FIX_IMPLEMENTED / VERIFIED_SCOPED. Original 165 cm/s run mismatch resolved; representative SP and MP locomotion/ownership regressions verified. One host sprint-right sample-count limitation, not a fully green per-direction matrix. No GP-010 reopening, no GP-020, no merge to main by executor.

## Source and cause
Base main d6cac23f756619342548e26eba35d0a35f50d360. Branch work/fix-001-locomotion. Candidate source commit 63ba6bfc352f276eb41d0c89d4750b2797f5045d. Backup branch backup/fix-001-before-runtime at base; targeted local originals preserved. Compared base to candidate: exactly one source file, Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp (+84 lines, including opt-in read-only diagnostics). No edits to AST BP/IMCs/Mover/v2/production config, no map asset change, no speed multiplier, no gait state machine, no animation override.
 
Runtime causal A/B: same isolated standalone pawn, same epoch/seed/build, native physical A/D. Actual pawn locally controlled, AST cached ownership default/false, WantsGait Run, physical movement override Walk 165, animation Run. Verified Set Local Controlled signature NumParms=0 and ParmsSize=0; invoked once on same pawn using diagnostic F10. Cache became true, actual gait and animation Run, override 375. Before medians 165/165 (11/12 samples), after 374.93684/374.88448 (6/7 samples), Y=0. This confirms missing RefreshASTPossession as cause, not just correlation.
 
Final patch restores AST's own ownership contract on sandbox OnPossess, AcknowledgePossession and relevant previous-pawn OnUnPossess, with valid-pawn/controller and signature checks, nonlegacy scope. Removed F10 diagnostic mutation. Existing read-only evidence is available only through explicit isolated harness diagnostic flag -PWGv3Fix001Diagnostic; no ordinary runtime gait intervention. Native StateManager, Mover, AST actions, and animation contracts still determine motion.
 
Diagnostic commit 4494004c39226586c1d01a30524de826821d37f4; diagnostic DLL SHA256 53fc2dcf5759192d64c7ea748d8ae47c760e18cf32076eb9940fd02d17683ec0. Final candidate source SHA256 80ab77b98e0b7767534edbef6be2cd07cb7001584583ee8ae362e12f8f80a0d8, source blob 58992c4756b48012412ab35ee0f161da0f0aa2ef, final DLL SHA256 716b926b135e87be5efe41a45d1e5b94bc5abae95d2069bc0a8bc8006ced9f65. Actual UBT succeeded exit0, four actions, 17.11 s. Initial candidate compilation failed because FKey::IsKeyboardKey is unavailable; fixed and rebuilt successfully.

## Targeted regression, final DLL
Physical A/D, native LeftControl walk toggle, LeftShift scan code for sprint. Exact native effective instance speeds Walk165/Run375/Sprint585. Median actual mover velocity (cm/s) of distinct near-target grounded samples; tolerance ±5%, minimum 3 samples. Native movement gait and animation gait match desired state and effective override for all measured gait rows. Y=0 on all rows.

| Role | Walk A/D | Run A/D | Sprint A/D | Status |
|---|---|---|---|---|
| SP | 163.42 / 162.91 | 372.95 / 371.90 | 578.62 / 579.64 | 6/6 PASS |
| MP host | 164.11 / 163.94 | 369.94 / 373.16 | 578.50 / 573.43 | 5/6 PASS; sprint D only two samples, peak 582.98, insufficient sample count |
| MP autonomous client | 163.79 / 163.90 | 371.30 / 370.50 | 572.37 / 580.68 | 6/6 PASS |

17/18 strict directional checks passed across three roles; host sprint-right diagnostic verdict remains false solely for 2 vs 3 settled samples near the collision boundary. Both measured speeds within tolerance, correct Sprint gait and anim gait, override 585, actual displacement +494.64 cm, Y=0. Host sprint-left fully passes; sprint independently passes in both directions in SP and autonomous client. This is representative verified scope, not full Cartesian matrix. No further full-session rerun just to turn sample-count limitation green.

SP: reset/respawn epoch 2->3 / readiness 0->1; native cache true, run median 369.10 PASS. Jump rise 124.55 cm and grounded landing PASS. Physical W/S Y=0 PASS. Rightward collision stops at X=-492.01, velocity zero PASS. 
MP: host initial possession, reset host epoch 2->3 and client epoch 2 (readiness 1); distinct client ID, physical control on both roles, host loopback only 127.0.0.1:17785. Disconnect client PID 27244, observe peer removed, reconnect new PID 20056/new connection ID, possession epoch 1, same fixture ReadyEpoch1, actual cache true; run median 373.17, dx +322.22 cm, Y=0, gait/anim Run, override375 PASS. Actual ReMCP HWND/PID focus switching verified. All final test roles exited0.
 
Actual capsule displacement and velocity are recorded. Short dx/dt estimates from wall-clock observation are noisy, especially MP; not a precise speed oracle. Actual rendered PNG captures during and after gait in candidate runs preserved (pixel/foreground guards). Diagnostic A/B captures are not a frame-by-frame animation analysis; no claim of independent visual film review or exact foot-contact synchronization. Animation gait matched actual gait in observed candidate rows. User may independently inspect visual feel. No full v2 runtime, traversal/combat/parkour audit, or broader GP-010 matrix; shared assets and code untouched.

## Evidence and integrity
Diagnostic root: Saved/ChatGPT/PWGv3/GP-010/20261130-FIX001-DIAG/GP-010-F/sp-ephemeral-2, PID27576; actual A/B sample hashes and backup details in RuntimeCheckpoint.md (f43ad93d76ca8a6306b03c5869f84c660277fe22).
Final root: Saved/ChatGPT/PWGv3/GP-010/20261130-FIX001-FINAL/GP-010-F. Private complete candidate.json (50 source/assets/IMCs/DLL paths), production-before.json, build.log, preprobes, regression-sp-2, regression-sp-4, regression-mp-1, local regression_v3.py. Per-run samples, actual writer evidence, readiness, events, captured PNGs and summary. Exact SHA256:
- candidate.json 594881fd73fca57dcbc96e70b3fd4cfab28df2a911875f8121695baaae6390c5
- production-before.json ca6e4165c0cab1eb99595beedf946dfe931668a11f66e427d01711684c7db022
- build.log 901441d7fb8291cee2fabae03f96cf8195cf16e80e317037929905d70a1b9e7c
- regression-sp-2/summary.json 809e6b6dd1f91d26e3bfaf56747bca8ff6fc167f94804c4a91a3cb7434bd81a2
- regression-sp-4/summary.json 3aadf25dbb4e7625d03939244a1db0df19683b978d39450d449a183ed87d55ef
- regression-mp-1/summary.json 863f6436f4d9479b6fcd65d8cd376cb1a4f07513a6ba12c2242b155b366a6626
- regression_v3.py 38639899046ff2e34418803e324e39f944785d41ba8983e16e9c0b5b429e55cb

All physical-input sessions required native physical probe, DEC015, actual writer observation, isolated root, full readiness, and pinned source/asset/DLL hashes. Every final regression verified 50/50 protected hashes and 3/3 production saves unchanged; clean close with no held keys, stale readiness, test .sav or persistence. Final process check NO_UE_PROCESS; completed Polish desktop-release notification, slot released.
 
Failed/aborted attempts preserved: diagnostic attempt1 missing writer pilot flag stopped before input, final SP1 spawn x260 intersected existing step (adjusted test coordinate only), SP2 Shift virtual-key input yielded IA_Sprint magnitude0 (not gameplay failure; scan-code retry SP4 passed both directions), SP3 aborted before launch on actual active desktop, then user released and fresh SP4 passed. One host sprint-right insufficient sample count as above. No failed test erased or reclassified as strict pass.
 
Conductor decision: accept scoped FIX-001, review one-file candidate and integrate only through normal conductor workflow. No other GP changes.