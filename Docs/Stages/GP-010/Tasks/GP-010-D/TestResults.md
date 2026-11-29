# GP-010-D1 — offline test results

Actual compiled C++17 production core, not a Python simulator. CI runs CMake, native executable and CTest on scratch files (not UE, not user machine).
- Initial checkpoint 22eaf68f333e73fe4f77931b8e55a5075831a36d: Actions [46218153057](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46218153057), Windows job 141206804741 and Ubuntu job 141206804888, both SUCCESS, each TOTAL 60 PASS, real symlink check PASS.
- Updated core + tests checkpoint 7c77fafcb70a52fbed7d4188622ba337490f00bd: [46218691999](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46218691999), Windows job 141208424142 and Ubuntu job 141208423935, both SUCCESS; direct decoded logs TOTAL 71 PASS each, CTest 1/1 and 100%, no SKIP in totals. Source/test unchanged after this checkpoint; manifest/tooling/documentation delivered separately.

| Scope | Status |
|---|---|
| Encode/decode exact canonical format, distinct X/Z and markers, version, truncation, checksum, bounds/ID | PASS offline |
| Exact root, invalid path/role/attempt, real symlink, physical policy denial, logical namespace | PASS offline |
| Default ephemeral, client write/load/open/import denied, operator-only, invalid profile/session | PASS offline |
| Server grant issue, wrong connection, replay, reconnect/logout, stale identity-set load | PASS offline |
| Actual file write/read, immutable generations, interrupted pending file, old checkpoint intact, corrupt latest refusal | PASS offline |
| Approved-byte import into fresh Store/root, different role/session and reverse connection order, actual restored bytes, replay/cross-world denial | PASS offline |
| Synthetic production sentinel and client namespace untouched | PASS offline |
| Native UE adapter UBT/UHT, live C/F integration, actual authenticated broker/restore transport | NOT_RUN (D2) |
| Real UE SP/MP save/load/relaunch/reconnect, writer observations and production SHA | NOT_RUN (D2) |
| Actual B2 lifecycle capture, F UI/fixture apply, v2 regression | NOT_RUN (D2/E) |

Import tests exercise actual C++ disk IO into a separate fresh Store/root in the same executable; not an actual UE process restart. Test grants are synthetic fixtures, no real credentials. Partial-write simulation creates a pending file and corrupts only synthetic committed file; no claim of sudden power-loss durability. Native wrapper uncompiled. No local project accessed. No B2 approval.
