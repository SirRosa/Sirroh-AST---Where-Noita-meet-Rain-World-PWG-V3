# F2 interim results — checkpoint 02
| Scope | Result | Actual evidence |
|---|---|---|
| Preflight and final audit | PASS_SCOPED | 17/17 sources, exact DLL, UE CL 56057345, 3/3 production saves before/after, zero active UE |
| UBT/UHT | PASS | build-01 38.92s, build-02 18.86s, both exit0; code unchanged since |
| Actual legacy synthetic SaveGame preprobes | PASS_SCOPED | 7 fresh roots, each 2206B, save/read/delete exit0; 4 unused (standalone4/5 host1 client1) |
| Nonpilot ephemeral automatic start | PASS_SCOPED | 3 real launches, each seed847 Control, two active meshes, AST possession, enabled input mappings, PawnEpoch2 ReadyEpoch0, no role .sav/persistence namespace |
| SP maximize | PASS_SCOPED | Attempt1 client rect [0,23,1920,1057], DPI96; no screen capture |
| F-01 physical HUD and visuals | BLOCKED | attempt1 capture corner obstruction; attempts2/3 actual foreground denied, normal activation false and bounded spoken focus request, no safe input |
| F-02 physical reset/seed/rollback | NOT_RUN | runner prepared only |
| F-03 physical MP authority/persistence | NOT_RUN | runner prepared only |
| F-04 repeated resources and diagnostics | NOT_RUN | initial fixture observed only |
| F2 runner syntax and local Git integrity | PASS_SCOPED | 6/6 pinned blobs, py_compile success; not runtime evidence |
| Explicit physical Save/Load and E/B2 handoff | NOT_RUN | D2 native baseline remains separate |

Private evidence: checkpoint-02-audit.json, sp-ephemeral-1/2/3/{automatic-start.json,events.jsonl,summary.json}, role logs and preprobes. All three owned game processes exited 0; no held keys or remaining readiness, no production changes. No B2 approval.
