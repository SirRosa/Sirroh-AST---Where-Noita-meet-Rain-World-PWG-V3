# GP-040-A16 CP268–269 — Vertical Start integration
Date: 2026-12-08, Europe/Warsaw. Branch: work/gp-040-a.
Baseline: CP265 723952af7913b37013cbaa995d15506a7931599f.
## Changes
- CP266 1bad89c41399341771b128116beeacb3bd617d2a: exact canonical wall front parameter, trusted 84/85 supported-only catalogue, existing J3 dependency.
- CP267 5f6ffd14e0eead452f6875107317cd47da8ba7d0: shared authority/AP owner, original negative ordinary ledge query fallback, current terrain/other capsule/ground checks, fixed-frame owner, native contacts, existing deferred jump and ACK. No new writer or RPC.
- CP268: deployed eight verified blobs to D:/PWG. Backups CP268-preimage and CP268-Stage in D:/0 Sirro/Reports/GP-040-A. UBT PID 45456 exited 0, 18/18 actions, Result Succeeded, 91.73 seconds (cp268-build.log). DLL SHA256 0c94c0501dddf7910c90173b6d8993e0075ceeee34de873dc0400ae643f8739f.
- CP269 ce24c6e486ff6600ab12e78d5f555bb06554384b: isolated native J1 Near (85) owner execution fixture, both sides and resolutions, including scheduled lead, per-tick accepted frames and actual return. Authored montage fixture selection, NOT live PoseSearch/MP acceptance. Source deployed and verified blob 43c034adf34656d8a7719ce5306502afb78752fe; CP269-preimage has CP267 source and binary.
## Verification
CP267 production build PASS; CP269 build PID 37376 started, result pending at 19:13:20. Do not mark the new owner physical test PASS without actual log. Previously proved root and chooser tests are not rerun as substitutes.
Protected saves SHA256 unchanged: PWGv2_asd E968AF6AD68A9F5034CE86FC8128ED8950174387FDD8866BC458C1627B831D68; SirrohCharacter 7855E71D5B468F8F9841AD297B6AF23779D55EB1511FC1E8E0D32DE5FFAE1513.
## Remaining
C09 not complete: physical Near/Far acceptance, successful 86/87 transfer, actual CheckParkour input and MP/visual. Current source deliberately does not claim successful successor; conservative denial on unavailable/obstructed ground and unknown ordinary ledge. Existing 30 tick lead rechecks exact source; Far may become Near and be denied. No protected Mover/GASP/NP edits, no main merge. UE/BUILD retained exclusively by A16; do not launch competing build/test.

## 19:14 update
CP269 build PID 37376 exited 0, 4/4 actions, 27.46 seconds, Result Succeeded. DLL SHA256 DD4AE5E41C997C7E82973B718155FD3AA933112596D823228AF5BA74B90951C5. Actual test PWGv3.GP040.VerticalStartOwner launched PID 43176 (cp269-vertical-owner.log); process running at startup. Next read that PID/log before any new build. No result claimed. Slot occupied by A16 test.
