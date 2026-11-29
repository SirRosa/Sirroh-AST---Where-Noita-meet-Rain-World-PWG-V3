# GP-010-B2a → B2b execution
B2a is repository and CI only. B2b BLOCKED pending E1 candidate, conductor-issued exact proof and exclusive UE/desktop slot. No approval here. Historical F3 actual build 96de5b5a5b202a3faa3135ef658abb02e9fdd34e / DLL d9c1018543e6f80067707dc30060a7a7914f68dfb5864012f9781b3387c3aaa2 is NOT new E1 candidate.

## Verify and stage
Exact delivery ref (from final report) checked out externally, not in the game project:
```powershell
python Tools/GP-010-B/stage.py --commit <delivery-full-SHA>
cd Tools/GP-010-B
python -m unittest discover -v -p 'test_*.py'
```
B2a Manifest.json has 9 objects (8 Python + workflow; unchanged B1 test_offline included); stage.py reads pinned Git objects, verifies SHA256/blob/bytes and optionally stages eight Python files to new directory external to repo/project/backup. On authorized B2b only, pass --project '<original-project>' --dest '<new-external-harness-dir>'. No local deployment B2a. If environment missing Python/Pillow, prepare isolated venv outside project before slot; do not install during live run. Keep B1 historical manifest unchanged. 
Review exact E1 candidate and known production baseline. Read AGENTS §19/CONDUCTORS §8/9 before actual input. No UE/desktop slot before conductor. Follow C/D/F contracts, physical preprobe format (Tools/GP-010-F/F2/preprobe_f2.py / probe_f2.py, reviewed E1 adaptation); no arbitrary paths, new unused B role roots and separate private evidence. Probe native save/load/delete only isolated synthetic slot; existing production never accessed for writing. Do not use prior consumed F3/D2 roots. Conductor creates approval and pins hash; B2 does not create one.

## Config fields (schema, deliberately not a runnable config)
Use B1 config plus profile=ephemeral|persistence, display_profile=observable|benchmark, optional manual_focus_timeout_s (5..90), benchmark_resolution for benchmark. map exact /AST_PWGv3/Maps/L_PWGv3_Sandbox, seed int32, scenario GP010A_Control or GP010F_Climb, build.id actual SHA256 of plugin DLL and build.commit actual source full SHA, engine version 5.8.1/CL56057345, files mapping actual project-relative descriptor/receipt/DLL/source/assets to SHA256; include approved shared UI source. bindings include F8/MOUSE_LEFT plus actual approved gameplay A/D/SPACE etc, no TILDE/ALT/CTRL/TAB/ESC/F4/F9. port approved loopback. ready_timeout_s and session_timeout_s bounded; allow enough for real startup/manual focus/proof. exclusive_desktop true only with approved slot; include production protected_paths and compare baseline independently.
preprobes mapping:
```json
{"host:1":{"directory":"Saved/ChatGPT/PWGv3/GP-010/<run>/<private-pilot>/preprobes/host-1","verified_sha256":"<actual>","result_sha256":"<actual>"},
 "client:1":{"directory":"Saved/ChatGPT/PWGv3/GP-010/<run>/<private-pilot>/preprobes/client-1","verified_sha256":"<actual>","result_sha256":"<actual>"}}
```
Additional client:2 only if approved and actually preprobed. SP uses standalone:1. Evidence path under same run but outside B root; actual preprobe role dir exact. isolation_approval B1 config (approved,commit,map,run_id,evidence,sha256), proof fields extended in Contract.md. No dummy valid config or synthetic approval in delivery. Do not use F3 prior proof as new candidate approval.

## Authorized B2b
Start supervisor in interactive Windows user session only after completed preparation, actionable DESKTOP_REQUEST handled by harness just before visible launch. No simultaneous user input; manual activation when actual rendered requested window visible. Voice completion not proof heard. No global display changes; no bypass. Run:
```powershell
python harness.py start '<reviewed-private-config.json>' --project '<original-project>' --engine '<engine>'
python harness.py submit --project '<original-project>' --run '<run>' --id '<fresh-id>' '<private-command.json>'
python harness.py stop --project '<original-project>' --run '<run>'
```
Separate shell/ReMCP session for submit/stop, only fresh READY and nonce; stale heartbeat do not adopt/relaunch blindly. Status BUSY do not submit; stop flag during BUSY aborts with evidence. Supervisor owns its Popen/Job handles. During long setup no input until actual full-ready except explicitly scoped persistent initial F8/HUD setup. B2b tests actual E1 candidate and native readiness; verify ownership, clean exits, actual writer acceptance logs and protected hashes; no destructive cleanup.

### Actual gameplay command examples (private data; adapt expected movement to actual scene)
```json
{"op":"test","role":"standalone","actions":[{"op":"hold","keys":["A"],"seconds":2.5}],"expected":[{"at":"after","from":"before","path":["state","position_cm","x"],"op":"delta_range","min":-1000,"max":-10}]}
```
Rule units cm. Observe before/during/after; choose direction from actual clearance/peer geometry, do not confuse physical obstruction with lost input. Panel is separate op:
```json
{"op":"panel","role":"host","steps":[{"key":"SeedPlus"},{"key":"Scenario"},{"key":"Reset"}],
 "expected":[{"at":"after","path":["scenario"],"op":"eq","value":"GP010F_Climb"}]}
```
Check actual initial Control and exact expected seed/epoch, geometry and X/Z, persistent IDs and peer state using additional real oracle rules. Example Save steps [{"key":"Save"}]; Load steps [{"key":"Load","load_scene":[1000,"GP010A_Control"]}] plus oracle for actual restored identity/positions/seed/scenario. Client denial steps [{"key":"Save","expected_status":"DENIED: client"}] (use actual expected native status from current build) plus oracle for unchanged actual state; no arbitrary expected IO_ERROR. At most one successful Reset/Load per panel command; close and obtain full-ready before next. No broker Save/Load/Reset. Fixture Climb name not traversal. F3 actual UI screenshot can lag; paired native actual state + timestamps. B2 panel terminal status/lifecycle and physical save immutability verification supplement explicit oracle; no fake PASS from button. If native Load IO_ERROR record immediately; no resubmission as if timeout; preserve raw logs/evidence and report to D2.
Reconnect op {"op":"reconnect_client"} only preapproved next unused client attempt. No live server restart/import here; D2 separately reviewed path. B2b minimum: actual SP, actual split MP both roles, panel open/close, full readiness, reset/load scene/epochs, actual user/manual activation where needed, focus loss and release, own cleanup and logs; check actual motion/peer observations and no Y drift per required oracle. User activation is not gameplay PASS. Negative tests only safe isolated candidate/approved role, never production root.
 
### Benchmark
Separate run with approved fixed benchmark display/profile. Measure actual render settings on candidate before commands; use exact five observed keys; not a request to change settings. Example settings are illustrative only:
```json
{"op":"benchmark","roles":["host","client"],"driver":"host","seconds":60,"condition":"telemetry_capture",
 "settings":{"resolution":"800x600","rhi":"D3D12","vsync":0,"max_fps":0,"quality":3},"keys":["A"]}
```
Use actual scene/direction and identical workload/profiles; record three matched 60s repeats per plan for SP/MP idle/move and condition, E2 owns matrix and may reuse verified B2b data. E native captures may begin/end sequentially per role; record requested action seconds and actual ack window elapsed, don't claim frame-synchronized capture. Baseline includes B1 safety guard and CSV; cost in results, no zero-overhead claim. E native settings count defect at reviewed ref is open pending E1. N/A unavailable metrics. No performance threshold acceptance in B2a. 
Final evidence root Saved/ChatGPT/PWGv3/GP-010/<run>/GP-010-B; raw states/input/crop/ack/CSV/lifecycle/role logs/results/index stay private. Verify final owner exits 0, no stale readiness, no pending input, unchanged protected hashes and build; report actual failures separately. Follow 5/10/15 checkpoint cadence. 
