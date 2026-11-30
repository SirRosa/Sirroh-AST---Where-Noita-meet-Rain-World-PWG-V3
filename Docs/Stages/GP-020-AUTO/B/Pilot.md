# GP-020-AUTO-B — bounded runtime handoff

Status: source-only delivery; UE compile and pilot NOT_RUN. Local slot belongs to C. No launch, desktop operations, installation or main merge authorized by this document.

## Integration and preflight

Conductor reviews A/B together on a dedicated integration ref. Revalidate against latest target, not blindly against planning baseline c99349cb5d642d6718de5519e2a502340458ffee. Apply only after approval in disposable source checkout; do not overwrite local work.

~~~sh
git apply --check Tools/GP-020-AUTO/Native/native-adapter.patch
git apply Tools/GP-020-AUTO/Native/native-adapter.patch
git diff --check
cd Tools/GP-020-AUTO/Native
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined protocol_test.cpp -o protocol_test
./protocol_test
~~~

Authorized runtime owner only, after C slot is released and exact source/project paths are verified:

~~~powershell
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e='D:\0 Sirro\UE 5.8.1\UE_5.8'
$u="$p\AST_V1_18.uproject"
& "$e\Engine\Build\BatchFiles\Build.bat" AST_V1_18Editor Win64 Development "-Project=$u" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw 'Build failed; no launch' }
$dllSha=(Get-FileHash "$p\Plugins\AST_PWGv3\Binaries\Win64\UnrealEditor-AST_PWGv3.dll" -Algorithm SHA256).Hash.ToLower()
~~~

Check protected file inventory, fresh isolated role roots and DACL, no reparse paths, free loopback port, resource limits and process ownership. Use A's contained launch/watchdog; no global process termination. Preserve real D2 writer preprobes, deny and normal paired readiness; a self-attested proof boolean is not a substitute. Existing D2 preprobe CLI (review containment first, since original Popen/job-add sequence has a race; no direct execution until reviewed):

~~~powershell
$env:PYTHONPATH="$repo\Tools\GP-010-B"
python "$repo\Tools\GP-010-D\D2\preprobe_d2.py" --project "$p" --engine "$e" --run "$run" --dll-sha "$dllSha" --roles host:1,client:1
~~~

Stage its required probe_d2.py and actual protected-before-integration-private.json in GP-010-D evidence per existing harness. Keep original writer_d2.py out of this pilot: visible/persistent path is not a safe fallback. Record actual preprobe output and protected hashes; precondition failure blocks launch.

A's runner must construct argv without shell interpolation; exact role template below, each placeholder resolved to real validated value. Host URL /AST_PWGv3/Maps/L_PWGv3_Sandbox?listen; client URL 127.0.0.1:<port>. Role root Saved/ChatGPT/PWGv3/GP-010/<run>/GP-010-B/roles/<role>/1; bridge and auto-control sibling to Saved. Separate immutable proof.json for each role per WireContract.md.

~~~text
UnrealEditor.exe <uproject> <role-url> -game -UserDir=<roleRoot>
-DisablePlugins=LudusAI -SCCProvider=None -windowed -ResX=1280 -ResY=720
-RenderOffScreen -d3d12 -unattended -nosound -nosplash
-MULTIHOME=127.0.0.1 -Port=<port> -abslog=<roleRoot>/UE.log
-PWGv3Harness -PWGv3Sandbox -PWGv3AutoNative -PWGv3D2WriterPilot
-PWGv3Fix001Diagnostic -PWGv3F2CollisionProbe
-PWGv3ExpectedSavedDir=<roleRoot>/Saved -PWGv3Evidence=<roleRoot>/bridge
-PWGv3Run=<run> -PWGv3Role=<role> -PWGv3Seed=1000
-PWGv3Scenario=GP010A_Control -PWGv3Nonce=<32 lowercase hex>
-PWGv3Commit=<40 lowercase hex> -PWGv3Build=<DLL SHA256>
~~~

Control scenario string checked in PWGv3FixtureCore.h. No PWGv3Persistence, PWGv3D2Pilot, PWGv3DiagnosticA, NullRHI, fullscreen or physical backend. Fixture initialization remains D2Runtime::Tick, not F8. Check all actual flag semantics with A before launch; this is proposed argv, not runtime-proven.

## One paired host/client session, only if safe

1. G1 launch: observe owned PID window visibility and foreground events from before spawn through exit. Do not activate, hide, minimize or interact with windows. Any visible owned window, focus change attributable to test, unexpected PID, resource excess, unsafe preprobe or failed containment -> stop owned processes, BLOCKED, no fallback. Require fresh progressing paired state (at least six samples over 12 s), correct run/role/attempt/PID/nonce, pawn and ready/writer epochs, actual local possession, both IMCs, pawn binding, real writer proof, fixture ready, Slate offscreen, D3D12.
2. G2 gameplay: host representative A/D movement, walk/run/sprint (LeftControl/LeftShift), jump candidate SpaceBar and grounded landing, blocked contact; release and stop. Verify actual action binding and action magnitude, Mover input/velocity, displacement, gait and animation, plane constraint. Historical FIX-001 speeds 165/375/585 cm/s, target +/-5% on at least 3 settled samples per gait; use actual configuration, not forced results. Check jump key mapping before interpreting jump. Do not substitute direct setters or input injection at later layers.
3. G3 MP: both roles drive only their local pawn; verify autonomous client and server authority, peer identity, server observed motion and convergence against current GP-020 contract. Test both directions. ACK is dispatch/routing, never gameplay verdict.
4. G4 capture: before/during/after PNG, verify SHA256, decoded nonblack content, freshness/change, camera, draw frame, state sequence and actual RHI. ReadPixels can stall or capture stale pixels; measure latency. Max 2 fps, 1920x1080, 16 MiB, >=750 ms deadline margin. If held lease does not permit capture, record rejection, no substitute. Watchdog stops owned process on stalled game thread. SceneCapture not implemented, distinct evidence; NullRHI logic-only possible future profile, denied here.
5. G5 negatives: wrong role/nonce/PID/attempt/epoch, replay sequence, expired TTL, forbidden F8 and invalid phase; no new action or movement. Let lease expire without renewal, observe actual released key/action and stopped movement; cancel/teardown; simulate supervisor disappearance via no renewal. Deliberately impossible oracle must report FAIL, raw failure preserved. Do not confuse expected negative rejection with gameplay PASS.
6. G6 isolation: verify real per-role preprobe, no production writes, protected hashes unchanged, ephemeral only. Existing D2 deny/persistence not altered, not covered by this gameplay pilot. F8/pointer panel not migrated.
7. G7 resources/timing: collect actual launch times, game/frame/input/capture latency, CPU/RAM/GPU, owned process counts and focus observations. Compare only equivalent conditions; no claim of performance gain before measurements.
8. G8 regression: non-opt-in behavior remains unchanged in source intent; runtime physical regression NOT_RUN. Verify cleanup: cancel, sample released action/key state, close owned processes only, no stale roles/leases or save changes; preserve artifacts even after failure.

If first launch cannot be safely authorized, keep runtime BLOCKED. No further broad test matrix requested.
