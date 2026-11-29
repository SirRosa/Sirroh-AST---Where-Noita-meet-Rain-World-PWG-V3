# GP-010-C — actual tests

| Test | Result | Observed |
|---|---|---|
| DEC-015 build | PASS | UBT exit 0, 12.64 s; exact original preserved |
| Candidate build | PASS after fix | First exit 6 (replication/shadowing), corrected 977b180 exit 0, 10.03 s |
| Latest bridge build | PASS | 92701ef exit 0, 31.2 s |
| C-01 | PASS scoped | Latest standalone PID19740, existing BP_SirrohCharacter, AST GI, actual IMC_Sandbox/IMC_AST, IA_Move/IA_Jump/IA_Interact, Mover and actual SandboxCharacter_Mover_ABP, grounded Walking, capsule R30 HH86, Y=0. c-input-ready.json only. |
| C-02 | BLOCKED | Real standalone launched twice; no physical action due foreign foreground. Exit 0 both. |
| C-03 | PARTIAL | 977b180 build host PID16312, listen 127.0.0.1:17779 before join; client18812; 60 s 115 paired samples, distinct IDs, authority/autonomous/simulated proxy roles. Actual client D +203.635 cm, A -221.038 cm; Space sent and independent trace shows Falling/Walking, max Z186.9588, floor Z88.15. Client normal exit 0, peer removed, reconnect client25124 new identity, host identity unchanged, 10 s 20 paired samples, all normal exit 0. No BUG-GP000-01 crash observed. Host input activation denied; no respawn; latest bridge MP not rerun. |
| C-04 | PARTIAL | Mover X/Z plane constraint; observed Y=0 all 115 pairs; no teleport. W/S bypass, obstruction/traversal, full lifecycle/respawn unverified. |
| Physical SaveGame | PASS scoped | external standalone/1, host/2, client/1, client/2, standalone/2: 2205-byte native save/load/delete, validated payload and hash. Native plugin 2157-byte probe. First host/1 test wrapper script path failed, corrected with fresh attempt. First standalone wrapper ExitCode null, independently verified physical evidence and commandlet success. |
| RHI | PASS scoped | actual D3D12 RTX 3060 Laptop; gameplay not NullRHI |
| Negative gate | PASS denial / FAIL graceful exit | no opt-in, wrong expected root, invalid attempt100, unknown role: gate denies, no possession/probe/state, production save hashes unchanged, all UE exit3 (fatal first travel). No unauthorized production-root or PIE launch. |
| B2 | BLOCKED | no approval, full D/F bridge integration not complete; no B2 readiness fabricated |
| Editor Play | NOT RUN | no verified safe isolated PIE path; deny PIE |

Private evidence root Saved/ChatGPT/PWGv3/GP-010/20261129-GP010C-01/GP-010-C/ and sibling GP-010-B/roles/. MP: mp-runtime-2/events.jsonl, joined-60s.jsonl, mp-physical-input and reconnect samples. Input denied helpers recorded in mp-physical-input-2/-3. Sampling at ~2 Hz is not proof of required B 10Hz cadence; latest writer nominal 75ms and atomic replacement compiled. Images use existing A PrintWindow; Pillow missing, Python3.11.9, no claim full B screenshot acceptance.

## Final verification
- Targeted DEC-015 v2 regression: PASS scoped; PID21304 exit 0, real profile applied, not suppressed, E2 sources and production saves unchanged.
- Final integrity: PASS scoped, 2272/2272 protected paths identical, 3/3 production saves identical, zero role saves, zero UE processes. Finalization exit 0. No assertion of comprehensive writer coverage.
