# F2 interim results — checkpoint 03
| Scope | Result | Evidence |
|---|---|---|
| UBT/UHT | PASS | build1 38.92s, build2 18.86s, build3 31.98s, all exit0 |
| Actual synthetic SaveGame preprobes | PASS_SCOPED | 13 historical/current fresh roles, 2206B each; 3 unused current build |
| F-01 visible physical HUD | PASS_SCOPED | attempts6/7/9 F8 and physical clicks, 32 screenshots, actual readable panel inspected; movement caveat |
| DoubleClick | PASS_SCOPED | attempt7 second Mode kind3 at x442 y250; sequence3->4, draft reverted |
| Ephemeral Save/Load | PASS_SCOPED | attempts6/7 physical Save/Load DISABLED, no storage namespace or saves |
| F-02 real reset | PARTIAL | attempts7/9 actual seed848, PawnEpoch2->3 ReadyEpoch0->1, applied geometry, count2, actual X/Z, possession; attempt9 D/A move +194.296/-198.053cm Y0 after reset |
| Initial gameplay movement | FAIL_SCOPED | attempt9 before first HUD and after plain close both A/D dx0; attempt7 after changed-start reset D dx0; root cause unresolved |
| F-03 MP and persistent Save/Load | NOT_RUN | runner prepared |
| F-04 repeat/reset rollback/resources | PARTIAL | real observed counts, no duplicate old actor in attempt7; full scenario repetition and rollback NOT_RUN |
| Source/save/process audit | PASS_SCOPED | 17/17 source, 3/3 production saves, zero UE, all owned launched attempts exited0 |

Evidence: checkpoint-03-audit.json, sp-ephemeral-6/7/9, role logs, build-03.log. F2 overall PARTIAL. No B2 approval.
