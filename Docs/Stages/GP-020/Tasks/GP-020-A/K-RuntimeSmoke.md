# GP-020-A — K runtime smoke, 2026-11-30
Status: PASS_SCOPED (representative flat-runway AST locomotion in MP); stage WIP/PARTIAL. No merge or conductor escalation.
Build source fc5af4a09c2af43d068e7a044b24da3c40ed7ee5; DLL a16b9b9e12e8b5e9cd8375972a4db38a77a3d01c83fa9350745bae770557a1d5. Run 20261130-GP020A-K01, fixture GP010A_Control seed 848, attempt 2, host 14104/client 24424. Actual AST capsule radius 30 cm, halfheight 86 cm, K skin .1 cm. Host and autonomous client ran real BP original generation and K contact tick; native adapter installed Walking/Falling/Sliding for all actual possessed pawns (including authoritative peer). No native denial, resolve failure or install failure in logs. Original Mover StateManager and BP input observed. No shared AST/engine/v2 edits.
## Results
| Role / input | Target cm/s | Median cm/s | Peak cm/s | Settled samples | DX cm | Y error cm |
|---|---:|---:|---:|---:|---:|---:|
| Host D run | 375 | 368.291 | 374.464 | 3 | 310.329 | 0 |
| Host A walk | 165 | 163.325 | 164.867 | 3 | -113.041 | 0 |
| Host D+Shift sprint | 585 | 575.921 | 584.249 | 3 | 701.194 | 0 |
| Client D run | 375 | 369.379 | 374.602 | 3 | 289.982 | 0 |
All four PASS against ±5% and native gait/animation/override criteria. No forced gait. Physical Space jump and grounded return: host peak +123.213 cm, client +122.872 cm. W/S both roles dy=0. Total harness assertions 10/10 PASS; process exit0. 
- Native K resolve time (every 15th sim frame, mixed idle/motion and loading; not controlled frame-rate or end-to-end frame time): host 617 samples p50/p95/p99 6.698/12.100/15.203 us; client 88 samples 7.499/13.202/14.599 us. Do not compare to B offline step numbers. Host stable final X=-191.388 and client simulated host X=-191.390 at 03:16:12.756; not a synchronized bidirectional correction time series. Client interpolation warnings 192 (join/reset/load phase possible; investigate), host 0. No correction count inferred from absent log strings. Observed ping 697.36 ->295.86 ->30.39 ms during startup/settling; not representative controlled RTT.
- Attempt1 host26088/client21256: native K and both writer proofs successful; before first input harness import error PIL (wrong Python). Clean exit both, no input, 3/3 saves, no score. Retry necessary because previous session closed. py -3.10 has existing Pillow 12.3.0; local-only win.py shared_digest uses equivalent chunked SHA256 (hashlib.file_digest not available on 3.10). Import Pillow at start of private smoke runner before launching. No global installation or weakening gates. Fresh real preprobes host:2/client:2 exit0 (2206 bytes each).
- Attempt2 physical input and visible-frame pixel/foreground guards verified. Eight capture PNGs created; read_image connector returned metadata only, visual inspection NOT_DONE (no claim reviewed image). Harness jump-samples.json overwrites host with client due inherited generic filename; host peak retained in event/summary and native tick logs. Fix filename for next candidate. 
- Both actual processes exited 0, no held keys, no ready files, no role saves or persistence. 55 protected candidate hashes and 3 production save hashes match. Voice before launch and after release completed. No UE process remained at post-check. No unrelated process touched. 
## Remaining
T20-01 partial: flat locomotion/jump/plane proven; real slope, obstruction, moving contact, narrow/corner/fast fixture still NOT_RUN. T20-02 partial plane, actual consumer query/mutation/decoy NOT_RUN. T20-03 partial real MP, authoritative mutation rejection, convergence and correction metrics NOT_RUN. T20-04 provisional native timing only, matched S/rates/memory/geometry stress incomplete. T20-05 scoped PASS. S integration pending. Do not select backend or deliver stage yet.
## Evidence (private)
Root Saved/ChatGPT/PWGv3/GP-010/20261130-GP020A-K01/
GP-010-F/regression-mp-2/:
summary.json SHA256 1F9F9E3F597A3E3EBE64F98B7E4153A3503B9FCDC28D6ACC6D9E5CD69ABE8710
events.jsonl 422E4B023F7151288852D36D13EFC04A3E99B1EC90B9C7D73EED797912934EDD
K-host-run-samples.json 26D4E92710A5C671F144E1633C6A2DE5F6FE55D89439F02E6CD50DA5D576BF38
K-host-walk-samples.json 34488B17CDB86A77F7962092905DE8F23294B9D3F8C917ED6A4BF77B956CBE8B
K-host-sprint-samples.json AE266EB7FE4095B308A71D5EB32F6F3C8236AD2A238AF36071B5F790145579AE
K-client-run-samples.json B9F23B76EFF799373C0AD0FDF3DA1EB537CD19CBA7DC1E91F2554A1D7BA9C216
jump-samples.json (client) 9381F6E870B34321F8A91123248099D6192C756C40EA27ACED16DAAF2E1262C5
K-host-sprint-during.png 6F9A2192D9E71539E4EE31E9CE1355468774A865C4B4A910B39E5F6FC9F0840A
K-client-run-during.png 2FEF93FA275348E6206F0AF91FE463CED0E20F490E637C2B32C24EDB4A377D09
GP-010-B/roles/host/2/UE.log 30E7DDB57CD41062E870F18CA64D995A4135C876E3221FEC858E5A3714096C2B
GP-010-B/roles/client/2/UE.log 13C1FE61A2882A4B14DDADB7D25A0228BB6905C2E68F8791B42DE4261D40407E
GP-010-F/win.py FD31C383AD9D0A8AA1805BCFEAD482411FA1634CCCA41087289F81C0B2886FC7
GP-010-F/gp020a_k_smoke.py 70463289F1E248A7A4927B03236367EFD4E56E24CA25D022688C96F55890DC94
Next: link S from pinned Box2D, extend shared fixture and matched oracle while preserving gate/AST. No main merge.
