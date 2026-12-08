# CP01 deployment receipt — INSTALLED / PASS_OFFLINE

2026-12-08. User-authorized one-file deployment, pinned source commit 839a907c2f68b56cad19801adde559b1e79544ec.
Target: D:/0 Sirro/ATI-H1-20261201/Deployment/neostack_native.py
Preflight ReMCP 40564 exit 0: no active native client, UE or build; three hashes matched. Existing verifier matched GitHub pinned source.
Preinstall tests ReMCP 36924 exit 0: 8/8 PASS.
Deployment ReMCP 39472 exit 0: two fresh process censuses, no UE/build/GP-040 Python or native client, ATI active.lock absent. Verified exclusive one-file backup, staged exact candidate, Windows ReplaceFileW with no ignore flags, verified installed hash. No main, D:/PWG, vendor plugin, companion, config, network/security or UE/build change.
Rollback: D:/0 Sirro/Reports/GP-040-NEOSTACK-CP01/neostack_native.py.pre-CP01-839a907c.bak
Rollback/preimage SHA256: 65dfddb61e0bbb27631f6172f22e257d4558ab40090f3b747dc326cb02c4604f
Installed and candidate SHA256: 241831c8300af3db8af2160a56c77efd3f1cfbbc2ac7d4761398699dc765ed3f
Companion unchanged SHA256: a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e
First postinstall wrapper erroneously ran zero tests (39472); its PASS label is invalid for testing. Corrected independent explicit suite using rollback preimage and actual installed bytes: python -B "D:/0 Sirro/Reports/GP-040-NEOSTACK-CP01/verify_installed.py", ReMCP 10676 exit 0, 8/8 PASS (0.016s), all hashes verified before and after. Local postinstall-test.log. Do not rerun deployment script. No real ATI import, socket or editor call.
Live UE acceptance: NOT_RUN, reserved for separately authorized owner. Rollback per pinned handoff: verify installed and backup hashes, no active client, restore only original file and verify preimage.
