# GP-050 CP12 — M3 actual partial refusal and resubscription

2026-12-11 23:32 CET. Source build b10e76920b24a704d350fcbb502d15c0afcd1409; DLL 63f3c2d1b4630369633d4c424a97eae83ea0b48500112e30b80d3f02d3d08064. MP-1705 ended 23:27:25 FAIL receipt observer, all peers exit0 and ROLLBACK_PASS; no interference. Fresh census before UE launch free.

M3 256/5 PARTIAL PASS_SCOPED, runner PID52616 exit0, host46008/client34704 exit0 faults[]. Saves/inputs unchanged, slotReleased=true.
- Real NP9 Tx1 aligned frame271, digest 4533e95270406480b6e9ea73b1d0cbde8655f858167f50c9e00e72ccdbd18d17.
- Host F10 request1 base1 41 cells; actual AP GP050_M3_PARTIAL_DROP serial2 tx2 offset48. Both endpoints GP050_SUBSCRIPTION_BEGIN generation2 first_serial3. Retired serial2 fragment replay through actual receive path with unchanged new stage. Replacement packed snapshot 8840B completed serial3; Tx2 aligned frame3120, digest f21b59ca25d1e478be2ec5c87aa40b2a99519086a589ef11d1e4dc820849a7a0.
- AP F10 request2 base2 41 cells; serial4 transfer 6349B, Tx3 aligned frame3655 digest 2bed3223351982c10dd055f406d2063d9ade1368bea993c5213e7417f21aabf3. Exactly two owner successes, matching actual viewport result1 both roles and F5/WAL records f1e81abed98cf3fdb25a1053c9b3b40fe7e16a1e9b4e467fc73a678d061eba75 and 32ea9f07d90e430a567348b918b16220b75055b28bf5878f746893ad452144b5.
- Controlled client refusal/replay, not real network loss/jitter; complementary fault/profile combinations and idle same-head resubscribe not claimed. Replacement transport took ~35s after generation2 begin; do not lower time limits blindly.

Result SHA256 4daed48f0c56feef06043f911cec464413895d07a7e367da1099c648ea31512c; host d79a5491f3b91ee973f311b8c3f9572f05ce717c906f6a60af522cb77e4db18a; client e25814499aa49d102e140631f16014d5f01064e992848d235e3f0b6ee9ef9c24. Evidence D:/0 Sirro/Reports/GP-050-MAIN/CP10/20261211-GP050-D1-256-b10e76920b24-M3-PARTIAL/. No repeat of this scope.

During MP-1705: staged three-file R2 product-only historical replay delta outside project, prepared verified CP11 128/10 Tx1..3 witness (first3268/head tick622, ledger 7:11,42:11), prepared R2-product-cold.py SHA e172f4397c3112d168b268de44da99cf5fe9fe52d26ce7b65eebbdd01c68239f and A2-initial-128.py SHA 164adc8cf198c2e2beb97e3719f5bcdbdbd54f5397304a8e1cdd534cc0776452. CP12 local evidence. No R2 native or A2 runtime claim yet; no live-domain resume/authorization bypass.
