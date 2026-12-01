# GP-020-PENDULUM-H-COMPILE-5bfd78d985de-R01 — B013
STATE: COMPLETE / PASS_SCOPED (BUILD_ONLY)
TESTER: PWG v3 — Tester 02
REQUEST_BLOB: 9f8fecfa3f80b12b5140f60e91b09e87dfd02c7b
SOURCE: 5bfd78d985dec9782e994b78d6be884f4bf34895
MANIFEST: bddd6e0b3ed0998fd6e0d278ee6fe3cfa5ce66c5 / 903acd5f3d3541a2d2c6fd8595c8b352bb1dc779
AUTHORITY: AGENTS §25 / DEC-022 compile-only; exclusive Tester slot after B012 release, no desktop/runtime activation.
- HC01 STATIC/PREFLIGHT: PASS. UE5.8.1 CL56057345, exact C/B009 baseline, 69/69 source blobs (65 B009 + 4 H2), complete Git trees, absence/dependency checks, protected baseline and fresh process/resource census verified; exact Box2D pin 178495ba35695aefe9c321e569d2277f06db3b90. Original CI jobs 142740196246/142740197111 exact source 87/87 each.
- HC02 BUILD_ONLY: PASS. UBT Win64 Development Editor exit 0, 19/19 actions, 60.32s UBT. Actual [2/19] Compile [x64] GP020HybridPendulumPresentation.cpp [NoUba], actual PWGV3_WITH_BOX2D32=1, link [18/19], not compiled out. Object 1248594 bytes SHA256 6cc264e355e9e3ffdd1431f74a47f44c719a73ef0517fb089208670be10139e9; rsp a833758754c345537c1a84ef4a46fefa1bf79b194c74133b1d8fafa0cef2ee6c; definitions f20b7304aeb8648189864f59abcf01c66c57e05a4ec46e798fd0b39237ed7b4a; DLL 84bdc4329db53d343c0dbcfe499af6f7cee32bb2fb545f46f7d8336f5cf97a9a.
- HC03 RESTORE: PASS. C66/SAVE3/SHARED6, metadata705, native/dirs/protected checks exact; C DLL b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690 restored. Candidate-only paths removed, census EMPTY, supervisor 22904 exit 0. Slot released. No production changes.
EVIDENCE: local Saved/ChatGPT/PWGv3/GP-020/20261201-TESTER02-B013-HybridCompile; B013_RECEIPT; SHA256 manifest cdfaccd39cb3c43c875fe612ce912b146d91f1e0d97f4314d818d0c0eabb4fab, build log cd207e26fdf76db8d2ea7436e8899ea8697ff2a3708da737db1baacf12f63c86, restoration da0d2ce47b1654352f752f6688919c05053f0dbd8c624c0820cd23dd752776c3, protected c4d85f666b429ce5ea97d21cb9327de44896507df8571aa4de05651f4020a82b. No resource abort; minimum headroom 25974091776, physical 16845639680 bytes.
LIMITS: actual native presentation, gameplay, AST, MP, integrated F01-F09 NOT_RUN. No functional or production acceptance. No runtime or login performed.
