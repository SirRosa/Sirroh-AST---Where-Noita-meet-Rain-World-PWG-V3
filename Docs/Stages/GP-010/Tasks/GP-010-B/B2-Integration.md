# GP-010-B — staging and B2 usage
B1 is repository-only; do not run the live commands below in B1 or before conductor grants the slot and approves A/C/D/F integration. No local project deployment required for the Python harness. No code/content/config changes in the game project.

## Reproduce offline
From a checkout of the exact delivery commit:
```sh
python Tools/GP-010-B/stage.py --commit <full-delivery-sha>
cd Tools/GP-010-B
python -m py_compile core.py win.py harness.py test_offline.py stage.py
python -m unittest -v test_offline
```
Tests use fake processes/backend, temporary synthetic files and no desktop/UE. Windows ABI test checks ctypes sizes without calling Windows APIs. Python 3.12+ recommended (3.12 Windows, 3.14 Linux CI). Manifest verification reads pinned Git objects, not a possibly CRLF-converted working tree. GitHub Actions link in TestResults.md.

## Stage for B2 only
Clone/check out only the repository (not the game project), verify checkout and delivery manifest. Optional external staging into a new empty directory outside game project/checkout/backup:
```powershell
python Tools/GP-010-B/stage.py --commit <full-delivery-sha> --project 'D:\0 Sirro\Unreal Projects\AST_V1_18' --dest '<new-external-harness-dir>'
```
All listed objects verified before writing any file; output only five own Python files. Do not reuse a partial stage. If Pillow unavailable, install/prepare an isolated Python environment outside the project before obtaining slot (no runtime package install). No automated modifications of the project. Rollback for B1 = do not merge or revert only task-added files after review; no local changes to restore. B2 private evidence must not be deleted on failure.

## Prepare candidate (BLOCKED until actual integration)
A/C/D/F must emit v1 bridge and demonstrate isolation before BeginPlay, real AST possession/bindings, role identity, actual path, no legacy writer; see Contract.md. A currently rejects B roots and uses diagnostic-only controller. Do not change flags to bypass gate. Conductor review exact root, actual native GI selection, build receipt and SHA, private attestation and explicit slot. Example config below deliberately INVALID (placeholder hashes, approval=false, desktop=false) to prevent accidental start. Replace only with reviewed actual values:
```json
{
 "version":1,"run_id":"B2-unique-run","scenario":"fixture","seed":847,
 "map":"/AST_PWGv3/Maps/L_PWGv3_Sandbox","mode":"sp","port":17777,
 "ready_timeout_s":210,"session_timeout_s":1800,"exclusive_desktop":false,
 "project_file":"AST_V1_18.uproject","bindings":["A","D","SPACE"],
 "protected_paths":["Config","AST_V1_18.uproject"],
 "build":{"id":"candidate","commit":"REPLACE_FULL_SHA","engine_version":"5.8.1","changelist":56057345,
 "files":{"AST_V1_18.uproject":"REPLACE_SHA256","Binaries/Win64/AST_V1_18Editor.target":"REPLACE_SHA256",
 "Binaries/Win64/UnrealEditor-AST_V1_18.dll":"REPLACE_SHA256"}},
 "isolation_approval":{"approved":false,"commit":"REPLACE_FULL_SHA","run_id":"B2-unique-run",
 "map":"/AST_PWGv3/Maps/L_PWGv3_Sandbox","evidence":"Saved/ChatGPT/PWGv3/GP-010/<approved-private-proof>.json","sha256":"REPLACE_SHA256"}
}
```
Add actual plugin/module hashes and relevant assets; ensure manifest includes all changed files. Build ID and seed/scenario must be effective values observed by bridge. A/C/D evidence refs and approval content format in Contract.md. No proof file in B1. Actual bindings must be audited (E2 configured bindings were not all verified).

## Run (only after B2 authorization)
In new external stage directory, interactive Windows user session with exclusive desktop, run supervisor:
```powershell
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e='D:\0 Sirro\UE 5.8.1\UE_5.8'
python harness.py start '<private-reviewed-config.json>' --project $p --engine $e
```
Use ReMCP start_process only after slot; save returned session ID and supervisor PID. Separate submit command using same stage and project/run:
```powershell
python harness.py submit --project $p --run <run> --id move-01 '<private-command.json>'
python harness.py stop --project $p --run <run>
python harness.py analyze-csv '<private-native.csv>' --phase gameplay
```
Do not send commands while status BUSY; wait for fresh READY. Stop flag during BUSY aborts current test and preserves FAIL/cleanup evidence; stop while idle completes supervisor. No arbitrary attach, PID killing, window spoofing or console bypass. If ReMCP disconnects, reconnect, inspect actual heartbeat/procs and processed commands; if stale do not adopt/relaunch blindly. Confirm original slot released after exit, all own sessions ended, key-up and integrity result; never close another actor's process. User must not interact with game or other apps while active.

## B2 minimum execution sequence
1. Gate + fresh roots and real pre-BeginPlay probe, negative wrong root/role/build, known writer monitoring; launch SP and verify log/state/PID/HWND, no menu, real AST. Verify live input to actual target, before/during/after movement and jump/capsule, a negative condition, mouse click (panel), attempt focus loss in controlled test window with no user app targeted, timeout/crash and cleanup. Check actual native input bindings. No synthetic verdict promoted.
2. Launch independent loopback host/client, verify role/possession, input both sequentially in owned foreground, no user input, observe both peer/server, 60s steady-state; reconnect new attempt (D supplies isolated authorized persistence/identity), verify lifecycle. Record per-peer counters or N/A reason.
3. Execute actual UI save/reload/reset and 3 matched 60s idle/move SP/MP (driver roles separately), cold/warm launch/reset repeats, equivalent baseline/telemetry/capture. Archive actual capture settings, warmup, logs, raw series, lifecycle, evidence index, errors, before/after saves/writers/metadata. Actual durations and threshold decisions belong to E/G. No v2 smoke without its authorized isolated procedure; no shared code changes. T07/T08/T10 and runtime PASS only after evidence.

Known limits to verify in B2: Windows global SendInput is not atomic with focus check; owned emergency up may occur after focus change, no new downs; exclusive desktop needed. Foreground may refuse role switch; stop instead of forcing it. Job assignment occurs just after Popen and can fail in a nested Job; abort/cleanup via owned original handle, verify descendants on live test. Native capture occlusion and DPI/keyboard mapping must be checked. Polling hashes can add overhead/delay hold cancellation (record measured cost; compare matched captures). State/metrics bridge currently unimplemented and native GameInstance decision unresolved. B1 does not claim zero writes outside scoped inventory or real gameplay.
