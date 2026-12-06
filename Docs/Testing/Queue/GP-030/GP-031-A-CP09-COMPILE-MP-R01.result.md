# GP-031-A-CP09-COMPILE-MP-R01 — BUILD_PASS / MP128_PASS_SCOPED / MP256_FAIL_NP_INTERPOLATION / SLOT_RELEASED

Tester05; exact candidate 65e403468051bde9a969e5faa5ab6dd488e17ac8. CP08 failure remains historical. Exact CP09 manifest 367cf66e17076ff0451e25a7ed60a02ec924fe686809f20c33d87d4cc768bbc9, plugin DLL 517c7e61d8bfc504924dbb0e939f0f41a2827a9774bc47a92f4111e4661f9858. One actual Win64 Editor combined build 17/17 exit0, 204.56s; Box2D3.2.0 compile/definition/link rsp verified. Source/physical rollback PASS. No code change by Tester, no second build. Build and staging evidence in Active checkpoint 8226f9d957992362bb0c541b11f2f4c458a7e448.

## Actual MP128/10 — PASS_SCOPED
Run 20261206-T05-CP09-SCALED-128-R01. Host38628/client32248, both exit0. Real listen server/remote AutonomousProxy, writer/reset/fixture PASS, prewarm344/344. TX1 13765/13765 at21.766s; alignment frame1419 receipt27 at26.547s, matching digest37659ecba0ae6332c80e09f6ba6c56460f053ea20ff6bcd4f15301a601c22f69. TX2 5350/5350, NP alignment3532 receipt3388 at8.032s, matching digest fd7eb958f6d120194d0ff49b676ee9710dac0dd548dc72a1229ca9ed6a35d811. Bilateral viewport result1 TX1/TX2; actual host and client seam traversal at z115.993cm. F10 removal tick3384, prior key10 rejected/retired, no stale ground, current controls/next revision pass; actual host drop20cm, client retained platform, post-TX2 client movement authority x317.229 seq4159. No runtime native faults. Independent NP6 trace/history and raw PPM pixel review not complete; this does not accept all GP030.

## Actual MP256/5 — FAIL_RUNTIME
Run 20261206-T05-CP09-SCALED-256-R01; same DLL and fixture, no rebuild. Wrapper40236, child42980, host41696/client13404. Both roles ready, F9 executed, TX1 serial1 progressed continuously across three completed parts: 17333 + 16465 + 15875 = 49673 bytes accepted (part0 at40.062s, part1 at80.281s, part2 at120.968s). Native decode_input raw2099220 payload_capacity2099220 at21:20:06.141 UTC; client upload ready fence24.107900ms at21:20:06.311. Host TX1 digest c0c85b1b37a314d99332713838f244f8a116cc8a2b5ee4f0d62e1d14b23406ca. Client had receipt frame28 but no client-content witness, server install ACK, or native cutover NP alignment. Last GP031_SCALED_AWAIT_PROGRESS at elapsed122.153s, held_ticks0; no GP020_DENY. Client NP archive continued through frame7362, geometry1. At21:20:07.304 UTC native handled ensure: ToFrame == INDEX_NONE || LocalFrame - ToFrame < Frames.Buffer.Capacity(), NetworkPredictionService_Interpolate.inl:131. Callstack Mover.dll / NetworkPrediction.dll. 3850 reconcile mismatch logs, 3857 AWAIT_AUTHORITY, 4 Invalid interpolation frames. After ensure native predicted7322/received7362, held7, rollback7519 equal pending7519 offset4369. First failure is native interpolation history bound, not harness wait expiry, not a proven exact source-level cause. No unchanged retry. TX1 admission FAIL; TX2 and bilateral seam/support/post-TX2 NOT_RUN for 256. No style/F5/attached/latejoin. A owns correction of long-transfer native NP interpolation/cutover; preserve bounds, do not suppress ensure or force alignment. New pinned changed-risk candidate only.

## F6 partial comparison (actual logged measurements; not a matched complete benchmark)
| metric | 128 | 256 |
|---|---:|---:|
| Host step median ms (all sampled phases) | 0.0926015 | 0.089001 |
| Host step max ms | 4.117101 | 11.115398 |
| Host step samples | 142 | 247 |
| Host pump median ms | 0.0060015 | 0.0062005 |
| Client pump median ms | 0.009801 | 0.004899 |
| Client step median ms | 0.0684 (91 samples) | NOT_OBSERVED |
| Resident chunks | 16 | 16 |
| Raw cell accounting B | 524288 | 2097152 |
| Raw channels B | 131072 | 524288 |
| BGRA batch B | 262144 | 1048576 |
| Initial TX1 accepted progress bytes | 13765 | 49673 |
| Initial TX1 last observed fragment s | 21.766 | 120.968 |
| Initial TX1 complete NP alignment s | 26.547 | FAIL |

256 host last TX1 accounting: owners4 resident16 runs8 content_charge1587196 tracked_roots3 root_charge1586832 worker_job1 worker_us22424 solver_history1162205; host TX1 fence2.183598ms. 256 client no F6_ACCOUNT or step samples before failure. 128 last TX2 accounting: owners4 resident16 runs10 content_charge416596; host worker5601us, root_charge543936, history1397429; client root_charge409680 history731329 exact_wire974 (not total network bytes). 128 TX2 fence host1.083899/client0.748899ms. Different phase mix/transaction and failed 256 cutover mean medians and memory samples are not proof of equal workload or full D-02 acceptance. D-02 remains open.

## Evidence / restore
D:/PWGT/T05A09R01/MP128/runtime-result.json d76f4f13975efd7551b7716ad157c9a99e060c960d700a86398378137f67738b; host-UE.log 9f1259dcf21d9accc7aaea452bad4e7ad84f82ef3d687ae6af372b875be5f1ae; client-UE.log 5af58dcb48d261fe0724a65d396a53eb6eb06cde3c288f0c1f59c48a2982542e; MP128-transaction/transaction.json b90a3cc65c212f089592f82cf29189d6ab99776a43ca25350d6771615ed607ce.
MP256/runtime-result.json 7732acd38b271204b548d48fd45395e22d6dfe75a9e6b6620e301d216a65f768; host-UE.log 0ebc909e0515ca2bcb12075c0eaa8c906c67397fde7348c4263c0ee1a2654a74; client-UE.log bac9e20c1e29dc86adf7ea589ddc71d98be30993aca874c78eb32d84ad76ebf8; MP256-transaction/controller.stdout.log 181d9a28e05e20a503a19398f96f32a02d5e1f19991bc1b2fc15b04a68cc6c7d; transaction.json 577acd8cf58ee2b2a711784f3a4f2719f54c3f43720c7983e099d64eca4df4a7 RESTORED_SLOT_RELEASED22:20:16.595118 CET. Wrapper exit2, controller exit0, runtime FAIL; both UE exit0, physical inputs unchanged and protected saves unchanged, baseline DLL e7e68d9417d569c63279aa156b41a682cbdc7a9f35a7e5e9f3c2ad0139426bc6, process count0, free222618419200B. No deployment. A subsequent optional compound read-only metrics/census command rejected by device policy, not retried; terminal wrapper receipt is actual restoration evidence. Sole Tester05 releases UE/BUILD. Await only corrected pinned candidate or other ready authorized request.
