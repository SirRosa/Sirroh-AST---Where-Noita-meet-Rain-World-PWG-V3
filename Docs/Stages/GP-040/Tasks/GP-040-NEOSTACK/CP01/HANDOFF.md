# GP-040-NEOSTACK CP01 — offline verified, NOT DEPLOYED

Scope: only project-owned native client; no game/IK, editor, MCP call, shared build, focus, network settings or active project mutation. Base main 11203e698c39ab84e9b367dd9c4f9a3c2f1058a4. AGENTS blob 3f26e3fe46e2002127f138969b405aa8e6800e0f. Existing report and START.md read from D:/0 Sirro/Reports/NeoStack; map is on analysis/neostack, not main.

## Separate findings

1. **TCP refusal is intentional; preserve it.** Deployment/neostack_native.py guard() explicitly requires the matching loopback listener and rejects a PWG PID with non-loopback TCP. ati_neostack.py implements netrows/allowed_remote/current_listener and RPC guard before/after each call. The local START.md explicitly documents these prerequisites. A6 CP39 reported the refusal on PID31092 and normal editor exit; we did not inspect historical sockets or establish which connection caused it. No change or exception to the guard, access policy, listener, network or configuration. During a future separately authorized UE slot, use the existing documented supported startup profile (START.md), then normal guarded client only if it accepts; if refused, stop and use existing read-only evidence/offline work. Do not retry around refusal.

2. **Large Lua return limit is intentional; incorrect client success status is a defect.** Installed NeoLuaState.cpp lines 286–315, 422–450 and 587–592 enforce value/table/character budgets and emit a return-serialization error sentinel. Real NativeRuns 20261207-191249-cb8a7d54 and 20261207-192154-5ceaa855 returned '<return serialization error: value count exceeds 10000>' without isError; old client incorrectly reports NATIVE_OK. Do not increase/remove limits. Use bounded read-only exports (one graph or a small projection, fewer nodes/fields, separate deliberate requests) within normal API; example 20261207-192217-71feed83 returned compact nodes selected by name and 20261207-192300-f45bbbdb returned selected pins. No automatic retries or blind replay of potentially mutating scripts. --max-output changes display only, not server serialization budget.
3. **Related independently confirmed status defect:** NativeRuns 20261207-132157-f85fe80a and 20261207-132219-33877b71 have standalone '# ERRORS' with Python syntax error / protected property refusal respectively and no isError. The refusal remains valid. Native client now treats these as failure. It does not fix Python syntax, change UE property access, or alter vendor plugin.

## Delta and tests

Only tool_call in neostack_native.py changes (explicit execute_script diagnostic markers; existing isError/[FAIL]/[ERROR] preserved). Conservatively treats standalone '# ERRORS' or '[return] # ERRORS' as failure even if script intentionally emits such a line; structured JSON strings mentioning the marker are unaffected. No changes to guard, PID, RPC, request validation, auth, port, retry or other functions. Existing raw result is still written before nonzero CLI exit. No vendor source copied into repo.

Local isolated directory: D:/0 Sirro/Reports/GP-040-NEOSTACK-CP01.
Production preimage SHA256: 65dfddb61e0bbb27631f6172f22e257d4558ab40090f3b747dc326cb02c4604f.
Candidate SHA256: 241831c8300af3db8af2160a56c77efd3f1cfbbc2ac7d4761398699dc765ed3f.
Read-only companion ati_neostack.py SHA256: a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e.

Command: python -B "D:/0 Sirro/Reports/GP-040-NEOSTACK-CP01/verify.py"
ReMCP session 9340: exit 0, 8 unittest tests passed (0.031s). Replay of 4 actual failing responses reproduced old false success and verified new failure; replay of 4 actual successful responses passed both. Existing failure cases, serialization variants, marker in JSON, unrelated tools, mock guard refusal, unchanged other function ASTs, production preimage checked. Stubbed transport; no actual connection, editor, or real ATI module imported. Real response files remain local. Offline PASS only. UE acceptance NOT_RUN.

## Deployment and rollback — only after GP-040 pilot and explicit approval

The active deployment file is D:/0 Sirro/ATI-H1-20261201/Deployment/neostack_native.py (not D:/PWG). Verify SHA256 against preimage and companion. If mismatch, stop and rebase/retest, do not overwrite. Copy exact preimage to a new protected backup on D: and verify hash. Verify candidate SHA256 and patch only that file after no active native call; verify installed hash. No plugin rebuild needed for client-only delta. Leave D:/PWG, configurations and guard unchanged. Rollback: with no active client, verify installed candidate hash, restore the pinned preimage backup and verify original hash; if any mismatch stop and reconcile. Do not touch assets or game binaries.

Live acceptance, owner-authorized slot only: existing normal guarded startup from START.md; if guard refuses, no MCP call. Under accepted session, run one known small read-only graph query (expect NATIVE_OK), one harmless bounded synthetic Lua return that exceeds existing value count (expect NATIVE_REFUSED_OR_FAILED and exit 1, preserved raw sentinel, no retry), and optionally a safe Python syntax-error probe (expect same failure). No asset edits. Test both successful and refusal paths without changing guard or network conditions. Runtime acceptance remains open and does not require holding the slot now.

STOP: offline scope completed; live acceptance/deployment explicitly reserved for owner. No slot acquired. No main changes.
