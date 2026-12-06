# INT26 — endurance result PASS_SCOPED

Actual D:/PWG run 20261206-INT26-ENDURANCE-a5f0786d on exact INT25 binary and 124/124 verified source pins, no source changes. Result SHA256 5275d60e2b378ce980de7febadfd403585a9db1d0685874717461ef0aceb711f. Host/client logs SHA256 02f39edc902d71e55f613c8bcf01170b0baa6775f69dd25cd36e4229e2d5cde7 / 41399490a943ac02c7a38ae809a14fbe49e5d1ae65958501e9b8494eb7867022. Both roles exit0, no faults, saves intact, slot released. Operator asked max 5min active test; measured 240.141s, intact attached TX1 after F9, no F10, 96 input actions, 681 positive contact rows across all eight 30s bins, 961 solver samples, bob x-range 279.970673cm, max hinge error 1.139638cm. Contact rows are not distinct collisions. FPS estimates = 1000 / median sampled bridge frame_ms, not GPU profiler.

| Interval s | Host FPS | Client FPS | Host step median us | Client step median us |
|---|---:|---:|---:|---:|
| 0–30 | 79.48 | 74.37 | 335.40 | 343.00 |
| 30–60 | 81.74 | 81.40 | 384.90 | 358.80 |
| 60–90 | 81.99 | 84.99 | 413.70 | 398.20 |
| 90–120 | 79.41 | 80.04 | 405.10 | 449.00 |
| 120–150 | 81.77 | 78.40 | 411.30 | 406.80 |
| 150–180 | 75.94 | 84.69 | 420.55 | 407.30 |
| 180–210 | 78.91 | 81.68 | 394.80 | 423.00 |
| 210–240 | 79.20 | 84.40 | 406.70 | 402.30 |

Private memory initial/last sampled (12s/211s): host 11605348352/11583574016 bytes, client 11593695232/11598061568 bytes. No progressive FPS degradation observed; no long-term leak or general stress-test guarantee. Operator interrupted assistant monitoring after test had already ended; retained actual complete evidence. INT25 cache accepted scoped together with TX2 result b5bfd66abb28f8a06a2837cc300b0866263e90f3. Latest sources and DLL hashes verified zero mismatch. INT22 rollback remains at D:/PWGT/INT01/INT22-PERF-ROLLBACK. No new test needed for this specific performance criterion. Final GP020 owner acceptance remains separate.