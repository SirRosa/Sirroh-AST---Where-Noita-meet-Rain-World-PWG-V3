# CP06 — ACTUAL_SOLVE_PASS / RETARGET_OUTPUT_PASS / SHUTDOWN_FAIL_SCOPED

Owner confirmed current UE/BUILD slot, 15 min, A16 offline, K8C concurrent permitted. 2026-12-08. AGENTS main 3f26e3fe46e2002127f138969b405aa8e6800e0f. Prepared source checkpoint 26b8028c673ed05d769722127387bcaeffee894d. Six CP05 vendor tests not repeated. All work on two isolated CP06 projects, no changes to D:/PWG, Mover/GASP, active plugin/ATI, access controls, profile by hand, ports or firewall. No prior refused operation repeated. Normal NeoStack startup may update its own profile; no byte-level claim. No new vendor patch.

## NeoStack actual execution
ReMCP runner12196, UE43076. Verified fixture, plugin manifest and actual server/entitlement, owned PID/path/listener, TCP guards. Three fixed documented scripts succeeded in fresh Lua calls (01_fixture, 02_retarget, 03_readback). Native RunBatchRetarget returned count=1 saved=true, AS_Walk_Tgt, 68 bone tracks, 56 sampled keys, 55 frames, 30 fps, duration1.8333333730697632 sec, distinct SK_Src/SK_Tgt, shared tutorial skeleton. Limb solver index0, ProbeHand connected to hand_l. Seven expected packages actually saved, matching LogSavePackage entries. 378 TCP samples, no guard failure, config unchanged. Runner attempted CloseMainWindow, editor did not exit within 45 s, runner terminated owned UE; UE exit1, runner exit1, elapsed63.12s. Shutdown is FAIL_SCOPED; cause of window-close failure not isolated to NeoStack. No replay. Original clean-exit stage gate NOT used or changed.

Independent cold-read recovery: new recover_saved_for_oracle.py (not acceptance of producer exit). ReMCP15872 confirmed all seven save log entries, no UE/BUILD, owned UE absent. ReMCP38560 exit0 verified exact assets vs preserved receipt, successful batch result, no operation/guard error, copied exactly seven .uasset to native project with hashes checked. Source exit1 remains in cold-read-recovery.json. Native oracle later loaded actual persisted data; no claim of clean shutdown. Source output AS_Walk_Tgt SHA256 3faa9ee5af69e7c23e0cdf26c9f0bd3e856b4cda0fd9bf6ddc923f0dfb9036dc.

## Build and independent real solve/animation tests
Native-only module, no NeoStack loaded there. ReMCP17428 exit0, Build.bat PID11420 exit0, elapsed85.12s, seven actions succeeded. Build log SHA256 111fe5712041bf99b0119ce76f2aa822f6e931ad05f0dbc0fa27220264549b67. UBT default local UBA executor logged listener 0.0.0.0:1345 (ordinary build behavior; no network settings changed; no claim of all-process network isolation).
ReMCP42240 exit0, oracle UE PID44992 exit0, elapsed26.42s, 75 TCP samples, no error, source/configured asset pins verified by runner. Automation report: exactly two tests, 2 Success, 0 failures, 0 warnings, 0 notRun. UTC log 17:19:12, Warsaw 18:19:12.

| Test | Result | Numeric readback |
|---|---|---|
| CP06.IK.ActualSolve | PASS | reach55.379365cm, tolerance1.938278cm, alpha0 baseline error0.000000cm, A error0.000000cm, B error0.000000cm, separation16.613809cm, motion16.145638cm, finite poses/segment lengths PASS |
| CP06.IK.RetargetOutput | PASS | source/output1.833333sec, 56 keys, 68 tracks, 22 moving tracks, max translation8.223518cm, max rotation1.264462rad, target skeleton/duration PASS |

Native solve uses UE FIKRigProcessor on NeoStack-authored persisted rig, not a purported NeoStack solve RPC. Retarget uses actual NeoStack RunBatchRetarget, then native cold-load checks real varying bone track transforms. PASS_SCOPED to this two-mesh same-skeleton fixture and limb solver; cross-skeleton/proportions, FBIK, all other solver types and visual rendering NOT_RUN. No confirmed new IK/RIG vendor defect; no repair warranted.

Evidence local D:/0 Sirro/Reports/GP-040-NEOSTACK-CP06:
neo-run-state.json; 01_fixture.lua.readback.json, 02_retarget.lua.readback.json, 03_readback.lua.readback.json; raw result JSONs; neo-ue.log; cold-read-recovery.json; oracle-build.json/log; oracle-run.json; oracle-ue.log; OracleReport/index.json.
Pinned hashes: neo-run-state.json 07b2773257e0dce0e05ab12a7c616f092ae92d7d691bd40420ca27935a7dd738; neo-ue.log a2d341e817c60862613e2a0311d1cb67ac2e24003bb002e97de8e673102c2261; oracle-ue.log dc3fd458cfddb6668d11655cb76baf54f627e2f2b4eec09c93672f1c0c5bc386; OracleReport/index.json c77a89fe59f390f67b5a32ff48241e0d123ef087214da28171f4d95191abaef0.

Final census ReMCP37296 exit0: UE_BUILD_COUNT=0, ATI_LOCK=False, PORT_9315_LISTENERS=0, PROFILE_PRESENT=True, free230.88GiB. Slot released. STOP FINAL_SCOPED: requested actual solver and retarget output evidence complete; shutdown flaw disclosed separately. No additional testing or compile held.
