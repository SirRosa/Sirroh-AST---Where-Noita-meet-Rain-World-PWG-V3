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


## Checkpoint 02 — 2026-11-29, actual SP-E02 gameplay

Status **PARTIAL / VERIFIED_SCOPED**. Two of 12 supervisor run IDs consumed. Native build unchanged. Main and all 42 candidate/protected IMC files and 3 production saves rechecked; no native/shared/config changes. Branch head before this update 50e1c32610bd10ecc70bb7ac2b2fc0e2a37c63f9, voice-only patch (two literals in B2 runtime; separate E2 stage, no guard change). Stage manifest SHA256 ec0efbd66a14f550b0382399d0131f04562f49d247b3adf3f1e7a6d7e3814d5e; modified b2_runtime.py SHA256 ac7643a7fc7fcefd1d0c84c28fb64bcfafbbf8e4f5c6bdd4baffe49c09fa608c (48079 bytes); 70/70 offline tests, exit 0, log SHA256 6fbb4c1a9e52cc3e47f1a059a13e7fcfc176a9d97acbbbccf0ac1b1cc3c0295f. Keep original B2 stage untouched. E2 voice label is task-specific; do not merge that hardcoded label as a general B2 behavior without reviewing scope.

### Actual attempts (never reuse)
- SP-E01: terminal FAIL before game launch: Python system interpreter lacked PIL. Supervisor PID 3104; no UE child, no gameplay, integrity NOT_RUN (not PASS). 10/10 index entries verified; index SHA256 135976e6161402c72b83aae00b32a66b0172497196e3f2e13e79c8c4db437aaa; result SHA256 f273d507dd056d6b31974bb088814d44895102bc57f5a7379b569f311130d8bc.
- Fresh SP-E02 port17791: venv Python 3.12.10 x64 + Pillow13.0.0. Actual preprobe PID26792 exit0, synthetic 2206B sha256 be0a844eaa0df5f623aeb3a4d7d30aed0271441d59c44869b21bd3e6d1d9779a, verified/result SHA256 75f33eb5e156df1928c45568c37c00e035363f86e055aade233b56a310ac5a0b / 8fb7841df6f3f59a120a60e31b50fc29c2bb00e8a7c6f6c49d371dc33f7c08ae. Initial preflight SHA256 20108b9a32688f3c497097de1e0a160cfcb94e782c97e9665df3ad3731f800fa; probe index SHA256 6776d08cd53adcf1372e27498fccae15ef92e2c614b61d06085874e5f816a8a2. Delegated actual approval SHA256 a331bb2dd0d1d585409b27f1bb5a4c3cd3c5ff0d5724165866e04e1c4e5d1edb and config f42296eb7294d853cb528715ae9bc48226ac7e2731b401eaf032b76f4c866f6d; unchanged validators PASS, no fabricated approval. Config observable ephemeral SP, seed1000, Control. Guard preflight PASS.
- Initial SP-E02 external driver failed exact identity check because Windows venv launcher PID22916 spawned actual Python supervisor PID14692 (not equal). WMI verified parent/child, exact command/run, reservation and status. Recovery driver used read-only owned process handle and official B2 submit; no gate bypass, no arbitrary PID adoption, no second UE launch. Initial driver terminal record erroneously lacked final supervisor result (ended before supervisor); preserve original, use recovery outcome + actual B2 final result. Both external drivers exited1. Next driver must distinguish venv wrapper and actual worker PID before any submit; verify actual child relation and command, or launch real interpreter with verified Pillow environment. Preflight import PIL before reservation.
- Actual UE PID16804 / HWND29951086, 1920x1057 client rect [0,23,1920,1057], DPI96, rendered and foreground verified; actionable E2 notice and idle3516ms. Runtime actual AST pawn, writer accepted at epoch0, full-ready. Scoped real inputs and captures:
  - D 0.45s requested, delta X +96.4627816cm, native key_d true, Y0 PASS.
  - A 0.45s requested, delta X -93.0171235cm, native key_a true, Y0 PASS.
  - SPACE 0.45s requested, Z during +105.3649435cm, grounded true after, Z delta after 0.000000675cm, Y0 PASS.
  - W and S separately physical holds, during and after Y0, plane_enabled true, both PASS. Wall bypass while pressing movement+lane not yet executed.
  - Physical panel Save/Load DISABLED, persistence_enabled false, panel closed, seed1000 and epoch0 unchanged PASS.
  - Reset **FAIL** (missing actual successful lifecycle pair: reset). Actual observed seed1001 GP010F_Climb, fixture_ready=true, epoch1, panel close returned gameplay epoch1, writer reaccepted pawn_epoch3 ready_epoch1. Native lifecycle file contains ONLY load_begin/load_end DISABLED (0.943098ms), no reset_request/input_ready pair. No reset time or complete reset PASS claim. This is a new actual evidence gap; determine scope/cause with read-only code review, no new native build under current authorization and no weakening harness acceptance. Preserve failure, do not repeat broad matrix. Target wall and focus using fresh run/Control map or authorized safe path, independent of lifecycle failure. Wall and foreign-focus controlled tests NOT_RUN.
- UE exited 0 (3125ms cleanup), supervisor exit1 and terminal FAIL, no owned_remaining or cleanup_errors, integrity PASS. Input trace independently replayed: 14 downs, 14 ups, emergency0, no foreign downs; no held keys in trace. This is normal-input evidence, not controlled focus-loss PASS. Desktop released; both driver sessions exited. No remaining UE/build processes after audit. All 42/42 candidate, 3/3 saves, 9/9 separate stage files verified post-run.
- Actual guard costs (not gameplay benchmark): writers_metadata n=8 min9957.243ms max12607.097ms mean11249.031ms; saves n=164 min9.054ms max15.472ms mean11.226ms. Guard timing supports bounded segment design, never hold across audit. Benchmark CSV not yet run.

### Private immutable evidence
Base Saved/ChatGPT/PWGv3/GP-010/20261129-GP010E2-SP-E02/GP-010-B:
- index.json 124/124 verified, SHA256 4886abba395d907536997d0d065642780b03005ca3520b1651638dd1551be562
- result.json SHA256 d2fc7dacdd9092d32d9c16c9318f0cb55f48f67af8adbf947161bb37c924d828
- events.jsonl SHA256 9a51f3c3a10e578316e502fb9be3bfaadf059ca3fae93124f49989c8827d5ca7
- before-private.json / after-private.json identical SHA256 f8de58ae72e6bf7b590e33c3c56020eb201c01ceec9c7c2bd65a647f6b81aacf
- roles/standalone/1/bridge/lifecycle.jsonl SHA256 bb14175dd0265e1d9f1cd52200f7a85fdbbaa76cc0209575479c881b7b7aee0d
- tests/E2E01-* actual per-command input/state/capture/result. E2E01 prefix is driver test label within **SP-E02**; not E01 run. No image inspection claim beyond harness captured rendered evidence.
Sibling GP-010-E/e2-driver-outcome.json SHA256 1d4afaf8b5b73598d9017a5e6725bd6e90e8a93effa8bea05f0d0be0bb909d0a; recovery outcome SHA256 fe5f028c22bef9414906238391a863b8bbc789b895e2f274a7834796157f30ae.
Private tools root 20261129-GP010E2-tools: e2-closed-audit-02.json SHA256 a6188026043caf632f7c5da0f6a3a81d6fad0261fe94bf05534bd23c8c1e32f2, exit0 audit; stage_e2.py 82a084ea49018d74da3be4ca515ce75618084128a05ea07fc0f6d071266f66b4; drive_sp_e01.py 545d4d42634031cd379171f9591372464bc5abd4fb891836250a97e3d197bebb; prepare_sp_e02.py 37893c5c7f349ddb3067c85edf276c7af1c5991e8d77aae545335eada188fa4a; drive_sp_e02.py 89b7ef23e5b9979d3d99bb11d75e1f22f1853fa5c701eea8bb76c52cc2e8a0b2; recover_sp_e02.py 757a7eab69caf080d2168633ccb40c3be51167e945512a6cd551202c5197e838; audit_sp_e02.py d1dfef4c6112138ea11088d83a7fc8da2e4414742ca93cc750fa69ebad480fba.

### Matrix update and next
T02 actual A/D and jump-land PASS scoped; wall/inaccessible passage remains. T04 W/S during/after Y0 scoped PASS, wall bypass remains. T05 ephemeral Save/Load disabled PASS scoped, other historical persistence evidence remains as above. T06 actual reset fixture/epoch/writer observed but lifecycle missing -> FAIL for this attempt; T07 real input/capture/normal release verified scoped, controlled loss NOT_RUN. T08 guard costs measured, native benchmark handshake NOT_RUN. Other rows as checkpoint01; do not claim T01-T10 closure.
Next independent task: fresh fixed 800x600 ephemeral SP benchmark run, port17792 if free, exact fresh strict preprobe and delegated proof/config with display_profile=benchmark and benchmark_resolution=[800,600] bound in both. Import Pillow and verify real supervisor PID before submit; short native CSV handshake, actual phase/window/frame-count/hash/closed ack, no mixed profile. Then implement/test bounded segment workload without changing protections, measurement <=100s, report actual guard overhead and duty cycle; MP matched profile. Revisit wall/focus and clean ephemeral termination using fresh exact root, preserve SP-E02 FAIL. Read-only review of reset lifecycle gap, no native modifications without conductor review. No G/GP-020. UE idle; desktop free; E2 slot reserved.
