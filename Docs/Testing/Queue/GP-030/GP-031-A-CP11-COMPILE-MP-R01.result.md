# GP-031-A-CP11-COMPILE-MP-R01 — BUILD_PASS / MP256_PASS_SCOPED / MP128_PASS_SCOPED / SLOT_RELEASED
Tester05. Exact candidate 927190edc630f9e3571314dcf451c4923876844c; parent b98e3224bf514aee41df24413ff90e20d4084b64; request blob546095ccbbde72ecdf0322cbd1152500a4112e00. Prior CP09/CP10 failures and separate V result preserved. Full132/132 module tree,46 stage (29 existing/17 absent),115 base; all CP11 delta hashes verified. One native UBT39712 exit0 17/17,208.98s, Box2D3.2.0 compile/definition/link rsp. Exact retained manifest378337ab13f2f49de8ebf0bebd5ecbe95c786790db5a0966501e03bd96fc8565 and DLL adda226bb0b59335a66a9683bb2d9ce8cb8256f654c1f8e9c6f3bf5940ba280f, other five outputs identical baseline. Build stdout e325f149253f027a4f3c43f8ab4550712d5b578754aeaf0a43719d39233249d5, UBT f62c75a2178049654cc91377c1c6d2416cf671c97cb2c42d7ffd565afaec7027, build restore c8c9dbeabd5e8413446ef2af364bb699ecbda50e6302d9fb5dff5d347f8f709e. 14/14 full rollback trees, 115 base/17 absent, physical pins and protected saves restored. Same DLL for both native trials, no rebuild after256, no production deployment or engine/NP/history/timeout change.
## Actual ordinary MP256/5 — PASS_SCOPED
Run20261206-T05-CP11-SCALED-256-R01; wrapper38288 child39072 host18864 client30724. Both actual Sandbox roles ready, writer/reset and fixture PASS, prewarm344/344, client native ID257. TX1 v2 raw2099220→1043B, accepted1992/1992, NP aligned249 receipt4 at4.781s, matching digest c0c85b1b37a314d99332713838f244f8a116cc8a2b5ee4f0d62e1d14b23406ca. TX2 raw4655→2136B, accepted3191/3191, aligned2000 receipt1907 at7.140s, matching digest afa664ee67c05886253bfc0c733f4db459e0a2600a73297b495965616043d381. Exact client presented/host authenticated install ACK/authority interactive receipt and actual client NP alignment gates passed. Both roles traverse seam z115.993; host -305.409→40.204cm, client115→-90.413→277.481. F10 actual tick1899 key10 resolved; old lease/feature rejected, native key retired, no stale ground, current controls/next revision flags1. Host lower floor z95.993 (20cm drop); client retained z115.993. Actual client movement x277.481→315.615 confirmed authority ID257 seq2619. Support rows host1/client4. Both processes exit0, no handled ensure/NP:131/GP020_DENY. Three startup Invalid interpolation frames SystemFault warnings before TX1 (22:24:35.423/.464/.593 UTC), none in capture/gameplay. Prior CP09/CP10 interpolation failure not reproduced in this scoped run.
## Actual ordinary MP128/10 — PASS_SCOPED
Run label20261206-T05-CP11-SCALED-128-R01 (actual Dec7 02:53–02:57 CET; inherited unique script label). Wrapper34096 child41612 host32724 client40936. Both actual Sandbox roles, writer/reset fixture PASS, prewarm344/344, actual remote257. TX1 v2 raw526356→1000B, accepted1949/1949, NP aligned206 receipt3 at4.875s, matching digest37659ecba0ae6332c80e09f6ba6c56460f053ea20ff6bcd4f15301a601c22f69. TX2 raw4295→1777B, accepted2832/2832, aligned2043 receipt1944 at7.922s, matching digestfd7eb958f6d120194d0ff49b676ee9710dac0dd548dc72a1229ca9ed6a35d811. Same authenticated client/host receipt gates. Both actual seam traversal on z115.993; host -297.948→17.727, client115→-90.413→254.929. F10 actual tick1940 key10 resolved, all six support retirement/denial/current flags1. Host drops20cm to z95.993, client retained115.993. Actual client movement x254.929→297.998 host authority confirms player257 seq2714. Support host1/client4. Both UE exit0; no ensure, NP:131 or GP020_DENY. Two startup Invalid interpolation frames warnings at01:56:09.307/.355 UTC, prior to TX1, none during actual captures/gameplay. No observed regression under requested fixture. No V/F5/style/attached/latejoin, full NP6 trace/history qualification separate.
## Actual async readback
All eight accepted PPMs 880x540 1425615B, native format2 eligible1 exact serial/draw frame and original result1, role-local actual archives independently verified via analysis36200/35864 exit0. Both roles at both profiles first TX1 serial1 result0 preserved, then serial2 PASS; TX2 serial3 PASS. First captures nearly black but not all-zero, no fabricated acceptance.
| profile | role | serial | result | elapsed ms | map ms | archive ms | adjacent NP gap ms | domain frame before→after |
|---|---|---:|---:|---:|---:|---:|---:|---|
|256|host|1|0|36.062|1.457|1.031|15|5→6|
|256|host|2|1|37.712|1.508|1.135|13|29→30|
|256|host|3|1|35.401|1.410|1.388|16|1909→1910|
|256|client|1|0|51.120|1.417|1.466|36|220→222|
|256|client|2|1|65.402|1.579|1.522|23|246→247|
|256|client|3|1|52.432|1.563|1.619|19|1995→1996|
|128|host|1|0|64.928|1.607|2.389|24|5→7|
|128|host|2|1|46.313|1.495|1.125|19|30→31|
|128|host|3|1|57.510|2.077|1.797|17|1947→1948|
|128|client|1|0|64.255|1.595|1.403|25|177→178|
|128|client|2|1|59.663|2.178|1.525|22|202→203|
|128|client|3|1|45.725|1.829|1.795|15|2038→2039|
CP10 first synchronous client capture ~570ms NP gap; CP11 gaps15–36ms, both gameplay scenarios PASS. Strong changed-risk evidence, not proof of sole causal mechanism; startup warnings remain and full NP6 not independently qualified. No widening history, no forced alignment. Actual byte evidence in each MP folder: host-TX1.ppm/client-TX1.ppm/host-TX2.ppm/client-TX2.ppm. SHA256s 256 hostTX1 3f895a4bcd5066a356f2fbf0eacb5e6d42fcaf76445527eca22852b03f93e265; clientTX1 29bfef44608b920c48ba202b7c7eac6e5d6ef9a9da844a843d84394b45bfa606; hostTX2 ca9a640e9d2c3da793145cf7e927be3ca1e64fc6de8023ee61f7712253ca8bbf; clientTX2 c0962ad64fca1132231ac35821f46688e65aa39df3fa342dc20b49dce9f6b2b2. 128 hostTX1 f139cd6602f2ed8f6d8843a1eea452d2de6a8ec1b9d8e791bdd9242be38712c5; clientTX1 8048caa40afd3248d250167cca3560bb313b7d97ba9d5873571f1b331fdcb839; hostTX2 3444b126d669b528b6cb5f90b3f23636c5a228e5a71e75d0777a7502d4d1c174; clientTX2 33b5278e32b2cf2784201dbb6dee4525906bd542223a9947714b59bcb52bb4c2. Rejected originals retained in role-local J2Viewport folders: 256 host361ab1ab7f8aed8621c133b02ceb74e81b4de3a1ba330a0ef38ee3bb1b87c17f (966 nonblack pixels), client4b0117c2691ffe25e8eee4798050cf2f286df13e3f476536f1455fd0d5e3ec90 (580); 128 hosted d=edd357b058732803bd491c6622b74e246cd1ae96357b494b19f3056d70a6c8a2 (995), client same SHA as256 (580).
## Matched F6 actual native comparison
Both runs four owners,16 resident, TX1 eight runs/TX2 ten. Same DLL/options and actual mechanics, separate executions; sample count/phase mix differ, not a statistical equivalence or hard worst-case bound.
| metric | 128 | 256 |
|---|---:|---:|
| Host step samples / median / max ms |94 / 0.0991 / 3.7353|90 / 0.0966525 / 10.4785|
| Client step samples / median / max ms |83 / 0.074998 / 0.2313|80 / 0.0623 / 0.301998|
| Host pump samples / median / max ms |45 / 0.008497 / 0.011899|50 / 0.0055005 / 0.011899|
| Client pump samples / median / max ms |44 / 0.0142495 / 0.027299|48 / 0.014402 / 0.043798|
| Seam sample step host/client us |244.699/244.901|255.402/349.201|
| Seam backlog host/client ms |5.077/10.022|1.234/1.234|
| Seam frame host/client ms |17.234/15.673|15.503/12.887|
| Raw cells B |524288|2097152|
| Raw channels B |131072|524288|
| BGRA batch B |262144|1048576|
| TX1 content charge B |407548|1587196|
| TX1 root charge B (3 roots both roles) |407184|1586832|
| TX1 worker host us |6541|19561|
| TX2 content charge B |416596|1596244|
| TX2 root charge host B (4 roots) |543936|2116800|
| TX2 root charge client B (3 roots) |409680|1589328|
| TX2 worker host us |7609|21386|
| TX2 upload fence host/client ms |1.391999/1.592599|1.328897/1.031298|
| TX1 packed field / accepted fragment B |1000/1949|1043/1992|
| TX2 packed field / accepted fragment B |1777/2832|2136/3191|
Solver history final TX2 host1397429/client731329 both; exact_wire client974 both is per receipt, not total traffic. Raw buffers x4; tracked content ~3.83x TX2; host worker ~2.81x TX2; max observed host step larger256, medians similar. F6 matched evidence complete for this requested scope; D-02 decision not automatically accepted, no whole-project memory/traffic estimate or long-run qualification inferred.
## Evidence / restore
D:/PWGT/T05A11R01/MP256/runtime-result.json 861d72a54335f24eb8bff0758d5fe7bc96e9ed2606e8d45b1796e87c8373c80a; host-UE.log353a7f09a322444570e23574bf30c859bbf3ab86d68efabc1a08bc4e168a12fb; client-UE.logb0849617aad458e0e1652ab19c2b7f5db919806bf26b9ecd6aa68f1f40f5c042; host.utrace36d4b28c783aacf9c49fc99b55ab58daaa4a93969b67d79b32b18ab31693d494; client.utrace7733a2d08a8b8c741c9b6461b9f1dfc8cf5cf326953083ca7baded78cadf3e0c; MP256-transaction/controller.stdout.log4104b7b44c3b36d90fa1587ad0f8acaef4ed5836dd1b191b3f37b88dc23e2130, receipt a22a88360f38da8f5a4e9699d160f1d3483093b0a646ce9b4aa535ac4a707fe4 RESTORED_SLOT_RELEASED Dec6 23:25:29.444 CET.
MP128/runtime-result.json168397cc11d9cd9510bad7a86aabe1390a2f7f221384a5e66d4df9484341b82d; host-UE.log1407e9139eb5bf0e5a3487a84235081daa35702c60aeb4cfbf26c310f9afcbd8; client-UE.logdbe195989aec80987771cac7178b6822680e2ddae2151572d6e942031c59dab2; host.utrace6328d7b23893a1566f3834d132494a3e0e74a091bc8705d06b6dd64dc13bf28d; client.utracee991cb69d2b4d19608b87c1ce47422e297f2f84416f5dedffd8aa973273fd4aa; MP128-transaction/controller.stdout.log17fb4be49ecb5522289cdeccf3a995d61982638eb39678a030983703f04dad7a; receipt10d6c720a75a831777d0b61fd0bfc76db99de98946abba114e677cd97a99b50b RESTORED_SLOT_RELEASED Dec7 02:57:06.002 CET. Both wrappers/controllers and all four UE exit0; baseline DLL e7e68d9417d569c63279aa156b41a682cbdc7a9f35a7e5e9f3c2ad0139426bc6, physical pins and protected saves unchanged, PROC0, free181691432960B. Sole Tester05 releases slot. Request complete. A/conductor review remaining integration/NP6/D-02 scope; no unrequested duplicate trials.
