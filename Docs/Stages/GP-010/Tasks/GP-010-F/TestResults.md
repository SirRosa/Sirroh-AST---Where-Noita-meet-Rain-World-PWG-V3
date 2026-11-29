# GP-010-F1 test evidence

| Scope | Status | Evidence |
|---|---|---|
| C++17 core, validation, deterministic seed/scenario, distinct geometry, authority, ordering, rollback and reentrancy | PASS_SCOPED | Actions 46220056313, exact a51def8af11f6c7d34a2829b5d1729965bfc5a48; Linux job 141212502208 / Windows 141212502389; each TOTAL 1475 PASS, CTest 1/1. Direct job logs read. |
| Extended offline C++17 plus real D codec round-trip of F marker/scenario/position | PASS_SCOPED | Actions 46220660119, exact 33ba4224df045e24843867d68bf70ea5ae3b7a97; Linux 141214335206 / Windows 141214335282; each TOTAL 1484 PASS, CTest 1/1. Direct logs read. No UE, no storage runtime. |
| Manifest integrity + full offline rerun | PASS_SCOPED | Actions 46220918088 on e27177038ad7c46e2f4779d143461177e4c2d3fa: Ubuntu job 141215190098, Windows 141215190301. Direct logs both MANIFEST PASS 13, TOTAL 1484 PASS, CTest 1/1. Evidence-only follow-up does not alter tested files. |
| F-01 native UBT/UHT/UI, F-02 physical reset/seed, F-03 MP denial, F-04 real stable resource counts | NOT_RUN | Reserved F2; no UE slot or local operations. |
| D2 native save/load callback, actual writer evidence, B2/T06 and v2/production regression | NOT_RUN | D2/F2/E and independent G. |
 
1475/1484 are assertion counts in one CTest, not separate test executables. Offline transaction hooks are mocks; actual native adapter and HUD not compiled by these tests. No fake runtime proof.
