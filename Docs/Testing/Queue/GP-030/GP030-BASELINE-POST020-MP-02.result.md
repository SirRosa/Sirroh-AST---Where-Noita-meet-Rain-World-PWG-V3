# GP030-BASELINE-POST020-MP-02 — Tester04 FINAL PASS_SCOPED

DEC-034 0e9f8036a22a18ea303f3030e5dc56c84a08e34e; clarified main 4423ee9434de054ee79b6cf6490798fd5870960b. Continues previous result 9ed95792f4ac77eaa28da297ccb178105218128e (SP A3 and portable PASS, MP NOT_RUN). User explicitly requested continuation. **KEEP / CONTINUE core GP-030**. Actual existing native ordinary J3 terrain MP passed after GP020 closure. No rebuild or system fixes. Not full GP030 acceptance.

## Admission

2026-12-06 09:31–09:39 CET. Queue HEAD 9ed95792f4ac77eaa28da297ccb178105218128e, 50 prior requests/0 pending; independent preflight census 09:33:35.7787293 PROC0 exit0. Current D:/PWG INT25 f7c1220de7d91f7dd6c45e2915d57772bd7aab91, 124/124 inputs, both deployed DLL SHA256 (game 4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000; plugin 812522c383abc49ac227600984b57341ca78b45c222b3783cda8a402f078b9a8), protected saves unchanged, 297629892608 bytes free. No overlay or production changes. Previous controller bc59a1d0bbd024637bba8207d7c4e394bc396108a627c611b483b44d1471598f retained unchanged; previous compound verification command not retried. Separate variant D:/PWGT/GP030-baseline-post020-mp-02.py SHA256 e1fd3b6a84403545bb7dc06acc7de7be58de7ce2d79cf367415efe2acaa35883, 24345 bytes; only fresh run/evidence ID and obsolete response deadline removed per clarified DEC-034. Standard python -m py_compile PID27712 exit0. Normal ReMCP start_process accepted. Controller PID34756 exit0 after 278.630s. Real host PID11716, client PID13320, separate UserDirs/SaveGames and observed writer gate, no existing save copied or modified. Native map L_PWGv3_Sandbox, actual possessed BP_SirrohCharacter, authority and autonomous proxy. Prewarm 344/344 assets in 3897.627 ms. Seed847; host reset fixture -85,126, client115,126; legacy J3 (not attached), current INTTerrainCatchPilot, floor bottom2 thickness1 half gap12, 10cm cells. Existing actual lower canonical floor, not collision bypass. One F9 and one F10; normal real keyboard movement.

## Actual result

| Criterion | Result |
|---|---|
| Initial coherent field/root and MP transport | PASS: TX1 serial1 digest equal, NP receipt frame32, aligned366, authority interactive |
| Host seam crossing | PASS: x -297.9480285644531 -> +25.221494674682617 cm, z constant115.99317932128906 |
| Client seam crossing | PASS: x +115 -> -68.18096923828125 cm, z constant115.99317932128906; returned to x277.50177001953125 |
| Actual authorized removal | PASS: J3_SERVER_REMOVAL player256 local1 tx1 tick1868 nonce1 status5 request1 |
| Native support retirement | PASS: old key10, old lease and feature rejected, native key retired, no stale ground, current controls and next revision all1 |
| Replicated updated geometry and field | PASS: TX2 serial2, new digest equal, NP receipt/aligned frame1881; both geometry2, activation1873 |
| Physical consequence | PASS: host settled x25.221494674682617 z95.9931869506836, drops19.99999237060547cm; peer x277.50177001953125 z115.99317932128906, both grounded, stationary |
| Actual rendered terrain pre/post on both roles | PASS: native viewport acceptance TX1+TX2, exact archived PPM pixels independently checked |
| Runtime stability | PASS_SCOPED: both exit0, no ensure/fatal/domain faults, no NP131; no full GP020 replay |
| Performance | Snapshot only: host frame15.321798324584961ms step251.20004272460938us backlog0.38751220703125ms; client frame15.51199722290039ms step234.8013153076172us backlog3.6924171447753906ms; not benchmark or SLA |

TX1 digest c898cdcf1bc43fbd43d89048ce3509c2278815dda0abf4a7217a4036b6f600ca.
TX2 digest 5adb1b20a9b1484f0d698562be2dc2af0808ed264a3a9bff09b0823fc19ec538.
Host J2 witnesses raw lines2843/12530, support retirement12561. Client J2 witnesses3029/6998. Both 880x540 actual PPM: row354 x423,429,435 left-material (68,61,51), x447,453,459 right-material (136,91,47) all changed to (0,0,0) on TX2. Control pixels x242/300/358 and 524/582/640 retain original respective colors; direct byte inspection of all four accepted PPMs matches native samples. No claim of whole-image visual review. Startup log includes missing animation dependency PSD_SM_LocoTransitions, nonblocking for this actual terrain test; no assessment of unrelated animation systems. No post-TX2 movement/replay exercise, F5 durability/traversal/F6 scale or long endurance acceptance; those remain separate.

## Evidence and release

D:/PWG-TestResults/GP-030/GP030-BASELINE-POST020-MP-02; runtime-result.json SHA256 c786a3742564bbe03d4637b9013a6858967f54e098faf8879108b1874de8261a. Both raw log hashes independently verified:
- host-UE.log 54cb796050f59ed95fca65997c4a285885707ef2540835a40595f473e6afac40
- client-UE.log 3c13d5f958eb986a3c6646e7ab25148e17c88e6c22ba4fa14190d6e0546db76d
- host-J2-1-2.ppm e334e1b24fdb3138c7bf2a888626192fdd963eb7ec36fbfcc14166bd2cf0359a
- host-J2-2-3.ppm 03146e859d9d84be988f442589b75519a6e03d62b01a0e059bd3eaaef0b58bc8
- client-J2-1-2.ppm bf323e7a9e4e3cac14db65834bcdb08ed9512da05708b78bee03e34f3b214e43
- client-J2-2-3.ppm 4c5e579358a3cb99ec06d86a8959ccc93d24ed5a6859d63694a375f8952d441d
- Additional initial attempted captures host 831cc53229b447a0e2e22b8089aea56e0f7bf72383a0fd8315fb909e233e2036 client 4b0117c2691ffe25e8eee4798050cf2f286df13e3f476536f1455fd0d5e3ec90. Six PPMs copied and hash-verified. Original UserDir run 20261206-T04-GP030-POST020-MP-02 retained.
- Both games exit0, no remaining ready files or saves/persistence, controller result slotReleased true, protectedSavesUnchanged and inputsUnchanged true. Independent source/DLL/save/log recheck at 09:38:59.849872 124/124, DLL2/2, protected saves unchanged. Final census 09:39:01.2996152 PROC0 exit0. Free297602134016 bytes. SLOT RELEASED; no rollback needed (no overlay). 

Combined with 9ed95792: existing GP030 field, contour, publication, lifecycle, actual SP visual edit/rebase and actual MP seam/removal/render/NP alignment are operational on post-GP020 base. Recommend CONTINUE these components, selectively complete unverified production integration and scale, not rebuild them. No claim F1–F6 fully accepted. User controls architectural decision.
