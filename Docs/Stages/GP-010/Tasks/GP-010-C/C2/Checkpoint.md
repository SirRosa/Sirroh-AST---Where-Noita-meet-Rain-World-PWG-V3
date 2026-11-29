# GP-010-C2 — checkpoint 01
Status: PARTIAL / NOT APPROVED. Run 20261129-GP010C2-01. Branch work/gp-010-c2. Base includes the new work/notification protocol (3aa308d). C1 preserved; D1 ownership and public D/F interfaces respected.

## Completed
- Fresh local preflight: UE 5.8.1 CL56057345, 2272 protected paths, zero differences from C1, 3/3 production saves matched. Local source blobs verified before modification.
- Gate fix avoids initial local SpawnPlayActor fatal: denied world has only inert local controller, no session/pawn/start/bridge; remote login rejected; graceful engine exit requested (42). Engine untouched. UE editor -game returns 0 despite exit request 42; verify explicit denial, native request, clean shutdown and absence of activation, not exit alone.
- First build failed C4458 (OldPawn shadows inherited member); corrected in e9258ad. Actual UBT success, 12.09s, DLL hash in Manifest.json.
- Seven negative cases now each have clean-denial evidence on this build. First missing-opt-in attempt timed out at startup/shutdown boundary (forced exit 1), preserved as FAIL_TIMEOUT; retry PID13712 completed naturally. Original runner incorrectly expected process exit 42 and returned 1 for the other six despite native request and clean shutdown. Direct UE logs verified all six. Corrected retry runner used for missing-opt-in. Positive gate still NOT_RUN.
- Python 3.12.10 x64 + Pillow 13.0.0 verified in dedicated user-local venv outside UE project. No global installation.
- Bridge and lifecycle code candidate built; no runtime claim yet. Added opt-in standalone F9 native unpossess/destroy/restart probe (not a normal gameplay death test). Atomic publishing retained, readiness invalidation and pawn epoch instrumentation added. D/F not simulated.
- Historical UI blob metadata corrected in new manifest only; historical C1 evidence untouched; shared UI not modified.
- C2 runner scripts committed and syntax checked; live runner not run. No physical input yet. No unsafe PIE.

## Evidence and continuation
Private run: Saved/ChatGPT/PWGv3/GP-010/20261129-GP010C2-01/GP-010-C2 and sibling GP-010-B/roles. Initial negative results in negative-runtime/results.json; retry negative-runtime-retry-10/results.json; raw role UE.log files under sibling roles. Build log build-candidate2.log; python-venv.json; before-build-private.json; preflight-vs-c1-private.json; manifest-correction.json. Final full protected rehash and evidence index pending.

Next: fresh preflight, real isolated legacy save probe for standalone:1, then explicit desktop permission per AGENTS §19 before physical SP pilot. Run SP on build e9258ad, test actual move/jump/wall/lane/lifecycle and trace. Then fresh MP role probes host:1/client:1/client:2, same build, guarded real input and reconnect. If focus denied ask user to activate exact owned window; no bypass. Use Tools/GP-010-C/C2/preprobe_c2.py and live_c2.py (WIP). Verify actual state, readiness and cadence; no B2 approval. Final report, manifest and release local UE slot only at completion. No Progress/Bugs&Solutions edits. Full v2 regression belongs to E; no repeat targeted UI regression unless UI modified. No GP-020.
Checkpoint pause: UE slot remains assigned to C2, no active test runner or UE process, desktop free. No autonomous continuation during pause.
