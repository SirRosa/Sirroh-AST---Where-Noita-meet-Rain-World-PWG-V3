# GP-020-RIG — Final delivery / COMPLETE_OFFLINE_SCOPED
2026-12-01. Branch work/gp-020-rig, assigned source base 9980a0a66e3aaefe307c21cb2e8ef43e28f9c4fd, backup ref backup/gp-020-rig-base-9980a0a verified. Tested source 83e6da1e92b7d66c187f8ea899612b84c086c998; exact tested tree f2f53eea9e652f1bb99493874c7eca32428a1205. GP023-DEC-001 on main unchanged at blob 2fb5ae05ff0ef147624d3ec8d99e18e243b2ecd0. ASTRA A-001–004/A-012 and P3. Delivery report and manifest postdate source, documentation only.

## Actual CI evidence
Run [46606906200](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46606906200) SUCCESS, exact head 83e6da1e92b7d66c187f8ea899612b84c086c998. Both job logs independently read: Linux 142501882320, Windows 142501881939. Each: ActiveRig 50/50 PASS, unchanged RigBoundary 22/22 PASS, RigTerrain 18/18 PASS; 90/90 per platform. Box2D verified 178495ba35695aefe9c321e569d2277f06db3b90; actual GP030-A3 field verified a172a796b4c59b4be4c7bda943f5a6ee5aa24560. Same-platform passive replay exact 10/10 after explicit authority active barrier, no cross-platform bitwise guarantee.

| Actual measured fixture, Linux / Windows | Value |
|---|---|
| Actual 120 active ticks, projected bend then neutral | 120; original common coordinator once per tick |
| Peak equivalent torque | 83.8181 Nm / 83.8181 Nm |
| Peak absolute energy transfer bound per pair per tick | 2 J / 2 J |
| Cumulative absolute energy bound over all pairs/ticks | 208.931 J / 208.966 J |
| Internal angular reaction residual | 4.8096e-7 / 4.7716e-7 kg m²/s |
| Max joint closure error | 0.836323 / 0.836311 cm |
| Peak relative angle, minimum summed target error | 0.892601 / 0.892604 rad; 0.00101787 / 0.00101775 rad |
| First airborne relative response | 0.0582774 rad both |
| Contact sample counts floor/prop | 260/33 both |
| Aggregate sampled prop normal impulse (not net impulse) | 82.4984 / 82.4977 Ns |
| Peak observed contact-phase horizontal prop velocity change | 388.626 / 388.623 cm/s |
| Minimum contact separation | -1.29767 / -1.29768 cm |
| Scoped fixture advance p50/p95/p99 | 22.151/25.588/44.914 us / 24.9/27.3/28.8 us |
| Retained one-frame history | 8853 B both |

No second solver or time advance; active path never writes poses or velocities, only finite equal/opposite angular impulses to actual Box2D bodies. Body ownership exclusive, peer physically unaffected with command still consumed; legacy passive behavior retained. Projection uses bind-relative X/Z directions, rejects degenerate projection, explicitly clamps to fixture limits. Actual AST authored animation asset not sampled: representative fixture directions only. Torque/work figures are fixture limits, not product budgets. Current authority-only active command confirms/rebases globally at each active tick and refuses unconfirmed preceding frames; deliberately no active correction/replay. Unexpected step/capture failure poisons domain rather than pretending success. Current legacy topology receipt refuses active/limited joint state before and after drive. Production peer prediction during active action NOT VERIFIED.

## Grounded recovery
- Box floor actual grounded fixture: 76 floor contact samples, falling prop Z117.009 then 11.9607 cm; obstruction rejection, stale stamp and non-authority denial, injected removal rollback, successful retry at COM Z79.9561 cm and matching restored Z79.9561, linear momentum transfer, stable player and fresh capsule key. Peer and capsule remain supported. No arbitrary free-space search.
- Actual Material Field across adjacent chunks, positive case: initial capsule physically settled at Z79.9933 cm before rig entry; live neutral active drive, dynamic obstruction rejection, canonical occupancy preflight, injected rollback, successful recovery after obstruction leaves. 140 floor contact samples; restored center X1280.01/Z79.9692 cm on actual canonical contour, recovered capsule and peer supported. No changed clearance threshold or body repositioning.
- Actual knockdown case retained separately: original rig entered airborne near falling prop; actual fall/landing produced COM Z26.6734 cm, peak absolute angle 2.11884 rad, 566 floor contact samples; 200 rejected unsafe recovery attempts without state/history/events changes. This proves safe denial, NOT ability to get up from lying. Full fallen-to-standing action remains unimplemented/unverified.

Historical failures retained: source 8c1e45cc run 46605720174 FAILURE (38/39 new; near-floor initial terrain setup did not reach case); d2c9314e run 46605946500 FAILURE; 26042f1b run 46606311333 FAILURE (43/45; initial install passed, candidate still obstructed/non-upright); 9575fdb0 run 46606578343 FAILURE (42/43 Linux, actual retry diagnostic showed genuine knockdown). Final test keeps original fall as required negative, with distinct actual supported active positive case; no weakening of recovery rules or relabeling of historic runs. Prior 0ee3c6cd run 46605135662 SUCCESS 30/30 plus 40/40 regression. See Checkpoint-01.md.

## Delivery and remaining gates
- RigPlan32.h, ActiveRig32.h and RigBoundary32.h coherent candidate; Tools/GP-020/D/ActiveRig and isolated workflow. ImportManifest.json exact preimage/new blob and dependency pins. No edits to existing regression tests, common world/clock/wire, shared AST, main, D5, PENDULUM, GP-030, engine or assets. D5 sole integrator; do not blindly merge.
- AST-SkeletalBridge.md maps actual verified AST asset paths and previous Chaos native evidence, identifies unavailable exact S_MoverCustomInputs_Ragdoll path/fields, bone map/PhysicsAsset masses/limits/gains/mesh paths, exact BP graph preimages and actual authored action. No inferred asset values. D5-ActiveProtocolProposal.md exact common integration seams, versioned protocol and acceptance tests; review only.
- Portable bounded active drive and viable grounded recovery delivered. Full get-up after real knockdown, AST skeletal bridge implementation, runtime owner transition with exact native action semantics, active wire/correction, full UE cost and multiplayer remain **NOT_RUN / NOT_IMPLEMENTED**. Shared bridge changes need explicit user approval and actual read-only asset/runtime evidence from authorized local slot. Do not mark GP-020 stage complete or request routine Astra work.
- GitHub/CI used; UE/BUILD/HOST_MUTATION/HEAVY_IO/DESKTOP all DENIED/UNUSED. No local execution, no user intervention needed for the offline work. User/conductor decides next runtime gate and D5 import. No direct cross-chat communication assumed.
