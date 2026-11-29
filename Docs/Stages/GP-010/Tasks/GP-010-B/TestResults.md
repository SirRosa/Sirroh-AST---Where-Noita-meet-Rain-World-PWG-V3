# GP-010-B — B1 TestResults
Candidate 4e8530e973c0676a412f55e35984b90cdefce5fc; baseline 20261128-GP000A-01 / ca14293490b0e331a1e52a6b321c9ac983123d85; UE 5.8.1 CL 56057345 (not launched).
Evidence: [Actions run 46212605801](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46212605801), source checkout pinned to candidate. Both jobs completed SUCCESS and verified 6/6 manifest objects (Git blob, SHA256, byte count) and compiled all 5 Python files.
| Runner | Result | Tests | Job |
|---|---|---|---|
| Linux, Python 3.14.4 | PASS | 31 PASS, 1 intentional Win64-only skip, 0 FAIL | 141189448250 |
| Windows, Python 3.12.10 | PASS | 32 PASS, 0 FAIL | 141189448483 |
Actual selected output lines archived in OfflineTests.log; authoritative full CI logs above. Tests use synthetic data, fake PIDs/backend/clock, temporary files; no UE, desktop, input injection, user data or native Windows API calls. ABI test uses ctypes sizes only. Stage manifest verify-only mode executed on both; actual external-directory staging NOT_RUN.
 
| Group | Offline result | Scope |
|---|---|---|
| Run/config/role/argv/attestation | PASS | invalid run, missing approval, wrong candidate/roles/root contract; host listen, loopback client, standalone, opt-in flags |
| Root/writer protection | PASS | traversal, disallowed root, symlink, inventory change; actual UE writer isolation NOT_RUN |
| Readiness and lifecycle | PASS | wrong PID/nonce/actual root/actual Saved/legacy writer, timeout, crash, stale state, wrong identity |
| Input | PASS | wrong PID/HWND, foreign foreground/cursor, focus change during guard and hold, preheld key, chord, crash, emergency release — all mocked |
| Process ownership/cleanup | PASS | timeout kills only fake owned process, exited process not adopted, supervisor preserves evidence on fake crash, stale heartbeat/duplicate command |
| Oracle | PASS | missing evidence BLOCKED, delta match/mismatch, missing field rejected; no actual gameplay |
| CSV and metrics | PASS | final dynamic EVENTS header, duplicate irrelevant column, reject duplicate measured/empty CSV, linear p50/p95/p99, hitches, phase separation, peers, lifecycle pairs, missing memory N/A |
| Win64 ABI | PASS on Windows | sizeof(INPUT)=40, sizeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION)=144; actual OS calls NOT_RUN |
 
Historical evidence E2 reuse: commit aba5145dfd4c9a195ab1e29e93245ae5e0a95932, RealInput/BaselineMetrics/Report, actual read-only input_e.py/runtime_e2.py/perf_e2.py. E2 native CSV final header validated via read-only last 5 lines of E2/csv/Host/Profile(20261128_162206).csv: 387 columns, two duplicates, FrameTime/GameThreadTime/RenderThreadTime/GPUTime/PhysicalUsedMB/ActorCount/TotalActorCount each once, [HasHeaderRowAtEnd] present. Reused final-header/metadata pattern in synthetic tests, E2 linear interpolation, process-specific RAM/VRAM, focus and read-only shared hash checks. Raw CSV and private rows not published or replayed; no full parser replay of E2 claimed. E2 5738 gameplay vs 6960 mixed frames and client crash remain historical, not B1 measurements.
 
Prior CI 46211677898 at a8ef5d9ee039452fc714a3ed2014befd01d27341: FAIL before jobs (0 jobs, exact reason unknown). Retry without external actions/matrix 46212044799 PASS (Linux 28 pass + 1 skip, Windows 29 pass). Focus/cursor guard regression 46212205233 PASS. Attestation and flags 46212326334 PASS (31+1 skip/32). Final candidate above passes including manifest. No initial FAIL concealed.
 
Runtime SP/MP/Sandbox real input/screenshots/possession, Win32 SendInput/Job/capture, native bridge, actual gameplay/perf and production runtime integrity: NOT_RUN per B1. B2 BLOCKED by A/C integration and slot, not offline test failure. No private B1 runtime artifacts: local project unchanged, CI safe synthetic logs in repo. Future private run root Saved/ChatGPT/PWGv3/GP-010/<run>/GP-010-B/.
