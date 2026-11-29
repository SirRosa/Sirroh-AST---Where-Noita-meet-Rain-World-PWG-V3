# F2 interim results — checkpoint 05
| Scope | Result | Evidence |
|---|---|---|
| UBT/UHT | PASS | build1 38.92s, build2 18.86s, build3 31.98s, build4 29.31s, build5 30.48s; all exit0 |
| F-01 visible physical SP HUD | PASS_SCOPED | F8, controls, physical double-click, actual visible panel, mode draft only, Save/Load DISABLED in ephemeral; actual baseline and post-close movement |
| F-02 SP physical reset | PASS_SCOPED | Attempt12 three Control and three Climb resets, seed change, two/four blocks, deterministic geometry, epochs 0->6/2->8, 6/6 real movement after reset |
| Movement input chain and correction | PASS_SCOPED | Attempt11 actual key/IA_Move=1, yaw0/180 produces Y vector; yaw-90 produces X. Attempt12 fixed yaw -90, 10/10 actual movement probes, 0 Y drift. |
| Capsule clearance | PASS_SCOPED | 100cm +/-X at initial start, actual fixture obstacle +X 53.6cm, static map +Y 92.95cm; not a global map audit |
| Rollback/recovery | PASS_SCOPED | Attempt14 real blocked start X=-410, APPLY_FAILED rolled back not ready, old geometry/player position/identity retained; recovery epoch2 pawn5, 410.826cm actual movement, runner/UE exit0 |
| F-03 persistent SP and MP | NOT_RUN | three fresh preprobed roots and runner ready |
| F-04 repeated resources and diagnostics | PARTIAL | stable SP F blocks/handlers/timers, actual input/collision/position and time diagnostics, MP pending |
| Audit | PASS_SCOPED | 17/17 source, 3/3 production saves, zero UE, no held inputs. 129 screenshot hashes across audited attempts, 57 current build. |
 
Private evidence: checkpoint-05-audit.json, sp-ephemeral-10/11/12/14, input-chain-summary.json in attempts11/12, role UE logs, build-04/05.log, preprobes. User-assisted focus, no automatic activation claim. Attempt12 runner coordinate failure retained; attempt14 rollback succeeds. F2 overall PARTIAL, no B2 approval.
