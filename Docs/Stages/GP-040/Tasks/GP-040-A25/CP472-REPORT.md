# CP472 — actual same-area capability/cost comparison, both terrain resolutions
Exact CP471 source cc8891e37fb9a51e30144e31a51e30397dd2745c, DLL d8e9e8ea4729b1a0cddacf271ddaf6646e05502908cbadf5083e36391cfca3fe, build log cdefa83e7549be955a5efb93624561fa95fa59affaa0087bb59f3c6ac4d3a185. Identical normal stationary AP Mantle input, same authored crate/terrain area, exact host/AP independent catalogue, no destructive mutation. Both runs harness exit0, no faults, saves/inputs unchanged, slots released.
| Actual measured | 128/10 | 256/5 |
|---|---:|---:|
| Host actors/components/primitives |119/273/75|119/273/75|
| Client actors/components/primitives |111/268/74|111/268/74|
| Native segments/bodies |71/5|71/5|
| Local graph nodes/edges/deps |2/1/1|2/1/1|
| Exposed vector capacity bytes |1256|1256|
| Runtime graph builds, two distinct candidate rows each |.165001/.204597 ms|.186797/.236202 ms|
| Actual AP prepare samples, median/max |12,.546/.917ms|6,.601/.883ms|
| Active host Resolve p95 |1.920ms (94)|1.778ms (54)|
| Active AP forward Resolve p95 |3.252ms (94)|3.418ms (54)|
| Active AP replay Resolve p95 |3.545ms (44)|3.474ms (22)|
| Host post-alignment private bytes p95 MiB |11185.86 (25)|11206.04 (24)|
| Client post-alignment private bytes p95 MiB |11280.98 (25)|11270.63 (24)|
| Host working-set p95 MiB |8647.02|8828.06|
| Client working-set p95 MiB |8630.55|8896.13|
Graph runtime n=2 each; do not pretend statistically robust p95. CP463 offline n=100 per profile graph p95 .0832/.0834ms, witness .1111/.1111ms; different fixture, not runtime. Process memory is entire UE including render/asset residency, not attributable solely to terrain. Same actor/component/graph counts; no per-edge actor growth in this scenario, not full scale claim.
Actual admitted pawn (both players, roles, both resolutions): CommonLegacyMovementSettings, scaled radius30cm half86cm, max_speed setting300cm/s (not measured gait), jump500cm/s, slope_cos .71, step30cm, floor sweep40cm, perch20cm, acceleration500cm/s2, deceleration0, friction0, upright true, ignore base rotation false. Catalogue24 rows per role, 12 exact distinct profile IDs (asset1,2,3,4,94,95 each two sides, identical across resolutions/roles). Distinct action/side profiles are not distinct physical pawn capability classes; previous CP258 actual LowerDrop78/79 graph proof still scoped. Grip offset/warp/force recorded, not maximum reach. C17/C18/C19 partial evidence, not full acceptance.
128 run PID46312, roles26220/41000, source actual action ticks922–1015, terminal1016, host root z peak152.189667/AP152.180283, clear both1014; result SHA256 2423c8bc2d2b740d3e865a60ea73ad9ec9e355be301a3049d88ee93c80162a5c; host fe4d67d85860e41e10fb0146738fd6c15d3c0605c890a33fb56b44ec3407c762; client2931b3bb7167720532daa55cff8e3f645166cf30cbeb589820549c46a4fad292; metrics6cd2d492ccbc1b9a4e5f80cee89d58a6aae7b72d08b54560ed8b93091dde9817.
256 PID36108 roles47744/33076, action1053–1106 terminal1107, host root peak152.197723/AP152.235718, clear both1105. Result SHA256 a5555d3e6a504c3f1bf3aa86cfd679daddfa44ed642437918be9cf50415e5840; host cd1776cbe3a80d961937afd766bc5432fc6bf35333a6524830a77cc416243d11; client efbb38e43790e5d9c24d4aeba8295cd48e93f7294be570a92a1bcbe73bbc9e55; metrics e6f0cad9a0a6d6ff40962e4d04d07d71afb4f941b81cbb92922febd3b2fbe146. CP471 final native code unchanged.
CP473 PID41348 launched exact CP471 candidate in existing NP9 terrain-only moving Vault fixture, no mutation or NP10 owner, actual 375cm/s gait audit only (original CP202 synthetic 150/300 gate not repeated). No motor queue in audit mode. Current outcome pending. Slot reserved. No GP050/main merge. Active mutation and independent visual contact open.