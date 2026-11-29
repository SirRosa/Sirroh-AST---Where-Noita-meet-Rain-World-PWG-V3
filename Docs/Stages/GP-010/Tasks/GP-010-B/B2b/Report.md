# GP-010-B2b — PREPROBE checkpoint

**PASS_SCOPED_PREPROBE — all five fresh actual native probes. LIVE NOT_AUTHORIZED / NOT_RUN.**

Base 76f535a71be41f01ca7dc79b0258efb01f04b583; B2a d963ee63d8a477b2d521a873597bed5b01a91f84; E1 0f729003d68d3afcf89095ea4d01c8dfa91058bd; native source 463bb7e7f622392f0c9e5766e6c8c577e1f9f880; exact DLL 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d. No new build, native changes, production config changes, backup access, gameplay launch, supervisor reservation or desktop/input takeover. No self-issued approval. Branch created from exact main. Main unchanged.

## Evidence
- Initial actual candidate 40/40 SHA256+bytes, exact DLL, engine 5.8.1 CL56057345, 3/3 production saves matched E1 reviewed baseline, no UE process, ports 17787–17789 clear and all three run directories absent. Local isolated Python 3.12.10 x64 + Pillow 13.0.0 reused. System Python lacks Pillow; no install performed. Strict preprobe is E1 local preprobe_e1_strict.py with exact manifest SHA; staged as preprobe_e1.py alongside exact historical B1 core/win and F2 probe. All dependencies verified in each run, no historical probe reused.
- Fresh external checkout of B2a exact delivery, stage.py manifest verification 9/9 and 8 Python files staged externally. No changes to existing harness or parser. Actual strict E1 commandlet runs all five roles sequentially, all exit0, actual 2206B each. Each isolated SaveGames empty after real save/load/payload/delete, generated Intermediate archived and 6/6 hashes matched per role. B root only roles/<role>/<attempt>/Saved, no reparse/consumed artifact. Exact unmodified B2a probe_records PASS 5/5, private root paths and verified/result/sample hashes in Manifest.json. TCP+UDP exclusive loopback bind confirmed all three ports after probe. Raw data stays private.

| Run | Role:attempt | UE PID | Exit | Bytes | Parser |
|---|---|---:|---:|---:|---|
| 20261129-GP010B2b-SP-E01 | standalone:1 | 10472 | 0 | 2206 | PASS |
| 20261129-GP010B2b-SP-P01 | standalone:1 | 27336 | 0 | 2206 | PASS |
| 20261129-GP010B2b-MP-P01 | host:1 | 7700 | 0 | 2206 | PASS |
| 20261129-GP010B2b-MP-P01 | client:1 | 27604 | 0 | 2206 | PASS |
| 20261129-GP010B2b-MP-P01 | client:2 | 18772 | 0 | 2206 | PASS |

- Additional read-only isolated headless IMC audit (not a sixth SaveGame probe; separate sibling GP-010-E/mapping-audit/isolated). Actual PID4116 exit0, current IMC_Sandbox 37 entries and IMC_AST 10 entries (FKey key_name and export_text); A/D/W/S map IA_Move, SpaceBar maps IA_Jump and IA_Traverse, LeftMouseButton maps IA_Takedown and IA_Attack. Current native controller binds F8 via InputKey and consumes LeftMouseButton while panel open (PWGv3SandboxGameMode.cpp:446,472; source commit pinned above). C2 historical W/S physical negative bypass evidence is scoped, not new runtime evidence. Keep exact requested ordered bindings, no extra keys. The Kismet display-name call did not resolve via Python; actual FKey names/export_text did. Both IMC asset hashes rechecked; propose adding IMCs to protected_paths, not changing 40-file build contract. Mapping audit result and index refs in Manifest.json.
- Final actual candidate 40/40, saves 3/3, 105/105 indexed preprobe artifacts rehashed, 18 mapping artifacts indexed; final audit exit0, UE idle, Windows work area 1920x1080, free project volume 132761063424 B. No visible game, desktop not taken; no keys sent. Raw synthetic saves, logs, mapping records and private baselines remain in sibling evidence; do not copy any to GitHub. All planned role roots remain fresh and unused by supervisor.

## Approval gate
ProposedConfigs.json contains non-runnable exact common fields and three run overlays, including 40 pinned build hashes, protected paths, ordered bindings and preprobe references. Conductor only issues private proof/hash per run after independent review and explicitly allocates live slot. Do not run supervisor until that happens. No claim for runtime, native writers during live, share-delete live, focus, HUD, persistence, reconnect, measurement or benchmark. BUG-GP010-04/06 remain open. No Progress/Bugs changes, no GP-020. UE slot released for conductor review. Next: independently verify evidence then exact separate approvals. Recheck candidate, process inventory, ports, protection and unused roots before visible launch; follow desktop notification protocol.
