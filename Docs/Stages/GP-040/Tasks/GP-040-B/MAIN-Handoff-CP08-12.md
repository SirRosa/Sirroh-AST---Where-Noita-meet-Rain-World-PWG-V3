# MAIN handoff B CP08–12

2026-12-10, ~07:14 CET. MAIN last observed 05dacbccdf64c0517874b107ea7aa6981f2d858b (CP673). B CP01/02/04/07 integrated; do not repeat already verified portable/chooser/motor scoped evidence. New deltas below, apply only exact hunks to combined project.

| Delta | Commit | Result |
|---|---|---|
| CP08 exact float .45f PoseSearch sample | 98d2b8c3a4b650ff0feea96c54fd8c539e599c89 + 706df1408c083d936b5e47710b478bda0215a92e | 45 gate checks scoped; UE/wire/full MP NOT_RUN |
| CP09 20cm fixture and ThinVaultNP10Fixture | 50603d9eabad1a0179e8d40c582b084427883ee8 | source ready; UE/live NOT_RUN |
| CP10 exclusive CheckParkour ingress | dd5074dfd10cd897426e633f292c52739c51bcfc | 1729 predicate checks portable PASS |
| CP11 release-before-successor | de23628268c843fba2191533f12456f9e1aa915e | combined 2161 predicate checks portable PASS (not additional 2161) |
| CP12 thin read-only actual gait audit | e5d25a3a335d13e28ad9b378ff3e6dbf5dc70e43 | source ready; UE/live NOT_RUN |

CP10+11 should be integrated together as their helper/test changes are cumulative; exact combined header 1ba9be089424993258243ff9a3954819365e5f73, test 8767628c71c88d7cd9b8fbe2a15186b56b4d274f. Runtime hunks independently match CP673; no changes to D/C owned code. CP08 preserve existing MAIN GraphOnly Expected expression; prefix FloatSampleOnly conditional as CP08.md explains. CP09 registration after CP08 test. CP12 does not admit 375 for 9/10; actual keyboard gait from FIX001 is375, walk165, sprint585. CP09 normal300 scenario requires independently measured genuine sustained300; first use CP12 actual original read-only chooser at375 before any new motor contract. Existing approved operator scenario only, no input automation. Compile all changes together if appropriate, run new focused portable test only once and formal ThinVaultNP10Fixture and VaultFloatSampleNP10 (one trial/run), then actual role proof when available. Do not mark new production paths PASS from portable checks alone.

B next: remaining C02/15 correction/terminal and role-specific actual ingress evidence; review new MAIN results without duplicating tests. B owns no local UE/BUILD/DESKTOP slot, no D:/PWG modifications or active process. C13/type5 remain MAIN, IK C, no GP050.
