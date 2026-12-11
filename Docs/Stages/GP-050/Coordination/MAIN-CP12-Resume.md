# GP-050 MAIN CP12 resume — 2026-12-11 23:37 CET

## Accepted scoped new runtime
M3 256/5 PARTIAL PASS_SCOPED on CP11 build b10e76920b24a704d350fcbb502d15c0afcd1409. See MAIN-CP12-M3-Partial.md commit 753b4ccb5791a3419e2702bf0bba24670e43f924. Do not repeat this or M3-128-DUPLICATE. Both controlled drop/resubscribe and duplicate exercised on actual UE, not true network loss/jitter; remaining complementary profiles as required, idle same-head resubscribe still unwired. R11B/D6 accepted scope unchanged.

MP-1705 ended 23:27:25 FAIL receipt observer, ROLLBACK_PASS, all 3 Kingdom peers exit0. No interference. Subsequent separate Kingdom trial occupied station from 23:34:33; at 23:37:16 PIDs45592/44352/33428, no UE/BUILD. No new UE launch or build while occupied. Do not stop or interfere. Exact new trial owner not verified.

## R2 source candidate, not deployed/compiled
Source commit e0c168464b57ecd2202866955dfc3c581aa1c9f1, verified branch HEAD at 23:37. New pure F5ProductColdReceipt.h decodes explicit local first,budget,canonical-v2-witness hex via existing decodeWitnessV2. F5NativeAdapterUE adds product parser; Runtime32 permits only historical clean product NP9 replay (no F5Resume, Developer, new gameplay, or NP10). Original v1 parser and path preserved. Verify recovered request count, exact final receipt and zero observed flush/rename metrics, log generalized ledger by stable IDs. No claim historical request reauthorization, crash repair in real UE, fresh R3 activation, or native live recovery. C's prior portable crash/recovery proofs remain scoped.

Actual physical project:
- Public/WorldField/Persistence/F5ProductColdReceipt.h present b032d7c11498503f33cf8abd087303f3b8b78001, only local added file before deployment aborted on git update-index requiring --add.
- Private/WorldField/Persistence/F5NativeAdapterUE.h still f46b5c4d29cd2d4a13672bbb3d694c2dda5152ee; target 384f2b111bd3ad8b56fc1ebefcc3b569049f1bd7.
- Private/Physics2D/GP020D32/Runtime32.inl still 490d64bd3c621eb63bf72530c8e571f51cc0a61e; target 8c8403f11df795011944b748f05d434ba092338b.
- Tools/GP-050/F5ProductColdReceiptTests.cpp not deployed; target 14de68bd5c5591072b42076dabf48be4a05abf20.
- Previous DLL 63f3c2d1b4630369633d4c424a97eae83ea0b48500112e30b80d3f02d3d08064 backed up exactly, previous two source preimages verified. No PDB. No new compilation. Source candidate committed from isolated stage after census detected Kingdom, no other project writes. Do not run original apply-R2.py again.

Local CP12 D:/0 Sirro/Reports/GP-050-MAIN/CP12:
- R2-source-pin.json (source, pre/post, actual physical, staging), R2-stage/, preimages/.
- deploy-staged-R2.py SHA256 97eee6027d3c6d95054002b26929fce5141d536451931acb46dbdbdd54c962b9. Checks actual slot twice and exact remote tree/physical pins/backup; applies only missing exact target. Syntax PASS, not executed.
- run-R2-parser.cmd (compile inside D:/PWG, actual CP11 witness and malformed marker/profile/ledger tests), then existing CP10/invoke-build.cmd with output redirected to CP12/build-R2.log, wait exit0. pin-R2-build.py SHA a116c3721c7dc9d402874c4f58e67a93ee18069f46b6af9cd074e94a98628217 writes verified build-R2-pins.json + UTF8 log only after actual successful UBT. Syntax PASS.
- R2-replay-witness.json: actual accepted CP11 128/10 Tx1..3, first3268, head tick622, request high2, canonical ledger7:11,42:11. All nine original record/commit/manifest files hash/seal verified, root and record independently matched actual acknowledged owner receipts and per-mutation cell counts. First parser attempt had envelope offsets wrong, corrected to actual canonical record format (next root112:144, tick offset72); rerun exit0. Original archive unchanged. Replay runner R2-product-cold.py SHA e172f4397c3112d168b268de44da99cf5fe9fe52d26ce7b65eebbdd01c68239f copies only these nine files into fresh isolated F5 root, verifies exact historical commits and no active NP/gameplay, checks archive+copy hashes. Syntax PASS only.
- After slot free and exact R2 deployment/parser/UBT PASS, launch:
  python "D:/0 Sirro/Reports/GP-050-MAIN/CP12/R2-product-cold.py" 128 e0c168464b57ecd2202866955dfc3c581aa1c9f1 "D:/0 Sirro/Reports/GP-050-MAIN/CP12/build-R2-pins.json" "D:/0 Sirro/Reports/GP-050-MAIN/CP12/build-R2-utf8.log" d895686545c38f2fd8054e07cf009b58f8905996a21526810df8c38867c1f0b3
  If source adjusted, use actual new pin, no blind replay. Do not claim actual crash/restart without real evidence.
- A2-initial-128.py SHA 164adc8cf198c2e2beb97e3719f5bcdbdbd54f5397304a8e1cdd534cc0776452. Starts host-only D2 reset then reads actual server scope and generates one local restricted test JoinNew grant, real AP travel, checks single prelogin reserve/attach/publish and exact NP9 initial alignment. No post-attach reset. May expose actual initial spawn/quarantine compatibility gap; diagnose, do not bypass.
- A2-negative-128.py SHA 525d90bb26484b0f29c63f808c9530b753812b3f4e4440bf065a2f0c75d1391b. Same five runner args followed by missing / wrong-profile / expired / revoked; fresh host per case, real refusal, no reservation/attach/publish. Syntax checked only. Grant selectors remain local, no raw grant logs in GitHub. Positive/negatives NOT_RUN. Developer initial remains NP9 only; real live-domain A2/J1/J2/J3/J4 still open.

B/C/D branch pins unchanged 5aaab2d2/c326536a/aaf07a99, C R4 waits real J1 lease; source integration of earlier deliveries compiled CP11. Remaining task after R2/A2: real R3 mapping and J1/J2 live-domain barrier, then reconnect/late join. No Mover/GASP changes. Do not repeat scoped evidence. Next slot must be coordinated after active Kingdom trial finishes and actual census/rollback verified. TIME checkpoint; no own runtime/build active.
