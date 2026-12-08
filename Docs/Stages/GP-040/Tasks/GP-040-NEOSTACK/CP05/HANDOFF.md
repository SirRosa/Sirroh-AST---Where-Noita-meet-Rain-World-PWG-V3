# CP05 — official NeoStack IK/RIG automation PASS_SCOPED

2026-12-08, owner explicitly authorized Windows test and removal of project-specific ATI profile preflight for this work, with actual security controls and existing profile preserved. Chose independent official Epic Automation runner, not ATI, no wrapper modification, no MCP calls or raw Lua execution. Documentation: https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine (Automation RunTest Test1+Test2;Quit, ReportExportPath). Existing guard restrictions on actual denied operations remain. No prior refused operation replayed.

Fresh census ReMCP 39504 exit0: UE/BUILD/native clients absent, ATI lock absent, port9315 no listener, free 234.4 GiB. Rechecked immediately before launch in runner. Stage NeoStack 4.0.17 2444/2444 files verified against pinned manifest before and after copy; UE BuildId 55116800. New isolated content-only project D:/0 Sirro/Reports/GP-040-NEOSTACK-CP05/VendorTests, copied three pinned control files from ATI-D template (read only, did not use other owner's assets/workspace for execution), no configuration or network policy relaxation. No D:/PWG access/changes, no shared compile, no vendor source edits, no main modifications. Real user profile not removed, renamed, hidden, redirected or manually edited; it remains present after run. No byte-level profile preservation claim because normal vendor startup may update its own user state; no profile contents inspected.

## Actual execution
ReMCP session 16820 exit0, owned UE PID41596 exit0, UE elapsed53.52s, wall runner97.048s. UE initialized and entitlement verified source build. Automation found exactly six requested tests and executed each once. Start 17:59:52 Warsaw, last completion 18:00:05 Warsaw; UE log UTC 16:59:52–17:00:05. Report/export plus matching Test Started/Test Completed and TEST COMPLETE EXIT CODE 0. No skips for those six. 235 TCP samples, no guard failure, no timeout. Test-specific fixture assets cleaned (0 .uasset in new Content), all three config hashes unchanged. No active UE/BUILD after test, no port9315 listener, no ATI lock. Free 234.14 GiB. Session 23864 exit0. Slot released.

| Area | Exact test | Verdict |
|---|---|---|
| RIG | NeoStack.ControlRig.PinBridgeUndo | PASS |
| RIG | NeoStack.ControlRig.NestedRefusalPreservesOuter | PASS |
| IK | NeoStack.IKRetarget.OverrideSetUndo | PASS |
| IK | NeoStack.IKRetarget.OverrideRefusals | PASS |
| IK | NeoStack.IKRetarget.OverrideSetHierarchy | PASS |
| IK | NeoStack.IKRetarget.BatchGate | PASS |

Control Rig fixture and actual graph/undo/transaction/Sequencer paths tested; IK transient retarget override and gate behavior tested. Warning in NestedRefusalPreservesOuter: AssetRegistry marked duplicate test asset as deleted then modified on disk; test succeeded and postrun disk census no test asset files. Do not equate warning with proven vendor defect. BatchGate warning explicitly excludes actual RunBatchRetarget execution, covered by separate Lua binding tests per vendor source. Source search session 36644 found only six named compiled automation cases in scope. No additional separately registered IKRig or full batch execution automation case found. Do not claim actual solver pose, batch output animation, all IKRig goal/solver, skeleton or other mutators tested. These remain NOT_RUN; no confirmed new defect to fix.

## Evidence
Local CP05 directory contains runner, preflight, ue.log, AutomationReport/index.json, run-state.json, summarize_results.py and result-summary.json. Summary extraction session 38756 exit0, six report matches, 6 PASS 0 FAIL 0 NOT_RUN for selected suite; exact full operation acceptance broader than that suite remains incomplete.
SHA256:
- ue.log cc945ed186da949fefe12fe2fc981ac228c109b7dd46667194fa9ca8abf029c9
- AutomationReport/index.json de219b2991bae37924df453d7b0fcca8cb91d7d86d3aad5f48ad8cbf51b5b0fa
- result-summary.json 378a549129aacc31f3e28fb346dd5ce73f996cac066297c44b171a48b576ea3a
- run-state.json b146289e08618333874cf47569386e353161fbe3187e4fdfe9cf096153316334
- preflight.json da99a765ebbc563cccb53b5abe32ba78044010fe600440b5a81c5129dc67954f

STOP: FINAL_SCOPED for requested six built-in vendor tests. All selected actual tests PASS, no new confirmed vendor defect. Separate full IK solve/retarget output acceptance NOT_RUN; require specifically authorized bounded asset test workflow, do not broaden permissions or claim full API coverage. Slot free, no running test/build.
