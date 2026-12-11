# GP-050 MAIN CP11 — integrated runtime D6

2026-12-11. Branch `work/gp-050-main`. Source build commit `b10e76920b24a704d350fcbb502d15c0afcd1409`.

## Integrated compilation
CP10 initial UBT exit 6 (221.19 s): incomplete GrantRegistry/Ticket types, WinSDK near/far macro leakage, value returned from void aligned callback. Fixed narrowly in three files; no admission/ownership relaxation. R03 UBT exit 0, 6/6 in 66.07 s. DLL SHA256 `63f3c2d1b4630369633d4c424a97eae83ea0b48500112e30b80d3f02d3d08064`; game DLL unchanged `4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000`. 108 source pins in build-R11-pins.json. Existing ShowcaseUE C4305 warnings. CP10 backups retained.

## D6 actual 256/5 native Mantle + distant terrain destruction
R11: actual NP10/F5 initial Tx1, 40/160/60kg bodies, AP Mantle on body5, bilateral attached with IK. F10 rejected reason 9 Occluded; no Tx2. Host x=-500 exactly 5cm cell edge; likely conservative supercover hits adjacent solid. Do not classify R11 as mutation PASS. Result SHA256 ab430fa1fba7a84f13d04c43b3596915916d217723842bc49a4580cc3b86cf85.

R11B: identical binary/source, only fixture start x=-497 (AP -297), no validator bypass. Runner SHA256 fa2b311364a3cfd1d1fb6176bbb7b4febdfd440146ce233694190b35a812418c. Actual AP input D+Space; host actual F10. Exit0 D6_RUNTIME_NATIVE_RETAIN_SCOPED. Host/client PID35784/41132 exit0 faults[]. Protected saves and inputs unchanged.
- Tx1 NP10 aligned frame379; digest 060e3421d445bd6ac8f8b8795a877f23fffbacad11211fcae4cb46b593828506.
- Mantle player257 sequence1 on 60kg body5, host attached tick548, client551, phase1, IK valid.
- Request1 base1 raster41 cells, one material, product1, preseal allowed. Native grip cutover active1 tick671 Tx2 and cutover pin frame671.
- Same player257/body5 actual native authority motor tick675; visual sequence1/body5/IK valid after cutover, host tick671/701/732/762/792.
- Tx2 digest 4359eeb1044ccbd97a0efd5dd9739b53ab1846d6e46c1ab84a17eac564515520; client aligned frame924; installed Tx2. Both viewport validators result1 removed1. No manual image review claimed.
- Request1 success Tx2; F5 record cc5a77e2ec7ebae093c94807cfdfb293d2326c753f4f3b287ca6d7024565cb19 root 7cb9e219530aa1d455110bb488df6e637bc68e8fab341959cbc96d7d41fd1fb5.
- R11B result SHA256 83815dfd024f4927f62b2d20bc10470c34458845f9dc58d0fe6c9758e49dde5c. Host log 4828033aa3c4f6e798df4a3ba097389e52b4f98a583efdce7ba6a2992b42ac6e; client 4fb16e5d3f6e2312229a57fc70fe46e0b3ad6eee0f73300e4f9c8611cbba7dd6.
- Scope only: retain on distant destruction. No claim of AP continuously driving through publication wait; AP catches up at frame924, action lifetime remains bounded. No new full D6 matrix acceptance.

Evidence root D:/0 Sirro/Reports/GP-050-MAIN/CP10/; R11 and R11B directories named 20261211-GP050-D1-256-b10e76920b24-R11[B]. Both trial processes exited normally and released slot.

## M3 follow-up
Four isolated harnesses prepared from R07 ordinary mutation flow, two fresh mutations each, no repeated old dedup matrix. Hashes:
- M3-128-PARTIAL.py e5d464af511f27ef9444ddc4c1b974c3b06f0cb710d5def78b7a5d9f3a6fe9ef
- M3-128-DUPLICATE.py 4873fe01aeb854e00a689b14bd9ade0a6ed500a41b9fb44ed89abffccf770c8d
- M3-256-PARTIAL.py 580585bc8735bc60ebac6aeb43d0aaf83dcaa0995be11b01ea0fbe40f85c5ea1
- M3-256-DUPLICATE.py 452067aed48ba192902868696fc1288ba0c1fa8bfb242b26ae5ac04b4af0885d

Controlled refusal/replay or exact duplicate, not actual network packet loss. 128 DUP launched after R11B slot release, runner PID33128; no verdict yet at this checkpoint. Check actual result before repeat. Other three not run. C R2 real restart / recovery and D A2 actual authorized login remain open. Keep A2 NP9-only gate until its own scope proved. B J1 capture/tail/lease dependency for C R4 still open. Do not repeat R07/R09/R10B or R11B accepted scope. No Mover/GASP changes.
