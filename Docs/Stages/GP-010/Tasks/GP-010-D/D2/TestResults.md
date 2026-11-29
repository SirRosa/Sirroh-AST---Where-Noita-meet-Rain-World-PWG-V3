# GP-010-D2 — runtime matrix

Run 20261129-GP010D2-01. UE 5.8.1 CL 56057345. Raw evidence in private project Saved/ChatGPT/PWGv3/GP-010/<run>/GP-010-D and GP-010-B/roles. See Manifest.json for exact build commits/DLL hashes, source hashes and chronological build attempts.

| Test | Result | Actual evidence |
|---|---|---|
| D-01 exact physical role roots | PASS_SCOPED | Real synthetic legacy-class preprobes, actual C probe in every launched role. No role .sav residue; opt-in D namespace only on server/standalone. No reused root. |
| D-02 ephemeral default | PASS_SCOPED | standalone1 save DISABLED, no namespace, actual fixture. |
| D-02 opt-in save + reset | PASS_SCOPED | standalone2 actual seed847 Control, X=-960 Y0 Z115, marker101, 210 B; reset seed123 Climb, X=-800, marker0, no autosave, exit0. |
| D-02 restart and load | PASS_SCOPED | standalone3 wrong SHA caused UE generic SHA256 assert; preserved FAIL. CNG fix verified on standalone4, import 210 B, explicit load and actual marker/XZ/identity, new process/session/connection; lifecycle load_end PASS. |
| D-03 two players and authority | PASS_SCOPED | host1/client1 actual separate IDs, markers101/202, X=-960/-760, role and bilateral peer observations; actual client RPC DENIED and host save 291 B. |
| D-03 reconnect | PASS_SCOPED | client2 initial attempt accepted identity and actual pawn/marker but immutable IPC not yet implemented; original timeout preserved. On fixed build host3/client5 actual fresh ConnectionId, same persistent pair, marker/XZ, both peers observed, replay denied. |
| D-03 process restart + role swap | PASS_SCOPED | historical source host1 exit0 and exact snapshot verified, fresh host3/client4, B host and A client; new session and connection IDs, same persistent identities, both restored markers/XZ and peer observations. Actual load_end PASS 291 B. |
| D-04 invalid ID/path-like ID, malformed grant, wrong connection, replay | PASS_SCOPED | actual BAD_ID/DENIED in host1 and SP; no grant secrets in docs. |
| D-04 wrong SHA/version/source session/duplicate import | PASS_SCOPED | actual SP4 DENIED/BAD_VERSION/CONFLICT; actual MP host3 DENIED wrong source session before authorized import. SHA is integrity, not authentication. |
| D-04 client denied save | PASS_SCOPED | actual client-originated RPC and server-side remote controller gate, zero bytes; no client D directory. |
| D-04 incomplete write | PASS_SCOPED | host3 isolated snapshot-2.pwg.pending intentionally written, save BAD_PATH, original 291 B and imported committed snapshot immutable. Pending evidence retained. |
| Writer observation + reset lifecycle | PASS_SCOPED | Final host5/client7 each published actual C input-ready before and after reset, 2/1 physical writer paths, all four native hook log entries verified after exit. PawnEpoch 2→3, ReadyEpoch 0→1, seed123, X=-800/-600 Y0 Z115. Host lifecycle reset_request/input_ready paired PASS, 4558.033 ms, original save unchanged; stale readiness removed. Historic buffered log FAIL preserved. |

Timings are actual single operations, not benchmarks: SP save 8.923 ms, SP load 934.823 ms; MP save 17.745 ms, MP load 2283.451 ms, failed save 3.158 ms. Native seam only; no physical HUD or physical input PASS. Actual local controller mappings, pawn possession, grounded, collision queries and server/client states observed. F2/E/B2 remain responsible for their distinct scope. C2's accepted input tests not repeated. B2 approval not produced. No production config/engine/shared AST edits. Known-writer audit is scoped to actual logged probes/files, protected inventory and previous C1/C2 known writer coverage, not kernel tracing or proof against arbitrary external writers.

Final audit: 2272/2272 protected paths identical, 3/3 production saves unchanged, 14 actual role probes, no client D namespace or residual .sav, no stale readiness. All 8 actual lifecycle pairs valid (including expected negative BAD_PATH). 332 private evidence files indexed. UE and desktop released. Native scope only, no B2 approval. The actual host reset lifecycle is paired; both role ready files were independently observed, not a simultaneous timestamp claim. Final writer test save 286 B / 16.285 ms, reset 4558.033 ms.
