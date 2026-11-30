# GP-020-A — Checkpoint 03 (2026-11-30 04:36 CET)
WIP/PARTIAL; no decision needed, no conductor delivery, no merge. Local UE slot remains assigned A. Desktop released; no active UE/build/benchmark processes. Cycle ~16 min, safe checkpoint per AGENTS §19. Resume without redoing completed S tests.

## Actual implementation and builds
- K01 actual flat MP smoke 10/10 scoped (see K-RuntimeSmoke.md / 47c285b030466a031610456044f06ddccceab0e0). Inspected its sprint screenshot during this cycle (original AST running posture, cyan contour; legacy mesh visually mismatched and diagnostic only).
- Added optional plugin-local pinned MIT Box2D static library boundary (upstream 8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3, B delivery 033023d7a5da841554c62039ad84e4616be98f54); private dependency verified SHA and git pin, 8 dependency files; license copied. Recipe Tools/GP-020/A/Box2D-Win64.md. No binaries committed; no shared AST, assets, engine or production config changed. Source uses native Box2D shape-distance/cast/ray and clip functions (not B's full dynamic world bridge, which is independently tested offline); explicit dynamic-world replay/integration limitation. Startup flags -PWGv3Physics2DK / -PWGv3Physics2DS mutually exclusive and fail closed on missing dependency/ambiguous selection; same native AST seam/fixture. 
- Native UBT build03 failed due undeclared Deny (C3861); fixed forward declaration; build04 exit0. Source build commit 6f4b30fd2c665b0ea1bacdbd7270ff9e532549a7. DLL SHA256 f30ee41dfaf48b2fae2fe8a54996954718399e218d6d92cf29e483c4d8150544. 64-file manifest 9cd7d99701fa2323c4e9cc3cc83f395b561b5cd82c53066a84f4a6cb66086352. 64/64 candidate and 3/3 production saves matched after test. K01 source/DLL preimages in private K01Preimage, original FIX001 NativePreimage unchanged. Full backup untouched.

## S02 MP: PASS_SCOPED 13/13
Run 20261130-GP020A-S02 attempt2 host27920 client26416, GP010A_Control seed848. First attempt closed safely with no input (inherited reset predicate KeyError grounded during transient unpossessed client state); fixed wait to require possessed, complete fixture and grounded fields. Fresh role roots and preprobes, no guard weakening. Interpreter py -3.10 with existing Pillow; private win.py chunked SHA256 compatibility. Same runner archived Tools/GP-020/A/gp020a_dual_smoke.py, commit b18eca543f073b5e3461d9118e832977b4a60644; local runner SHA below. 
| Test | Target | Median / result |
|---|---:|---:|
| Host run | 375 | 369.546 cm/s |
| Host walk | 165 | 163.330 cm/s |
| Host sprint | 585 | 580.637 cm/s |
| Autonomous client run | 375 | 373.465 cm/s |
All 4 gait tests PASS (3 distinct settled samples each, animation/gait/effective speed override match). Physical input only; Y=0. Host jump +122.529 cm, client +123.493 cm, actual grounded landing; W/S both roles dy=0. Host continuous route slope/drop/wall PASS, max Z277.245 (launch/fall along drop), wall center X1019.8999993, capsule radius30, wall X1050, skin.1; max Y0; 4 held-input blocked samples. 50 route samples, native Walking and Falling, max X speed375. Native S telemetry 4 sampled contacts host, 2 sampled wall contact ticks, no adapter denial. Actual slope and wall screenshots inspected (cyan contour matches motion; legacy map meshes obscure/mismatch contour, not intended final rendering or evidence of Chaos contact). 
- Two bidirectional peer convergence tests, fresh paired observations within 250ms skew, within first second of observation after movement settled (not a measured bound since key-up). After client run 11/11 pairs <=5cm, max host error .002384cm, client .007290cm. After host route 12/12 pairs <=5cm, max host .00000644cm, client .00000635cm. No correction count claim; client interpolation warnings 184 (join/reset), host 0, investigate timing and correction instrumentation. 
- S native Resolve sampled p50/p95/p99 us: host 803 samples 7.901/14.801/21.700; client 192 9.499/16.201/23.298. Native dt p50/95/99 ms host 14/21/24, client16/21/24. Max substeps host4/client2. Mixed idle/loading/motion, not controlled FPS or full frame. K01 different build/load, not matched final runtime timing. 
- Exact HWND/PID/foreground and actual pixels checked; ReMCP focused host automatically at FOCUS_NEEDED, read-back confirmed, no user intervention. Both UE exit0, no held keys, no ready files, no role saves, no persistence, voice completed release, harness exit0. 
- No complete full-stage T20 claim. Runtime narrow positive/negative, moving support/mutation authority/real traversal query consumer and correction metrics, two controlled FPS profiles and memory still outstanding. S is real native Box2D contacts, not an integrated dynamic rigid-body world.

## Offline matched benchmark (actual 30 profiles, exit0)
Tools/GP-020/A/MatchedBench.cpp 63013cd4d54d138e6bac0b27f6c8ac3bbc98e3b5. MatchedBench-01.csv 3e2b8ff34ee3e280a1047e13fc19d2fe492f401c. Identical capsule30/86 skin.1, 128 warmup +512 measured per round, 3 rounds alternating order, 5 profiles (100/1,1000/1,1000/16,1000/64,10000/64 segments/moving translating support), 15,360 sweeps and 15,360 moves in total, expected hit fraction/normal/id, moving carry, periodic ray/overlap, remove/reinsert and stale handle oracle. No dynamic rigid-body workload; not UE benchmark. Median of each profile's three round p95 move timings (us):
| Segments / moving | K | S |
|---|---:|---:|
| 100/1 | 8.0 | 11.4 |
| 1000/1 | 75.6 | 108.1 |
| 1000/16 | 75.3 | 107.9 |
| 1000/64 | 75.0 | 107.8 |
| 10000/64 | 799.7 | 1085.6 |
Both currently linear scan. K cheaper in these workloads; no final selection, broadphase/precision/local origin and actual dynamic body needs matter. Real timings CSV; no extrapolated production claim.

## Evidence
Private root Saved/ChatGPT/PWGv3/GP-020/20261130-GP020A-01:
S02-runtime-evidence.json SHA256 fea5af8018eff816ed5c8d815ad2f4c6fb6c1ab53d0cb5afbf00fbe305789d52 (all per-file hashes, 64/64 and 3/3, UE processes empty)
build-03.log 37283832e3176a0233455e86dac7907a882edad3c78555e0f1aa59e735ea7b95
build-04.log 0bbcbcbf29fa2601b708c680c829da5c13fe263d6909d7791adc92729b9b4d1b
box2d-dependency-manifest.json 74c0208ee6a25583e8407a93bb853f076a6f96f83bc216f5f32ae8b8ded1db69
matched.csv a00df49960e4f493def642e421a0bdda101e9296609a1d89b12f2bb7a51e7312
S02 root Saved/ChatGPT/PWGv3/GP-010/20261130-GP020A-S02/:
GP-010-F/regression-mp-2/summary.json 7f919fc4a030ccd499a8b56a211d8bcb911d0b5bd6a839317913bbe764eb5e16
GP-010-F/regression-mp-2/events.jsonl b4e6a354b50d2c3dc80961b817810f895ade682d827b742a65b6b08e6c85ac73
GP-010-F/regression-mp-2/S-route-samples.json 7f830a3a053c1355659fc3d6b84da73cdfad8a5f3b8769763950df0a297ef3a3
GP-010-F/regression-mp-2/S-after-client-run.json a67960c1f303acb95b7bca70da45dc3872c75ba059908ac93de432c643c390b7
GP-010-F/regression-mp-2/S-after-host-route.json 1df942e8710145b8d5cd0c8123766269056ee72135e08a5115f7ded6587274dd
GP-010-B/roles/host/2/UE.log 00939b218e947d212c1dea3fb029591e7f5e2325caf597225f749c3fc5094826
GP-010-B/roles/client/2/UE.log 04c2693640239819ae21ca9298fc3e14ed0b1647d0890599ed4c079386fefaa8

## Resume
K02 prepared fresh, preprobe exit0, same DLL/manifest/runner SHA256 as S02, exactly same extended fixture and physical timeline. No active UE. Root Saved/ChatGPT/PWGv3/GP-010/20261130-GP020A-K02/GP-010-F. candidate.json same SHA as S02, gp020a_dual_smoke.py 2fa88b205f83e602854ab668dcac993f8957d7df6488ea7ddcb7089ccab95f07; preprobes/host-1/verified.json 4cea3b9e7a35e99f77dd5c23a24766b54e700739a9141fbc26a15dbae0067344; client-1 5f7eb42b582a36fd60e1c7e9717d2954b677df0173246d02f311b136321f4671. Start immediately, no fresh preprobe rerun:
py -3.10 "<project>/Saved/ChatGPT/PWGv3/GP-010/20261130-GP020A-K02/GP-010-F/gp020a_dual_smoke.py" --project "<project>" --engine "<engine>" --run 20261130-GP020A-K02 --commit 6f4b30fd2c665b0ea1bacdbd7270ff9e532549a7 --dll-sha f30ee41dfaf48b2fae2fe8a54996954718399e218d6d92cf29e483c4d8150544 --mode mp --attempt 1 --backend K
Runner performs voice + idle + full writer gate. Focus via exact ReMCP list_windows/window_focus on FOCUS_NEEDED, read-back then harness verifies Win32 foreground; do not ask user unless actual activation denied. 
Then complete remaining targeted tests rather than repeat full baseline. Need shared moving-platform geometry with genuine server revision + replication and native prediction time mapping, no independent authoritative solver. Do not double-add support world velocity: native smooth walking state semantics need exact analysis. Add actual query bridge / positive negative traversal clearance probe, decoy, narrow passage, authority mutation rejection, corrections/memory/frame time/two FPS. Use same fixture and symmetrically scoped K/S. Keep K and S tested flat/slope results tied to build; targeted retest only where affected. No GP030 or main merge. 
