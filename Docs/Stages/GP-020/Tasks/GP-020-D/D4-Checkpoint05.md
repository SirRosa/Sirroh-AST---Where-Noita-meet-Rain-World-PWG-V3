# GP-020-D4 checkpoint 05 — neutral command correction cost PASS_SCOPED; SP presentation OPEN

2026-12-01 02:45 local. GP-022 conductor, D4 executor. Main observed 9e5da125cbf50573abc088ec5562d54b64a27ba0. No main/GP-030/shared/engine mutations. Initial branch ff33b0580a9db75d596d05f0a005469483901e5a.

## Actual controlled comparison

Same retained source 9a3f4d4499c86f4ff1464ad59f73de1f862ed7b2, DLL SHA256 6f880b0b7a319668447f86500d593db873fefede8d27e872a95cd28df6a2403e, manifest84 21b4ce51bcaa18d03d020374018c716a2e7fe13173cbb639f164204cec77be4a. Build 20261201-GP020D4-CostBuild01. Runner 17d21a4f14b15b5fb6a98c7c9cb52e12b52a3970, blob 21170e9abaf073cce60e09b237f5b64bbc8b55ad. Both py -3.10 Pillow12.3.0, exact11 source pins, C66/save3/shared6/metadata705 backup, candidate84, host/client preprobes each exit0. Same fixture and key scenario. Test order optimized then control; distinct processes/timing, not deterministic identical input tick scheduling. Cost probe and pre-input reset repair flags on both; client commandline confirms IdleStampReconcile present optimized, absent control. No global input/focus takeover; resource observations only.

| Metric | Control (CostControl01) | Optimized (CostMP01) |
|---|---:|---:|
| Epoch1/2 observed D32 reconcile calls | 150/341 | 147/345 |
| Actual D32 reconcile true | 491 | 0 |
| Sole neutral-stamp eligible | 426 | 492 |
| AP predict rows (all observed) | 7599 | 1144 |
| AP resim rows | 6498 | 65 |
| Exact reseed/rebuild events | 493 | 2 |
| Resets/reactivation coherent observations | 63/63 | 61/61 |
| Client D motion cm | 534.975 | 526.828 |
| Prop10 positive displacement cm | 387.533 | 383.293 |
| Prop11 positive displacement cm | 227.507 | 223.267 |
| Settled <=5cm pairs | 13/13 | 12/12 |
| Contact phase aligned AP last p95 cm | .315307 | 0 |
| Contact phase aligned AP first p95 cm | 5.597901 | 0 |
| Contact phase aligned AP last/first max cm | .701355/7.598694 | 0/0 |
| Contact phase paired frames (epoch/player/native/seed/base_ms) | 146 | 146 |
| Contact phase prediction resim rows | 399 | 0 |
| Contact phase reseeds | 67 | 0 |
| Contact phase align+step measured ms per observation second | 20.3272 | 5.72194 |
| Stationary post-reset align+step ms per observation second | 26.2014 | 5.1766 |

Total whole-run counts depend on duration, normalized phase contact align+step reduction 71.85%, stationary post-reset 80.24%. Timers are measured elapsed execution regions, not OS CPU utilization. No universal perf claims. Control has actual other corrections during contact (hard masks 4/36/164), optimized all measured comparisons eligible; no claim legitimate corrections are globally unnecessary. Optimized epoch1/2 domain step p95 348.9/318.602us; publish p95 20.798/20.202us. Control 373.099/344.802us and publish24.3/21.599us. These include the domain step incl telemetry and separate publish, not complete UE thread or rendering. Cache optimized last sample history61, snapshot919697B, application42184B, native114172B; control last history2 after reseed, not memory optimization. All previous topology, identity, epoch, local resync, pose/velocity, active command and own stamp checks retained; exact neutral remote-only condition. Actual non-neutral remote motion and concurrent interactions still NOT_RUN for this candidate; production default enablement NOT_ACCEPTED. Prior historical FAIL preserved.

Optimized direct authority pair epoch2 body15->10 contact 90 records within motion observation window, impulse max142.79422Ns, min sep -0.110242cm; second box displacement observed, no specific box-box pair proof. Reset diagnostic result restored_native_input uid255492 capture local469 view5584, callback local/view469, offset0 confirmed5578; no D32 denial either role. No new manual visual acceptance.

## Real net driver counters (whole-driver, NOT D32-exclusive bytes)

Matching installed UE source increments NetDriver InTotalBytes/OutTotalBytes with packet bytes incl PacketOverhead. No packet capture; cannot isolate full-domain D32 payload vs other AST/UE traffic. During contact:
- optimized host observation2.475999s in51467B/out130039B (20.79/52.52kB/s); client2.475181s in130047/out51419 (52.54/20.77kB/s).
- control host2.469473s in41247/out121482 (16.70/49.19kB/s); client2.462923s in121938/out41215 (49.51/16.73kB/s).
No claim network reduction; protocol unchanged. D32-exclusive wire budget and multiplayer scaling >2 remain open.

## SP presentation anomaly (both runs) — separate from AP alignment

Actual client log Ensure once in each run, NetworkPredictionService_Interpolate.inl line131: ToFrame == INDEX_NONE || LocalFrame - ToFrame < Frames.Buffer.Capacity(). Exact installed UE source writes received server frame to ring, interpolates from cursor ToFrame-1/ToFrame; fixed interpolation rate1 when behind, only initial buffer and starvation gating (NetworkPredictionWorldManager.cpp lines380-449). Unlike independent interpolation there is no max-buffer catchup in this inspected fixed block. Ring capacity64 observed previously. Evidence of payload/view aliasing: optimized contact final paired state host native view6156 seed world520; client SP view5529 presentation seed469, host origin5636 -> payload native6105, difference from SP view576 (9*64). Client AP native6157 seed521, latest recv AP6152/SP6151, offset5152; global cursor5529. Payload native minus SP view median576 p95 577 in both contact phases. Actual seed-world-frame gap optimized contact median49/p95 52/max55 (rough observed authoritative payload-frame separation, not exact visual latency); control median40/p95 45/max45. Global view gap ~625 frames MUST NOT be interpreted directly as real display latency, because frame identities are inconsistent. Host stationary in these phases, so near-zero SP root error not a moving presentation pass. Source establishes capacity invariant violated, direct writer/startup cause and moving symptom still to verify. No engine/shared patch or global cursor/offset write authorized or attempted. Need focused moving host test, compare receipt/presentation seed and root in domain/native time; then exact approval if engine-level catchup/guard required. Do not mask symptom with invented poses.

Prepared next runner 745bd9edf8c6b76cbd6a9cc071c42f2cf82c9f98 blob 539e96eb28484db8a2f783a96b2a9d974207ccc7, D4-RemoteMotionProbe.py. Exact same candidate, active host D then client A, no active reset repeated, background-only. Dry run exit0 validated generated source 0d919b5632896cf9ed2785bb14a23e7c31a223d6728aed1331c9ed47b4f30aed; run directory not created. Runtime NOT_RUN. Analyzer 91148a7dc748c800f24eb5ab0732cb5f39f6b414 blob 3ec569e9bcce7dc1b1a6b511f7736767d4a9ea0b; add remote labels when analyzing next. Next fresh admission: py -3.10 -B -u D4-RemoteMotionProbe.py --root [GP-020 evidence parent] --reset-probe --execute. Flag name retained for startup pre-input instrumentation only; no active reset in scenario. Need preserve native/remote correction hard-mask and reject behavior; assess SP capacity issue before declaring delivery. Native Pendulum shared approval and P3 remain open.

## Restoration and evidence

Both test supervisors exit0 (257363ms optimized, 253153ms control), MP exit0, automatic restore exit0. Both client/host exit0, production_saves_match true, protected84, failure null. Restoration C66/save3/shared6/source preimages11/metadata705, changed_metadata empty. Live C DLL independently rehashed b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690, no UE/UBT/Python/dotnet processes at 02:44:44; subsequent dry run exited0. UE/BUILD RELEASED; DESKTOP never acquired. Min observed physical625442816B/1096286208B, commit headroom8878510080B/9107812352B, telemetry only; no numerical veto. Local evidence Saved/ChatGPT/PWGv3/GP-020/20261201-GP020D4-CostMP01 and ...CostControl01, corresponding GP-010 same runs/GP-010-B/roles/{client,host}/1/UE.log. SHA256:
| file | optimized | control |
|---|---|---|
| mp.stdout | b713de443d381b6da682fbc374743188d8a046ff14137b9f937d777338b5c54f | 2d352151bd6b344ab50706bc32e4947e580e11be64bb19652fde24365ae73e63 |
| cost-analysis-v3.json | 820e8bf944bbd33f9b0a04ba416c68d02f9b262aaec61996c77145ce75914c80 | 1859498e1e8a67ea2ff85be7d5df91c44e77e7745521e5ebe62c18eb3a5202bf |
| restoration.json | 52986b4733f9cc7e277c349999ec6f6ce5ee3c742ffb31be55fc57aa5e6fe7b4 | same |
| run.py | d0646abf2beb55b451b799c660ca5cfeb62f2f28e1a7292862d72076ba062b35 | 45926dbcdf6d6b733695f77091f1814c41960eb1e828a80a179e32dd2fe4f6e5 |
| client UE.log | 4606cfe9c235be737c665f29c6407a53e5a69031638ad865c930d297709f1ec6 | bdbe58fc857c4d024c4ea1258aec9b3bba200f224a523102014ed0ec5d248c48 |
| host UE.log | 084c8bd7c12bf81296f059a49af655e020b3e3400e4d6e59ff0b8ad4041b90e4 | 14e1e7b0e228dac681b59341ba5dfb7b07ed28eeabdc3077f79ac188ab424842 |
