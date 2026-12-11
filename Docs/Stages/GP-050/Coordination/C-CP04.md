# GP-050-C CP04 — R2 actual R07 journal crash matrix

Input: C CP03 9853ae2877f4fa0e6356d0183d80349f0f5fa752, MAIN D5/R07 product scoped runtime source 461934c45eb347cd8cf7e846fe75d3f4a2c50587, build f6a8a56acba11baef9032b3b3e841233780cf0a609e24cbfe8d48ecb913e9856. Verified MAIN R07 runtime-result.json status D5_RUNTIME_PRODUCT_SCOPED, slotReleased=true. R1 F5 headers on C and integrated MAIN 9aede1e6 match except unrelated ICommitGate::productViewport default. Source R07 actual journal at D:/PWGT/20261211-GP050-D1-256-461934c45eb3-R07/F5-Isolated/TerrainJournal. Twelve committed files copied into D:/GP050C/Tools/GP050/out/r2-r07-input and each SHA256 verified against original. Only isolated copies used in tests. No UE/BUILD acquisition.

## R2 matrix — actual F5 records from product D5, isolated portable process tests
RunR2RecoveryTests.cmd <isolated copied R07 journal>; MSVC C++20 /W4 /WX /O2; runner spawns fresh processes and requires crash child EXIT 77 (std::_Exit in actual existing F5 fault callback, no normal teardown) then new recovery EXIT 0. First compile errors in test-only symbol name (CRT access) and SceneMode include fixed; production source unchanged. Final runner EXIT 0. Input bytes unchanged. Trusted external record/root hashes pinned from R07 host publication log and Tx4 actual owner outcome; initial snapshot reconstructed from externally pinned initial record, fixed trusted world/config/registry, exact initial root; canonical decoder verifies every record and marker and recomputes ledger. No claim independent regeneration of original authored geometry.

| Fault boundary | Recovered head | Result |
| --- | --- | --- |
| BeforePrepare | Tx3 | old head, no tail, same authenticated scope may retry once; exact Tx4 |
| PartialRecord | Tx3 | incomplete uncommitted tail repaired, one retry |
| AfterPrepare | Tx3 | complete uncommitted record repaired, one retry |
| AfterCommit | Tx4 | missing manifest reconstructed, no repeat |
| AfterManifest | Tx4 | no repeat |
| After F5 owner observePublished / before ACK | Tx4 | no repeat |
| After F5 owner observePublished + independently written test ACK witness | Tx4 | no rollback, no repeat |
| Corrupt committed Tx2 | denied | recover/abort/finishCheckpoint all Corrupt; Tx4 files preserved |

All seven recoveries verify exact final Tx4 root/record/ledger, request metadata, highwater=3, exact duplicate append returns original receipt; changed payload Conflict, no Tx5 files. Restored sequence watermark rejects ten replay attempts (Expired from bounded adapter if details not restored). Product R07 cost=0, no claim of nonzero paid gameplay economy. Post-publication fault points use actual DurableOwner observePublished portable seam, not a game/native process crash or actual RPC ACK; external test witness is separately persisted with encodeWitnessV2. R2 native product acceptance still open until exact published outcome/recovery integration; developing the read-only recovered outcome adapter and portable joint recovery check. R3 fresh NP/epoch not part of this test.
