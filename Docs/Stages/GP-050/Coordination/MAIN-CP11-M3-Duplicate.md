# GP-050 CP11 supplement — actual M3 duplicate

2026-12-11 23:22 CET. Source build b10e76920b24a704d350fcbb502d15c0afcd1409; same DLL and 108 source pins as R11B. Supersedes pending M3 verdict in MAIN-CP11-Resume.md.

## M3 128/10 duplicate PASS_SCOPED
Run 20261211-GP050-D1-128-b10e76920b24-M3-DUPLICATE. Runner PID33128 exit0, 133.011 s. Host27200/client50280 exit0, faults[]. Protected saves unchanged, all candidate inputs unchanged, slotReleased=true.
- Real NP9 negotiation, Tx1 aligned frame200, digest df11bf47dd9fecd48539b617085c40de48c80b1fa6adfe9a403d4d6d5f8ff62c.
- Ordinary host F10 request1 base1, 11 cells, preseal allowed. Controlled duplicate fragment serial2 Tx2 observed on AP. Tx2 aligned frame448, installed, matching digest c979171c2f4470ef0819c147dea84941096cd83322ee591ec3f170f32244eb99. Exactly one success, owner outcome and WAL match record 9479195d6de663f4c4edff6178948702313fbffc48710b3d4f69b8ebd1406c93.
- Ordinary AP F10 request2 base2, 11 cells, preseal allowed. Tx3 aligned frame924, installed, matching digest 353abb65a7f723b46be675cafeb5301964bf4d5919aedbf4c55a74fc0b77e27e. Exactly one success, owner outcome and WAL match record 8defe717baea7f3728be3fbc900f042d083edceb9789c3286c0d5ab66ef320d0. Tx3 differs from Tx2. Both peers actual viewport result1 for both mutations.
- No extra GP050_D5_SUCCESS or legacy removal. This is controlled duplicate fragment replay, not real network loss. Full M3 acceptance not yet claimed.

Result SHA256 e6ad31b50d606b31ba2b566de2efc1dde89134168c089fb6e42bca2589a55595; host log 957bcf11bd943835958b90dd106ff1485a6cb72d4827f74afd46a3c2ea6ca174; client b97ad8d038ba282d8dec4e403f02bd59c4f6b988f53cd3dac59d153f3d452ed0. Evidence root D:/0 Sirro/Reports/GP-050-MAIN/CP10/20261211-GP050-D1-128-b10e76920b24-M3-DUPLICATE/.

## Resume
Next new scope M3 partial generation/reset and retired-fragment refusal (prefer 256/5 larger multi-fragment transfer; if hook absent, mark NOT_RUN, do not claim failure of generation logic), then complementary profiles only as required. Existing prepared runners and hashes in CP11. Actual C R2 restart/recovery and D A2 authorized login remain open, B J1 capture/tail/lease prerequisite for C R4. Do not repeat R11B or M3-128-DUPLICATE. No additional long runtime started in remaining turn budget. Check fresh station census and coordinator before next launch.
