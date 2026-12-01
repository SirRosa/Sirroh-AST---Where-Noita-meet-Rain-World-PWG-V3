# GP-020-D4 — checkpoint 03 / active reset PASS_SCOPED

2026-12-01 02:25 local. GP-022 conductor; D4 executor. Branch work/gp-020-d. No main/GP-030/shared AST/engine change. Current main observed 0a8134af1f767cb0edc2597061bf8a444342a454, initial D branch 2b2ffbefa86bf1a015f89f453051ef94d8b93841.

## Actual targeted runtime

Run 20261201-GP020D4-BootstrapReset01; source 430f83bcb037c96b8b2eff25913ea9e81fb5173e; retained DLL SHA256 f4731b95eeac59186dde84d47235e71cc062415022428c6912fd963536b2ed73; candidate84 manifest d1883e7f51042d7d58f3d07f3638c9dd1d0f18e74591c0a84a29d5600a66ef20. Runner fa567317ff48d149cc51c76c7ba4b871af60c384, blob 402f2ec4c33865de74261acd5c4562ee5693fd53, verified locally. py -3.10 Pillow12.3.0; both preprobes exit0; host18184/client19660. Supervisor23860 exit0, MP exit0, transaction exit0, runtime 255661ms. No foreground takeover; F9 actual background activation with unchanged foreground. No resource/idle gate; min physical1409593344 B and commit headroom9655164928 B telemetry only.

Initial active domain epoch1 revision15 sequence311, pawns256/body14 and257/body15, props10..13. Active reset returned both ready (host pawn_epoch3, client2, ready_epoch1). Reactivation PASS, 49/49 coherent observations; new epoch2 revision15; final host seq365/client363, matching membership and valid AP seed. Both exits0, no held keys, no remaining readiness markers/role saves, production_saves_match true, protected84, failure null. No manual visual acceptance or moving-contact regression in this stationary reset probe.

## Direct causal evidence

Replacement AP UID255492. Install: pawn_epoch1 ready_epoch0, valid native/cache/pending root (-890,0,115), view6247 vs local499, offset0, confirmed6117.
GP020D4_PREINPUT armed uid=255492 capture_local=499 view=6247.
GP020D4_PREINPUT result=restored_native_input uid=255492 pawn_epoch=2 ready_epoch=1 captured_pawn=1 captured_ready=0 capture_local=499 local=499 view=499 offset=0 confirmed=6231.
First GenerateMove and tick_enter frame500: root/updated/start/native/cache all (-890,0,115), velocity zero. At frame501 actual start/root z114.749; frame502 z86.100. No legacy bootstrap hold, resolve_fail, deny, or zero simulation start warning in either log. This is actual pre-input receipt repair, not forced pose or synthetic D32 state. Exact historical reset FAIL remains documented. Candidate flag -PWGv3D4NPPreInputBootstrap required; no production/default enablement, universal reset/role-order claim, repeated-reset stress or engine fix. Prior disconnect/latejoin PASS_SCOPED on earlier candidate remains separately pinned.

## Prediction workload: still open

Read-only log aggregation on this stationary run, AP role2 only, nearest-rank p95 of resolve_us, no repeated test: epoch1 3196 commit rows /2778 resim /162 cold, p95 280.399us, sum432553.853us; epoch2 3337 rows /2994 resim /186 cold, p95 259.399us, sum429061.744us. Last observed cache sample epoch2 frame370 native6660: cumulative steps6527/rebuilds348/restores0, history5, snapshot73281B/application3656B/native111804B. These are sparse cache counter observations and per-resolve timings, not whole-domain CPU or wire bytes; do not infer production latency or SLA. High resimulation/rebuild count persists. Initial attempted read-only Python aggregation failed PowerShell here-string syntax; corrected with PowerShell aggregation, exit0. No runtime effects.

Next: investigate correction alignment/rebuild causes using actual cache and NP mappings; retain exact epoch/revision/history/identity guards. One targeted grouped changed-risk MP test to exercise post-reset native movement/contact and candidate-specific lifecycle as justified, capture whole-domain CPU/wire and separate presentation age vs aligned pose. No repeat accepted unchanged cases without reason. Native Pendulum shared approval and P3 remain open.

## Restoration / evidence

Supervisor automatic restore exit0; independent receipt read C66/save3/shared6/source preimages11/metadata705, changed_metadata empty. Live DLL b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690 rehashed; no UE/UBT/Python/dotnet processes at 02:24:33. UE/BUILD RELEASED; DESKTOP never acquired.
Evidence under Saved/ChatGPT/PWGv3/GP-020/20261201-GP020D4-BootstrapReset01 and GP-010 same run/GP-010-B/roles/{host,client}/1/UE.log. SHA256:
- mp.stdout 8018f4836d64c89d9194d5506fe16909abebf71707a7dd96b7a6e7c3614957bb
- restoration.json 52986b4733f9cc7e277c349999ec6f6ce5ee3c742ffb31be55fc57aa5e6fe7b4
- run.py c30b406d0925cd90db0075b46fbb0ed5c48736b388509bec2a71ee5a01f7fa13
- preprobes.stdout 8837afafeab2d0f4550e10a53717d0c22382414e9370b1e7663e8f18e2fe23f5
- host UE.log d3d9d35bb5e51f8762e1c982f2186cc4da83fe22d76f3d6217e2cf1418f59360
- client UE.log d78ffef4c6956c59ff7bb260d07ffc0797d66f02675a89d90d59446f29fd4d25
