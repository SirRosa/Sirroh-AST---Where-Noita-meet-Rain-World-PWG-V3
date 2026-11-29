# C2 — test results

| Scope | Status | Evidence |
|---|---|---|
| Fresh preflight and final protected hashes | PASS | 2272/2272, 0 diffs; 3/3 production saves; actual DLL |
| UBT | PASS | e9258ad build exit0; initial C4458 retained |
| Denial missing opt-in | PASS_SCOPED | retry PID13712 exit0; first timeout preserved |
| Wrong expected root, invalid attempt, unknown role, wrong bridge, client host, standalone listen | PASS_SCOPED | 6 native clean exits, actual 0, explicit requested42; no activation/save/bridge |
| Same-build positive gate | PASS_SCOPED | standalone and host/client/reconnect |
| Isolated physical synthetic save probes | PASS_SCOPED | 4 commandlet exits0, 2206B each; native runtime 2157B probe |
| SP actual movement and static wall collision / Y bypass | PASS_SCOPED | A/D + W/S + A/W and A/S; wall -1109.99954, max abs Y0 |
| SP jump/landing | PASS | Falling/Walking, peak 213.28, floor 88.15 |
| F9 native controlled respawn | PASS_SCOPED | actual UnPossess/Destroy/RestartPlayer, epoch1→2, same ID; no stale C ready, normal death not tested |
| Latest MP join, roles, both physical inputs, 60s, reconnect | PASS_SCOPED | 793/803 peer observations, 60.969/60.907s; both jump, 10.125s reconnect; 3 exit0 |
| Window switching automation | PARTIAL | real inputs all verified, initial host activation denied, subsequent correct foreground; transition cause unknown |
| Atomic complete snapshots and cadence | PASS_SCOPED | no missing/parse errors after initial sample, median 78ms; observed rates per manifest |
| Bridge ordinary-reader availability | PARTIAL | 40 PermissionError, 83 failed publish, 93 gaps; share-delete audit 722 attempts no errors, not a guarantee under all loads |
| C readiness lifecycle | PASS_SCOPED | 16 inactive samples no ready; no ready after teardown |
| Full D/F writer and fixture readiness | NOT_RUN | no full input-ready/approval |
| Targeted v2 DEC-015 regression | REUSE C1 | exact UI unchanged |
| Editor Play / full v2 / normal gameplay death | NOT_RUN | E / later real mechanics |
| Final integrity and clean teardown | PASS | zero role saves, UE processes, held keys |

Private evidence root and indexed hashes in Manifest.json. Raw logs and captures not in repo. See Report.md for detailed limitations.
