> Historical AUTO-I assembly instructions below. AUTO-R uses the already compiled P candidate, not another build or patch application. For AUTO-08 focus policy, current pilot/approval/proof schema and stage handoff, follow [AUTO-R Pilot](../R/Pilot.md); the strict historical no-event clauses apply only to strict mode. No local authorization implied.

# GP-020-AUTO-I — exact pilot handoff (not authorization)
Status: source/hosted integration verified; actual Unreal build, preprobe and gameplay NOT_RUN. Do not start anything on user's PC before main conductor allocates the real UE/build slot and independent no-visible-launch review is satisfied. No desktop takeover or fallback.

## 1. Assemble source and build
Use candidate checkout at c118c55fc2a456da11cf51bef04ec2b9d01d249a (or docs-only delivery descendant with identical code); verify the current main/plugin changes from active GP-020 first. A/B patches intentionally remain unapplied in repository. Resolve overlaps with the real local source only with main conductor, do not overwrite unrelated changes or use backup project. The exact ordered patches:
```bash
git checkout --detach c118c55fc2a456da11cf51bef04ec2b9d01d249a
git apply --check Tools/GP-020-AUTO/Native/native-adapter.patch
git apply --check Docs/Stages/GP-020-AUTO/A/B2-Ready-Seam.patch
git apply Tools/GP-020-AUTO/Native/native-adapter.patch
git apply Docs/Stages/GP-020-AUTO/A/B2-Ready-Seam.patch
git diff --check
```
Both patch applications and diff check passed on disposable Windows and Linux CI. Candidate native changes: SandboxGameMode.cpp, AST_PWGv3.Build.cs, new Private/Instrumentation/PWGv3AutoNative.inl and PWGv3AutoProtocol.h. The A seam changes only Tools/GP-010-B/b2_runtime.py. Keep accepted A/B files intact. Reconcile exact local preimages and hashes, stage only actual changed source/new files, use targeted backup on GitHub and local per-file backup in authorized project, no full project copy. Keep Integration/, Runner/ and GP-010-B/D2 tools in pinned checkout, with both patches applied.

Only authorized runtime owner after local slot check:
```powershell
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e='D:\0 Sirro\UE 5.8.1\UE_5.8'
$repo='<verified pinned integration checkout>'
$u="$p\AST_V1_18.uproject"
& "$e\Engine\Build\BatchFiles\Build.bat" AST_V1_18Editor Win64 Development "-Project=$u" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw 'Build failed; no launch' }
(Get-FileHash "$p\Plugins\AST_PWGv3\Binaries\Win64\UnrealEditor-AST_PWGv3.dll" -Algorithm SHA256).Hash.ToLower()
```
No claimed UE compilation; B portable protocol acceptance remains prior evidence. Build manifest must include the actual reviewed source, project and plugin descriptors, receipt(s), actual module DLLs, map/pawn/GI/IMCs and all relevant assets/config; the template minimum does not replace complete manifest review. Exact engine executable/Cmd/Build.version hashes. No guessed paths/hashes. Hash actual post-patch runner sources:
```powershell
Set-Location "$repo\Tools\GP-020-AUTO\Integration"
python -c "from native_session import runner_hashes; import json; print(json.dumps(runner_hashes(),indent=2))"
```
Python 3.12+ 64-bit, Pillow 11.3.0 tested in hosted CI; verify actual local dependency before launch, do not install during test. Pin build.commit to integration source ref and use actual post-patch source hashes; if current target diverges, record the new reviewed source commit and hashes, not stale A/B refs.

## 2. Two-stage review (no circular proof)
Separate preprobe and game approval files. The preprobe does not need gameplay to have run. It needs independent actual candidate source/engine/commandlet safe-launch review BEFORE its first instruction, plus allocated slot, resource limits, protected baseline and exact hashed probe script. This is a review of capability/preconditions, not a claim of prior runtime proof. If safe nonvisible start cannot be established, leave preprobe BLOCKED; do not launch merely to see whether it steals focus. Original preprobe_d2.py has a Popen-then-Job race; do not execute it. Integration/preprobe.py uses the actual existing probe_d2.py payload script with suspended contained launch. NullRHI is allowed **only** for the separate reviewed commandlet (not for gameplay); it also uses RenderOffScreen, unattended, nosplash. No UI/desktop requests.

Copy PilotConfig.template.json to private run-parent location outside GP-010-B. Replace ALL null/REVIEW placeholders with independently measured/approved values. Cases are a proposed finite MP plan; review actual binding action asset paths, initial positions/clearance, direction/timing before locking plan. SpaceBar remains candidate until verified actual binding. If a case cannot be supported, remove it before review and mark NOT_RUN, do not relax an observed failed oracle. Config is deliberately not runnable as supplied. For preprobe, preprobes={}; for game, populate from actual preprobe result. Fresh run token, port and resource cap chosen by slot owner. No fixed 1200s performance promise.

Private run-parent: $p/Saved/ChatGPT/PWGv3/GP-010/<run>. Create only that fresh parent and private review evidence, not GP-010-B before the preprobe. Prepare a measured protected-baseline.json using actual B2 inventory and metadata (read-only scans; approved operator only). This file must be present in review artifact references:
```powershell
# Paths resolved by authorized owner; output file must be new.
python -c "from native_session import *; import sys; p=clean_path(Path(sys.argv[1])); c=read(Path(sys.argv[2])); b=PassiveFiles(); publish(Path(sys.argv[3]),{'saves':inventory(p,['Saved/SaveGames'],b.shared_digest),'writers':inventory(p,set(KNOWN_WRITERS)|set(c['protected_paths']),b.shared_digest),'metadata':metadata(p)})" "$p" "$preConfig" "$protectedBaseline"
python -c "from native_session import *; import sys; print(canonical_hash(read(Path(sys.argv[1]))))" "$preConfig"
```
The baseline is real bytes/metadata; review its completeness against known writer roots and scope. No production save mutation. JSON metadata inventories can be large; approved baseline reader is separately bounded to 64 MiB. Review artifacts (actual JSON files under run-parent, not GP-010-B):
- early_gate_review: review actual code, build/deployment hashes, role/path/legacy writer suppression before BeginPlay or commandlet startup, DEC-015 UI blob, exact root and no reparse; record actual findings and limitations.
- offscreen_launch_review: review installed engine/native code and exact argv, no UI/splash/foreground risk, no competing plugins/windows. Preprobe stage additionally requires commandlet_reviewed_safe=true, probe_script_sha256 from actual probe_d2.py and commandlet_exe_sha256 from pinned engine manifest.
- slot_and_resource_review: actual main conductor slot authorization, no conflicting build/UE, free disk/port, actual available RAM and chosen hard Job private-commit/process cap, minimum free RAM, max duration. No change to global settings. No user focus request.
- protected_baseline: real {"saves":...,"writers":...,"metadata":...}, not attestation bool.
Each review JSON other than baseline requires status="REVIEWED", stage="preprobe" or "game", run_id, build_id, config_sha256 (canonical JSON hash), meaningful findings (>=40 characters). Approval.template.json requires actual reviewer, exact stage/run/source SHA/DLL SHA/project/engine/config hash, actual slot/no-desktop authorization, and path (relative to run-parent) + SHA256 for each artifact. Status APPROVED only when the independent review is actually complete. Do not script a synthetic approval from template. Hash the exact approval file bytes. Both stages independently bind approved config and runner source hashes, not arbitrary CLI flags. Trusted operator attestation, not a signature against malicious same-user changes.

## 3. Run real preprobes, if independently authorized
From Integration directory (no actual run in delivery):
```powershell
python preprobe.py --config "$preConfig" --project "$p" --engine "$e" --approval "$preApproval" --approval-sha256 "$preApprovalSha" --execute-reviewed-preprobe
```
Runs actual host:1/client:1 fresh commandlets sequentially, real SaveGame save/load/payload/delete, /Temp/ world, candidate DLL, root/Saved/SaveGames, payload hash, before/after protected inventory, commandlet exit0; suspended Job membership before resume, passive owned PID/HWND audit and independent watchdog. Stop on actual visibility, unexpected write, stale proof, resource limit, timeout, nonzero exit, wrong root or occupied slot. Record actual artifacts in run-parent/GP-010-D/preprobes/<role>-1, not production. Both must succeed before verified markers/manifests published. If failure or interruption, preserve raw evidence and use fresh run token; no reuse/cleanup of existing role roots. Actual preprobe proof/audit includes PID, role, run, DLL and result hash. This proof demonstrates isolated commandlet writer behavior, not game readiness. No automatic transfer of user approval.

## 4. Run paired native gameplay only after successful preprobe and fresh game approval
Copy actual preprobes mapping from preprobes/result.json into game config. Keep exact source/DLL/runner hashes/plan and verify the actual protected inventory again. Issue separate stage=game approval referencing actual reviewed artifacts for game launch, with new canonical config hash. The runner rechecks real preprobe artifacts (including visibility-audit identity), actual protected baseline, actual engine/build/runner hashes and no other UE slot; only then creates B role proof and immutable launch/attempt evidence. Role roots already contain only reviewed preprobed Saved. Game profile native_key/offscreen_rendered/game_viewport/ephemeral only. No F8, persistence, NullRHI or physical fallback.
```powershell
python native_session.py --config "$gameConfig" --project "$p" --engine "$e" --approval "$gameApproval" --approval-sha256 "$gameApprovalSha" --execute-reviewed-pilot
```
Exact argv built from GP-010 core + B profile: host listen /AST_PWGv3/Maps/L_PWGv3_Sandbox?listen; client 127.0.0.1:port, -game -UserDir -DisablePlugins=LudusAI -SCCProvider=None -windowed -ResX=1280 -ResY=720 -MULTIHOME=127.0.0.1 -Port -nosplash -PWGv3Harness -PWGv3Sandbox -PWGv3ExpectedSavedDir -PWGv3Run -PWGv3Role -PWGv3Seed -PWGv3Scenario -PWGv3Nonce -PWGv3Commit -PWGv3Build -PWGv3Evidence -RenderOffScreen -d3d12 -unattended -nosound -abslog -PWGv3AutoNative -PWGv3D2WriterPilot -PWGv3Fix001Diagnostic -PWGv3F2CollisionProbe. No arbitrary console/exec. Exact actual role args in launch.json. Check actual host UDP loopback before client. Role-local actual log and private writer observation B2 reused. Real scoped state then full-pair state after observed writer report, distinct peers/authority/epochs, actual local Pawn, fresh native state, Slate offscreen and D3D12 1280x720, advancing draw count, at least 6 progressing observations across 12s. No commands until both full ready.

One bounded MP plan. Host representative run/walk/sprint, jump/grounded landing, blocked contact; client representative movement/chord/jump. Actual action path/magnitude and consumed Mover input, displacement, gait and anim gait, effective override and >=3 distinct grounded near-target samples (165/375/585 ±5%). Y<=0.1cm, other-peer settled positional error <=5cm within 1s after release/stop; raw sample times, not a deterministic network claim. Collision proof is actual stopped motion under active key plus observed blocked sweep; not full contact solver verification. Capture before/during/after when rate/lease margin allows, decode PNG, variance, hashes, role camera/state/draw/RHI correlation. Actual visual interpretation/animation quality not automatically certified. Nine negative envelopes, lease expiry, impossible oracle separate raw FAIL. Real ACK not gameplay PASS. Raw failure stops sequence; no false green. Cancel by new stop.flag at GP-010-B root (preprobe: preprobes/stop.flag). Runtime independent watchdog terminates only Job, no process-name kills. On successful plan cancel native holds and verify release/stop for both; B has no graceful process-shutdown command, so contained Job termination is explicit and actual exit codes are retained (not simulated exit 0). Failure uses forced owned termination, native release observation may be unavailable; no claim of clean UE teardown. All private evidence retained, hashed index. Never restore automatically or touch user saves.

## 5. Remaining conditions and stop rules
Actual local native compile not run. Engine/plugin offscreen startup before first window event not runtime-proven; hooks are reactive, cannot guarantee an HWND destroyed before callback delivery or prove zero OS focus transient. Independent source/build/installed configuration review must establish safe prelaunch; otherwise remain BLOCKED. Hosted Windows containment verifies trusted test process, not Unreal/window behavior. Job cap counts descendants and private commit, RAM watchdog independent; no VRAM cap, no actual native frame p95 benchmark. B2 integrity scans are synchronous; if due while held or too slow, abort rather than bypass, and no claim speedup. Runtime actual motion/capture/peer/authority/preprobe, visual readiness, D2 persistence/physical UI all NOT_RUN. Native compile may reveal source/API issues; review material source changes and retest only affected integration. First pilot stop conditions: any visible owned window or focus event, failed containment, resource cap, changed protected file, unknown/incomplete proof, wrong role/pawn/epoch or mapping, stale state, wrong port, actual action mismatch, failed release or unexpected native error. If capture margin unavailable, report NOT_RUN for that visual sample. No silent fallback.

Rollback: omit unapplied patch(s) or restore only backed-up exact candidate files, revert candidate-specific build via normal owner procedure, preserve all logs and test roots. Main unchanged; do not merge. No user world/restart needed to run offline tests; pilot uses isolated fresh sandbox only. No existing save needs loading.
