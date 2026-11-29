# GP-010-B2b — final executor delivery (2026-11-29)

**Status: VERIFIED_SCOPED / PARTIAL. Allocation exhausted; no additional run authorized.** Actual standalone persistent and multiplayer persistent runs completed successfully. Ephemeral gameplay/denials/reset verified across consumed E02/E03 but their terminal FAILs remain. Live controlled focus loss and short native CSV handshake remain NOT_RUN; do not mark whole GP-010 or all B2b requirements PASS. E2/G remain conductor-controlled WAITING. No GP-020, no E2 performance matrix, no changes to native candidate/shared AST/engine/production config, no changes to Progress or Bugs. No UE/UBT/ShaderCompileWorker/LiveCodingConsole active after final audit; desktop released.

## Candidate and corrections
Main reviewed 46aeb5898cbe79a8cd05a71a41099f188a5d0fde, conditional delegation in GP-010-Progress.md. Exact native candidate 463bb7e7f622392f0c9e5766e6c8c577e1f9f880, DLL SHA256 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, UE5.8.1 CL56057345, map /AST_PWGv3/Maps/L_PWGv3_Sandbox. All final protected native files 40/40 + IMCs 2/2 and original production saves 3/3 rehashed. 
- GuardFix 907002cc9e173c99115019ac0ce52f577c09df70: full guard schedule from completion; 58 Windows tests twice; live verified within scope. Full guards remain expensive; never bypass during held input.
- StatusFix c6353507bf2356c165b5b333555174a562a3dbc3: atomic status publication bounded transient retry + shared-delete reader; 62/62 Windows tests twice; actual terminal publication and normal stop proven by P02s.
- BootstrapFix dd1ad27b444dbca3fdc128ceadd9a3e563b3ed90: first native persistent fixture has no reset interval; explicit scope retains real writer/full-ready, identity/geometry, actual lifecycle for all subsequent resets/loads; 67/67 Windows tests twice; live SP/MP proven.
- ObservationFix e735a2d167ba483d9d460aa5026b286bdc774255: passive already-owned native observation distinct from command heartbeat gate, bounded 45s, same role/session/PID, actual fresh native state; 70/70 Windows tests twice; manifest 10/10 pinned Git object and bytes, staged 9/9, SHA256 7294689041cae4d8f660b3a40a8cfd79cbbd55b4b52ea12d9948a49903e4dd45. Runtime confirmed by MP-P02. Actual commands and stop still require fresh status. No Linux CI result claimed for these corrections. Driver files are private local helpers, not native or production changes.

## Actual run ledger (preserve original terminal results)
| Run | Actual disposition |
|---|---|
| SP-E01 | FAIL before game launch: guard scheduling; integrity PASS, no UE child. |
| SP-E02 | Physical D +97.7039cm, jump +96.4938cm Z, Save/Load DISABLED, Y0, actual rendered window. Three scoped gameplay PASS; terminal FAIL status publication WinError5; cleanup and integrity PASS; postmortem index 94/94. BUG04 reproduced by deliberate share-delete reader stress, not ordinary failure rate. |
| SP-E03 | Actual physical scenario/reset PASS, four blocks and full-ready, epoch0->1; terminal FAIL game exited before controlled stop. Executor's premature response was procedural error, no attribution to user. StatusFix terminal publication succeeded; index57/57, integrity PASS. |
| SP-P01 | FAIL harness bootstrap expected nonexistent initial fixture reset lifecycle; native first fixture actual applied and writer/full-ready observed, no gameplay commands; index54/54, exit0 native, integrity PASS. |
| SP-P02 | COMPLETE, driver and supervisor exit0, native game exit0; five gameplay PASS, Save/Reset/Load, same IDs and restored X/Z, Y0, immutable 206B snapshot, no autosave, actual lifecycle; index144/144. |
| MP-P01 | Driver FAIL on 8s passive timeout during actual 19.59s full guard. Both roles actual full-ready, no gameplay commands. Supervisor COMPLETE and both game exits0, index89/89, integrity PASS. Not a completed 60s stability test. |
| MP-P02 | COMPLETE, driver/supervisor and all three native processes exit0, 8/8 gameplay test results PASS, 61s stability and reconnect separately PASS; index254/254. |

Historical results and hashes: Live-Checkpoint-01 through Live-Checkpoint-08 and earlier B2b Report/Manifest. SP-P02 checkpoint06 commit 3f8a674b8c3bfa673d7c8d8aed34ad828a3840e3. MP-P01 checkpoint07 8d3d752c6774c862dfdeca743eb0fbea2ed3e8be. MP-P02 delegated preprobe/approval checkpoint08 9f00fc3562fe75c125c61e5858c159560f3dca60. All original consumed roots immutable. No E04, P03, MP03 or new native launch without conductor decision.

## MP-P02 actual completion (final)
Run 20261129-GP010B2b-MP-P02. Exact delegated config b249ca86e262ee81825227308743cb24da06ee5de0ca248058982f09b256e383; approval fafb92c1e3391948d37b6dddd428055ef36eed2aada8427858381f4338f1ef85. Fresh preflight passed actual stage9/9, exact 42 hashes, three saves, roles host:1/client:1/client:2, free TCP/UDP17789, idle UE. Driver SHA256 a6c5ceb68dee3ee5e1ca5f0cd8e3c2d9be632cd1579724ce7f251f78c4f070c6. Actual supervisor PID13748, host PID10820 HWND28053190, first client PID5280 HWND26284280, reconnect client PID3044 HWND2492944. Actual 928x1025 split windows; loopback, authority/autonomous peer states, separate persistent principals, physical initial fixture, native accepted full-ready; do not infer automation of focus from foreground observations.

Stable interval: 60 actual paired samples over 61.0s; max gap 1.062s; native host seq3402->4215, client1167->1980, seed1000 Control epoch0, Y0 and bilateral peer positions within3cm. 22 samples had status age >5s (max21.31347s), both native states fresh; ObservationFix demonstrated, no command issued from stale heartbeat. All samples preserved JSONL and JSON, equality verified. This is scoped local MP stability, not long-term networking or throughput benchmark.

| Actual harness test | Result | Observation |
|---|---|---|
| MP02-host-move | PASS | X -97.333676cm, Y0 |
| MP02-client-move | PASS | X +207.868903cm, Y0 |
| MP02-save | PASS | Native Save: PASS; one 286B immutable snapshot, both saved positions and principals independently observed |
| MP02-client-denials | PASS | physical Reset/Save/Load and Mode all denied, host seed/epoch/scenario unchanged, snapshot unchanged, no client namespace |
| MP02-reset | PASS | seed1001 GP010F_Climb, four blocks, epoch1, both roles actual fixture/full-ready and same principals |
| MP02-load | PASS | seed1000 Control, epoch2, same persistent principals, X/Z restored both roles, Y0; actual lifecycle |
| MP02-host-post-load | PASS | X +121.172086cm, Y0 |
| MP02-client-post-load | PASS | X -214.043499cm, Y0 |

Save/Load actual host X/Z (-1057.335849893054,88.150001837872) -> (-1057.3,88.2); client (-551.8144677242254,88.14999601168071) -> (-551.8,88.1). An intermediate live observer sample during BUSY showed host X -969.63955 and inconsistent peer X; final full-ready oracle and independently paired final states showed restored X/Z within 0.1cm. Do not equate transient state with final restore or claim precise cause. Physical subsequent movement passed. One snapshot-1.pwg SHA256 984c9f5a2356175de52e0d00d0bea5b2b5af0a8a7d39c18c7f83ec1a64fce7b8, unchanged by denial/reset/load/movement/reconnect; no autosave or client persistence directories.
Reconnect actual new ConnectionId, old peer departed, same ProfileId/PersistentPlayerId, unchanged host connection and committed hash, both full-ready; no server restart/import claimed. First client exited0, second client exited0, host exited0, supervisor and driver exit0. Terminal COMPLETE, cleanup_errors [], owned_remaining {}, integrity PASS; no stale ready/legacy .sav/held input. Official stop exit0, actual terminal publication. 55 per-test captures (3+3+7+16+13+7+3+3); raw captures retained and hashed, not all visually reviewed. No kernel-level isolation claim.

Actual native save_end PASS 18.603ms, load_end PASS 2277.019ms, eight lifecycle records. Reset request-to-input-ready 42971.304ms, load-associated reset pair 28201.253ms (includes external writer/guard/readiness, not pure game fixture performance). Slow guard and slow starts are observed overhead, not a pure native benchmark. During startup native log had interpolation-starved warnings; not a demonstrated connection failure. BUG04 remains OPEN: native state_publish_failures still increased during ordinary observations, no native fix. BUG06 remains OPEN: historical MP Load IO_ERROR not reproduced in successful P02s, no claim of resolution. Climb is fixture label, not tested traversal.

## Actual evidence and handoff
Private root Saved/ChatGPT/PWGv3/GP-010/20261129-GP010B2b-MP-P02.
- GP-010-B/index.json SHA256 a7ab1a57d9b36b10e534dcb7e509474603597b41bd61ae59ee602483799ff62c, 254/254 independently rehashed by executor.
- GP-010-B/result.json f5f63f4d6be9e78242c32b88d72b4024f997a8dc4c64bdd625fd68a59086f969; status.json 9d6040523680bd54cfbee50ee14294cb2610da0d67487b965fca602d24d5fc2f; events.jsonl f6f9f7e925dbd9b6c62030dd2e9c6d2e1e93a6adb0a4da7e371c47bd4e659ab6.
- before/after-private.json equal SHA256 f8de58ae72e6bf7b590e33c3c56020eb201c01ceec9c7c2bd65a647f6b81aacf.
- GP-010-E/b2b-closed-audit.json c7ecdc4eb75a6bed0fec96f26c9dcc6683977b473c7591fd34b6d22a87f77f58; b2b-final-supplement.json cf729339f7908db2542beea17dc95179c6878c506d1a19bc4de6bc134b64fceb includes 16 external evidence hashes, actual sample/lifecycle/restore/reconnect rechecks and UE_idle=true.
- MP02-60s-bilateral.json 03f99af0aaa7b1dd4ff432db5f9a1d390af04963acf594735c359f9a8854f13f; MP02-60s-bilateral-partial.jsonl a860ece0e162f3a5686f8f3284f2c7eb6af291b686efc21262ff6058f441f85f.
- MP02-driver-outcome.json 7592dce30ce6fd30a5089541189de944f5fbd36bef6416723a9f55f66486518c; saved-bilateral b0ae1a30941133bb5f197883bd0b3283674ecd32449694941a2f3014c86be17b; loaded-bilateral cb13de2f75eee5eea14b2a59fece3ec2e90413409f2b4a4bb746c8fa7418eb59; reconnected 3378e207ae60503cab1dd442e83d631ce3cfd19202e918ed7d84609da8a7a81d (all MP02-prefixed in GP-010-E).
- SP-P02 actual closed audit ccd01838b56ee682117e0e429eeae1e0da6b5b2656984aabe78dda47753a88eb, index d79fefbbd448849acc6bbaa3b796d2ba9a77336d7a85365b748a21edce3f76f3; 144/144.

Conductor decision required: accept VERIFIED_SCOPED/PARTIAL and integrate own B corrections, or allocate a fresh exact run for remaining live controlled focus loss/abort and short native handshake. Offline focus loss release tests PASS, actual controlled loss NOT_RUN. Observable benchmark gate intentionally rejects independent fixed benchmark operation; no CSV interval requested and no bypass, E2 owns separate matched profile. Reuse qualifying SP-P02/MP-P02 evidence; no blanket repeat of accepted matrix. Preserve original failures, remaining BUG04/06, and distinction between status COMPLETE and actual test PASS. E2/G and GP-020 not started. Allocation released.
