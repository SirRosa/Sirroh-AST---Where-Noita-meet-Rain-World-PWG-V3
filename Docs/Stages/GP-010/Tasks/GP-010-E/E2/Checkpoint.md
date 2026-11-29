# GP-010-E2 — checkpoint 01: preflight and delegated fresh SP-E01

Status: PARTIAL / PREPROBE_VERIFIED. No new gameplay or benchmark PASS; not stage acceptance. Base/main independently resolved 7d5559d1c0f31ae9789bb379e30427632d525f2f. Branch work/gp-010-e2 created from exact base. Native source 463bb7e7f622392f0c9e5766e6c8c577e1f9f880, DLL SHA256 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, UE5.8.1 CL56057345. No native/shared/engine/config edits, no production save writes, no user backup touched. No Progress/Bugs changes.

## Actual preflight and probe
- ReMCP online, Python 3.12.10. Local desktop work area 1920x1080 reported by System.Windows.Forms; 800x600 proposed common benchmark profile, actual UE viewport and DPI/render profile still NOT_RUN.
- First large command-line audit rejected by Windows command length (session25176 exit1; no Python execution). Replaced by private file-based preflight, session26840 exit0. Independently fetched E1 Manifest/B2b GuardFixManifest; actual 40 candidate + 2 approved IMC hashes, 3 original save hashes/sizes, 9 external observationfix harness files, 4 probe dependencies all matched. Exact TCP/UDP loopback17790 free; no UnrealEditor/Cmd, UBT, ShaderCompileWorker, LiveCodingConsole. Run root absent before preparation.
- Actual headless strict preprobe session20252 exit0 (41.169s), native PID28300, actual 2206B synthetic artifact, save/load/payload/delete and strict unused role tree verified, not gameplay. No visible UE or desktop requested.
- Independent read-only rehash and delegated approval materialization session4296 exit0: unmodified stage core.validate_config, core.validate_isolation_proof, b2_bridge.validate_runtime_config, proof_extension, probe_records PASS; 42/42, 3/3, 9/9, 4/4 rechecked; actual original save tree equality, no reparse, empty role SaveGames, exact role standalone:1. Evidence refs in historical original SP-E01 proof exist; template config and approval bytes verified against conductor hashes. Rechecked actual free port and idle UE. Prior proof immutable. E2 delegated approval is based on policy in current main, not a new independent conductor review.
- New run 20261129-GP010E2-SP-E01, mode SP, ephemeral, observable, map /AST_PWGv3/Maps/L_PWGv3_Sandbox, seed1000 GP010A_Control, port17790, bindings A,D,SPACE,W,S,F8,MOUSE_LEFT, exact original candidate and protections. Only first of max12 run IDs allocated; supervisor NOT started/reserved, no live game, no input, no benchmark. No live PASS claimed.

Private root: Saved/ChatGPT/PWGv3/GP-010/20261129-GP010E2-SP-E01/GP-010-E. Tools: sibling run 20261129-GP010E2-tools/initial_preflight.py and approve_sp_e01.py. Private artifacts SHA256:
| File | SHA256 |
|---|---|
| e2-initial-preflight.json | 887ca84d5dcec18eb68678ff643cd7aacf1f9d3a67ff212f31df1090074faf7a |
| preprobes/standalone-1/verified.json | 73876faebefe32c4d8778ef769cd65833c798d49f86bd7d41aa77555588b6a87 |
| preprobes/standalone-1/probe-result-private.json | 049568f5341b48fdb7534f0bb269089e0e1f076ab0edf4c8bf59f26c54273fb5 |
| preprobes/standalone-1/probe-synthetic.sav | 9f6976045cbc8d2ea370f4d262265efb253da5359738ae3f4a04019e95f4bb38 |
| e2-preprobe-evidence-index.json | 6583a6af516c5f847ce2364687b08d16eda990063f58d4a9b213cdb29732cb5d |
| conductor-live-approval.json | 12cb86a3069853d9a3c6001a65e5a8038180ee3f50512b90e0c497029ceecb78 |
| conductor-live-config.json | 70316aadb967297e08e19919411aae7b91d0ca3a5727b22317b09daf2221ed55 |

## Preliminary evidence ledger (not final matrix)
Current native candidate evidence: E1 TestResults.md (build04), B2b FinalDelivery.md and integrated conductor acceptance in GP-010-Progress.md. Prior build F3 96de5b5a5b202a3faa3135ef658abb02e9fdd34e / d9c1018543e6f80067707dc30060a7a7914f68dfb5864012f9781b3387c3aaa2 and C/D evidence distinct, retrieve only for specific missing cases. Conductor independently rehashed 398/398 SP-P02 and MP-P02 evidence; E2 did not repeat this. Preserve all earlier FAILs.
| Test | Interim status | Evidence / remaining |
|---|---|---|
| T01 | PARTIAL | E1 UBT exit0, receipt, standalone RHI, actual AST/GM/gate, no legacy generator; Editor Play remains NOT_RUN pending isolated writer proof. |
| T02 | PARTIAL | E1 real movement, B2b SP-E02 actual D +97.7cm, jump +96.49cm Z; current positive/negative fixture, land and inaccessible passage still to verify. SP-E02 terminal FAIL remains. |
| T03 | VERIFIED_SCOPED / PARTIAL | B2b MP-P02 actual 61s bilateral, host/client movement, distinct identity, reconnect, three exits0, COMPLETE. Controlled foreign focus/abort test pending. |
| T04 | PARTIAL | Current B2b Y0, actual C2/F3 historical lane-switch; current bypass attempts and collision oracle pending. |
| T05 | PARTIAL | Current B2b SP-P02 206B and MP-P02 286B immutable snapshots, restored X/Z and IDs, client denials, no autosave; SP relaunch/import and wrong-format test not proved by B2b; consult D2 targeted. |
| T06 | PARTIAL | Current B2b scenario/seed reset, full-ready epochs, client authority denial, historical F3 reset cycles; current repeat/handler stability proof targeted. |
| T07 | PARTIAL | Actual B2b supervisor real input/capture/clean stop and offline focus loss tests; controlled live loss/abort NOT_RUN. |
| T08 | PARTIAL | E1 actual 10 positive short CSVs incl different SP/MP sizes, no comparable matched matrix; new short handshake then matched 800x600 three x60s and instrument/capture/guard/lifecycle/OS metrics pending. |
| T09 | NOT_RUN | Isolated v2 menu/copied-world smoke pending safe early writer paths; never production saves. |
| T10 | PARTIAL | E1 scoped file rollback/re-enable; runtime full detach/rollback/re-enable pending safe isolation. E2 preflight exact current hashes. |

## Next step
1. Recheck own branch/head, exact private approval/config/role tree/stage hashes, 42/3, port, UE idle before visible run. Do not rerun or consume preprobe root. Harness has hardcoded B2 voice identifier; for E2 use a narrowly scoped label correction on separate stage with regression tests, preserve original stage and all guard checks, or equivalent compliant single E2 notice. No repeated or premature alerts.
2. Launch approved SP-E01 with B2 supervisor only after actual notice and desktop idle. Use actual full readiness, capture, input and expected state; targeted movement/land/collision/lane and full clean ephemeral session. Consider separate focus-loss negative so expected abort not conflated with COMPLETE. No unauthorized diagnostic keys. Retain all errors. If consumed, fresh E2 root/probe/approval within delegation.
3. Next fixed benchmark profile separate run, short native handshake, solve bounded movement segmentation without weakening guard. Record actual intervals/duty cycle, separate timings and N/A. No benchmark or gameplay has been executed by E2 yet.
4. Later targeted relaunch/format/reset, safe PIE/v2/rollback only with proven early isolation. BUG04 and BUG06 remain OPEN. No G/GP-020.

No owned UE processes after probe; desktop free; E2 remains allocated exclusive UE slot for continuation. No physical input pending. Ordinary checkpoint, no conductor decision required.
