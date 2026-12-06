# Evidence ledger — audit checkpoint

Snapshot: 2026-12-06. Repo main 36d1d6469b57dac3955889baeab32c17a8c9738f; actual deployed GP-020 INT25 manifest candidate f7c1220de7d91f7dd6c45e2915d57772bd7aab91. Status: ANALYSIS CHECKPOINT, not stage acceptance. See 09-Evidence.md for provenance. No project/plan changes or new tests. Labels: VERIFIED = observed directly by analyst; REPORTED = pinned original report, not rerun; INFERENCE = source-based interpretation; OPEN = no sufficient proof. The user has declared GP-020 completed; prior test scope is not silently enlarged.

## Directly verified by this analyst
- GitHub repository accessible, public, pull/push; main 36d1d6469b57dac3955889baeab32c17a8c9738f tree da2596fc59add293562e2cdbf9ea6cc3287507bd; commit title GP020 final integrated target manifest and scoped technical delivery. Main final manifest GP-020/INT01/GP020-final-INT25-manifest.json: candidate f7c1220de7d91f7dd6c45e2915d57772bd7aab91; integration 1a993beb119f766510c89e6aee146ce894fd90f2.
- ReMCP: local D:/PWG root no .git observed in listing; actual 112 plugin .h/.cpp/.inl/.cs blob hashes. Comparing recursive trees: main 13 exact /12 different /87 absent; INT branch 25d32431b393f426c7d8b4d68400bd528e81e31a same 13/12/87; earlier final be2f896... same; A 25/19/68; B,C each28/16/68; D42/50/20. Trees returned truncated=false. Counts limited to local plugin text files, not entire project. Source code sampled at paths/symbols in 04.
- Local candidateInputs 124/124 SHA256 verified against preserved INT25-PWG-deployment.json; final manifest reports same candidate and 124/124. Current DLL SHA256 plugin 812522c383abc49ac227600984b57341ca78b45c222b3783cda8a402f078b9a8; game 4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000. Archived INT25 result SHA256 1a50efc5df910e10441507ef825a024951458943ddc8459385509282110eea36; INT26 5275d60e2b378ce980de7febadfd403585a9db1d0685874717461ef0aceb711f — both rehashed exact.
- Current local native source Runtime32.inl L761–798 host-only attached anchor loss + legacy gate; J3AuthorityUE L337–392 measured serialized pacing; FJ1Backend fixed128/2 and NoCollision; JointRuntime32 verifiedGeometry_ L300; FReplica Interactive L149. Local CP114 three blob hashes differ from historical generated R07. B F5Journal, C Query, A F6 fixture/preview source fetched at pinned branch heads and absent in local tree.
## Pinned branches (actual refs fetched)
| Branch | Head |
|---|---|
| main | 36d1d6469b57dac3955889baeab32c17a8c9738f |
| work/gp-026-int | 25d32431b393f426c7d8b4d68400bd528e81e31a |
| work/gp-030-astra | 550196c2b1057936b61b853d2c3e215b4a6430fd |
| work/gp-030-a | 3e32537a4d4ea06cbeb6b6143121d7a89363024c |
| work/gp-030-b-f5 | 874fbd34594161dfeffda614d25c730d93e1c1af |
| work/gp-030-c-traversal | a1defd4dd025ed6ecc95a9e83a7df44a3fc6f70d |
| work/gp-030-gp020-f23 | ac191e7facf3d3a5a2d3bbcc4bce1ae82c7dac6a |
CP127 report 3ad4731be31c4d8de6bb2afd395a15d2acb78a02, code 7fe344c78260799cc992f16fe82015997efe3aa5; DEC033 2588f2cae2b8a83ff61b5b906d351fc9f6ae420e. Candidate not common deployed.
## Earlier reported/independently accepted evidence (not newly rerun or newly re-read raw logs)
GP-030-Progress.md at main, DEC019–033, GP030-F6-RuntimePackage.md. CI exact refs and scope:
| Stage | Tested/source / run | Result |
|---|---|---|
| Astra core | 3449442cc98779117e146f3368ee2e437c0a0210 /46540812527 | dual OS24515 PASS portable |
| A1 | abb61b36925f016399caa290a07cbb4a645294f1 /46552086280 | dual OS24600, 55 CSV rows, 10 expected budget rejects |
| A2 | 83aed9261739c715e7b6934febe11178279db688 /46554435025 | dual OS24790; cave derive median1.3169/5.3062ms 128/256; seam edit1.3777/5.5351ms; unequal area |
| A3 | a172a796b4c59b4be4c7bda943f5a6ee5aa24560 /20261201-A3-04 | UBT16/16,45 PASS,5 captures, restoration scoped |
| J1-A | 74e37c63a05d8307047d6c354f75801699c4bc3f /46576078601 | 57707 per OS |
| combined J1 | e87cea4da82803aac95e2c7e5373766b9f21c6d9 /46576970440 |23+21 per OS, portable render mock, 13 imported |
| J2 | f6a7a073589d60eefe339cd407c67f72a24b93fc | actual bidirectional seam, old support rejection, viewport and fall scoped; real AST action absent |
| J3-A | 66a129c45363342f0e5e15543d284a193ddb9efb /46592734921 |57803 incl96 J3 each OS |
| F6 offline | d5e1fcf000d1cc093a638a8c07b3ea76c479c444 /46610282852 |16762974 assertions each OS,48 samples |
| F6 R01 | a64956cc3e43dc5b821f8ff28e0c26c5bb4d5e23 B015/B016 |16/16 actual build,24/24 SP,48 PNG/600 pixel checks, CAS/worker/RHI/GPU missing |
| F5 B |24f86da6c16f88de3f2985e653af4060149fc209 /46674284183|dual OS subprocess fault/recovery; portable only |
| C F2/F3 |704a39010bb48e86610090a67999f4af7913465c /46675020676|485/485 each, query only |
| C gate |aaeebb6da5f70ceff95f400556abe0a9ccad4537 /47053042400|41/41 each, support loss & NP gate, resolver then missing |
| CP112 |63d7750d2a00687200dd8ebdb2ddb1406d7e359e /47085750749|37/37 each; C independent 22f07110/47099482884 61/61 each |
| CP114 |3136c283ac63b0ed12db99a541fb6e2b769f8c8c /47115807677|51/51 each; 83/83 generated rows,3 changed headers |
| CP114 consumer |737cbaf56e18263aa64aee76be9993ba5fcd3f48 /47121519908|4/4 each, exact GatePending/OwnerRejected/GeometryOnly/wrong descriptor |
| DEC025 B/A/C |47170609503 /47171237959 /47171674515|8/19/40 per OS, data-only |
| B actual portable head |ae64f8c45ab016e16df18ac4909fb80071aee3f6 /47176472004|Ubuntu2/2, actual tx2 intact MATCH_ACKNOWLEDGED vs constructed tx1 prefix ACKNOWLEDGED_HEAD_LOST, not physical storage loss or native |
| A2 R02 dry run |1251ac441a7dba99bfe8aafa8d7f6b26337cd06b /47209144106|22/22 each, symbolic args not executable; 1600x900 nominal projection vs 880 rejected |
CP114 generated exact blob pins: J3ClientDomain32.h 3a6c05a9ec03635343364645560b7de80fb79770; J3ReplicaDomain32.h fa80aa5c03f547bf63a8515b8feeef4f488ffd2b; J3ReplicaUE.h f7ec46a323c5cd603e8944723694d632779d2d45. Local hashes see 04. CP127 receiver blob 05837505adf0e983d972fc441fdb5292d0a5b36e, MappingABI.h b793b6607a9437f9f1427b749c823a0b818f4f01, manifest f68ea6ab5436bcf1b97c83390f4434f0b0f41e13; compiler/native Windows mapping NOT_RUN.
## GP020 final evidence
Final manifest priorEvidence: ordinary SPMP 08fe197d32e1c0933ae9a2745d681a0f818e1d79; terrain replay 4d78f56e559986b4d7ce60e02fa956113025f67d; reset ab1d6f9e3b2f72379cff4de44bce14895c413bec; host rig b062cf2aac475d33b19b3113d18239062aa1c0d2; client rig 0ca6d9dce1a30241ff812b31a3076b23f75045a8; role save e230ba55a510b51bd5d1fe881a87c0a862c52be3; anchor loss/logout dd04e1dd47625f099d0a2bb6fd97e555e2725b65; visual 153c7eed64e24a9cd2ef9645aab14fd17d35a4f3; cache runtime b5bfd66abb28f8a06a2837cc300b0866263e90f3; INT26 final verification 25d32431b393f426c7d8b4d68400bd528e81e31a. Reports GP-020/INT01/INT22-visual-result.md, INT25-cache-runtime-result.md, INT26-endurance-result.md, INT25-performance-checkpoint.md. Final 124 inputs and DLL hashes independently rechecked; previous individual proof statements remain REPORTED. INT25/26 raw result identity verified, not full per-event/pixel reanalysis yet.
## Limitations
No new runtime/test/CI rerun, no original full raw logs read in this checkpoint, no independent pixel review. No full coverage of legacy BP/assets or all source lines; targeted current native code inspection and hash inventory, not complete semantic audit. Full per-requirement proof missing where marked partial. CP127 generated dependency archive not yet validated. Local reports folder created as requested (separate from existing Raporty). Public branch contains authored technical reports only; no protected asset, save, private raw log or secret publication. Chat rename not verified; direct tool for current conversation title not established. No Work/Codex execution.


## Local handoff package verification (2026-12-06)

- `Sources/Local-INT25/Plugins/AST_PWGv3/Source/AST_PWGv3/`: 112 source files copied from deployed PWG; byte-for-byte SHA-256 comparison of every original and copy returned 112/112, zero mismatches.
- `Sources/GitHub/`: 69 selected pinned text files cached (Main 14, Astra 6, A 14, B 12, C 15, CP127 8); recomputed Git blob SHA-1 against pinned tree entries, 69/69 match. `source-index.json` indexes 162 candidate files, each with ref/path/blob SHA and localPresent flag. Missing entries are references, not copied content. CP114 manifest remains referenced at D pin, not locally cached. The attempted bulk materialization exceeded the connector call limit; targeted batches recovered priority sources. This is a selected handoff, not a full clone of every branch.
- `Sources/Local-Evidence/`: original deployment/build manifests, selected INT25/INT26 runners, INT22/25/26 result JSON, INT26 sample/event/role data and four INT22 PNGs. INT25 and INT26 copied raw results match previously verified SHA-256, respectively 1a50efc5df910e10441507ef825a024951458943ddc8459385509282110eea36 and 5275d60e2b378ce980de7febadfd403585a9db1d0685874717461ef0aceb711f. INT25 raw JSON confirms CACHE_MP_PASS_SCOPED, slot released, protected saves unchanged, TX2 frame 2972 geometry 36, digest as reported. No new run or screenshot adjudication.
- CP127 actual receiver source independently inspected: reads two Ready slots, independently hashes via Windows CNG BCrypt, checks TX1/TX2 identity/byte payload, canonical decode/re-encode and MIN fixture, rereads unchanged published bytes. Its Windows build/runtime still unproven; fixed fixture is not general terrain acceptance.
- Scope limitation: historical CI and prior proof reports are pinned, but not every individual job log was re-read; complete legacy AST Blueprint internals, full archived generated dependency reconstruction, and all GP040/050 local material were not independently audited. Do not mark the entire analytical task FINAL. A subsequent analysis pass should close those gaps before declaring exhaustive coverage. The user may use this checkpoint for compaction while preserving these qualifications.
- GitHub change scope: the first verified commit 05ac3802b6cfb2e0530d1cc23a2362a4c5a94bd6 adds exactly the nine report files and nothing else relative to main. Sources remain local only. No project code or governing plan modified.

## Aktualizacja końcowa — 2026-12-06 (po Tester04)

**FINAL analytical scope — aktualizacja zastępuje wcześniejszy checkpoint i jego zalecenie odroczenia FINAL.** Bezpośrednio zweryfikowano nowe drzewo main 4423ee94 (not truncated): 112/112 Git blobs z dotychczasowej kopii Local-INT25, niezależnie 124/124 Git blobs ze ścieżek lokalnego manifestu INT25 w D:/PWG, zero różnic. 124/124 SHA256 wejść i 2/2 DLL dodatkowo potwierdza Tester04. Przeczytano oba przypięte raporty 9ed95792 i b58e7d97; nie ponawiano testów. Lokalny pakiet rozszerzony o 84/84 zweryfikowane kopie (40 GP040, 5 AST-X2, 22 Tester04, 4 native, 13 GitHub), index 162→246 wierszy (stare wpisy referenced-only nadal nie są kopiami). SHA256 runtime-result MP c786a3742564bbe03d4637b9013a6858967f54e098faf8879108b1874de8261a. 4/4 live asset oraz 4/4 export X2 zgodne; w pakiecie tylko lokalne eksporty, nie assety. CP114 report/prepare/CP112 prepare/R07 manifest/resolver skopiowane dokładnie; nie rekonstruowano wygenerowanych nagłówków. CP127 pozostał statyczny, bez native kompilacji, nie jest blokerem wyboru architektury. Lokalny GP040 a4e3ff0a zabezpieczony (kod, patch/bundle i istotne dokumenty), cztery bazowe nagłówki fa3f40ec identyczne z INT25. Nie potwierdzono każdej animacji/graph ani full F5/F6/040/050; to zakres przyszłej implementacji i odbioru, nie brak materiału koniecznego do rozpoczęcia GP030. Nie rozstrzygano przydziału Astry, nie zmieniono PWG/main ani aktywnych procesów. 12 jest końcowym raportem kompatybilności.
