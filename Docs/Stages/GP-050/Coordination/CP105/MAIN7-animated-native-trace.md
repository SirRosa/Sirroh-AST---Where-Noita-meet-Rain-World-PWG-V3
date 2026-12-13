# CP105 — actual native path + authored locomotion, SP presentation experiment

Returned to GP-050 only. CP104 game and solver preimages preserved under D:/PWG/Docs/Backups/GP050-MAIN7-CP105. No changes to Mover, AST parkour, vendor DragonIK, map assets, saves, ACL, native physics or production MP. No K2CI operations after the owner correction.

## Actual verification
Native trace PID30016 exit0: 40 traversals, 1436 real World32 samples, 1246 samples without native capsule ground; 10/20/30/40 cm ascents and descents, narrow cell and shallow depression, both directions, 120/300 cm/s. Exact admitted source/target anchors, stance state, root/velocity per tick. No position correction. New Tools/GP-050/ContinuousWalkPoseTrace.cpp.
Unreal commandlet uses actual authored UEFN M_Relaxed_Walk_Loop_F (4.1s) and Run counterpart (2.9s); caches 128 poses and detects adjacent opposite-leg midstance (walk spans 16/16, run 16/15 samples), rather than half an entire multi-cycle asset. Preserves root and upper body local motion, modifies pelvis and nine lower-body joint locals. Both possible source legs tested against every actual trace sample. Initial PID12136 exit1: 2836/2872, max dip change 17.294cm. New bounded visual pelvis XZ search (dip<=24cm, horizontal shift<=12cm, exact stance hard constraint, no stretch) and actual transfer progress rather than assumed .45. PID43112 exit0 2872/2872, max dip change 7.142cm intermediate. Final PID51944 exit0 2872/2872, zero measured stance ankle error/drift, 24cm max dip; max dip delta8.269, horizontal correction delta12, measured world pelvis displacement15.691cm. This latter result is NOT natural-motion acceptance. Need eliminate pelvis discontinuity, not merely keep feet anchored. Ankle measurement does not attest physical sole or toe clearance.
Experimental SP PoseBridge now loads cached authored walk/run, chooses actual speed at plan start, keeps source leg and exact transfer phase, replaces complete sampled pelvis/leg locals before explicit direct IK, checks actual final visual bone readback after RefreshBoneTransforms. Existing hands/combat preservation; Control Rig mode2 excluded. No default-path or network activation. Source AnimBP upper-body may still be falling; visual transition and live read timing NOT_RUN.

## Builds and evidence
UBT A PID42572 exit0 6/6 112.23s; B PID33236 exit0 7/7 7.47s; C PID52084 exit0 18/18 30.21s; D PID51016 exit0 4/4 6.26s (peak diagnostic only).
native-pose-trace.csv SHA256 525f5b3566bc311e5a531280564ac9e36368684d853d0d9c1e26740858e23ea6
AnimatedTrace-a.log 7c1137e6f270f8f4807605c6b80b45a727ac2cec68eb2e257db1cf0d38726e3a
AnimatedTrace-b.log 93160d5b1dc44ca291c5deb37a0da94db960448fed225751b7ec26a2c60a8e11
AnimatedTrace-final.log eeb45853b5b055554348d39a72757d32fdd08e4acdef3e7e31a892a5440d557a
UBT-CP105-c.log 8956464a37dcb0b0f7a9b185538f906e5c5772ee0001ba400c0cb51c09b683fc
UBT-CP105-d.log 81401b3bd21c9b20df10f6bfd221d13916356ae6dfda15abd54e5828faa81891
plugin DLL e6d32c2e1e9cfbea25a5cc15fddd091d4f1adf5dba094a2f1db1a6a77433dbfe unchanged; game DLL final diagnostic 641f64a38c679478bf620196e3c64d8685f084bc1d1f399edbd52869ba26b281.

## Verified commits (byte-exact readback)
Trace e8111bf439bcb7c43004fbc3409d533090e7c332; Clip.h 7dad504a76a29c9140e8ee820a42f73ee7a4f182; Clip.cpp 4c470c73671eef2bd1deeed7d67c865b90fb6a8f; ClipTests final diagnostic bb54b9494645fb725fa24cbe05133b46ea9e40bf; Commandlet ba7007c92c465c4d2c69d32425a5477988f3ce28; Solver.h 6cf4d3d2bfd16c441b8c8c6f25a9c2a7a57761af; Solver.cpp 20afbb6c93fe3a111b80ada7987eca586e7dceea; PoseBridge.cpp 85de8a217d6e48ec26af403253df63a69df8b9de; PoseBridge.h c8c7eee2e35c231cd8087768526e239757c33f53.
Next: use actual peak diagnostics, temporal bounded pelvis feasibility/continuous transition with strict world-pelvis delta criterion; test actual selection (walk/run chosen by measured speed), exact sole/ball contact and no slide; prepare isolated SP 128/10 canonical course and actual manual/native test, then MP. No new gameplay-ready launcher. No heavy gameplay run. CP103 MP codec remains offline-only.

Final peak diagnostic PID4220 exit0, 2872/2872 IK, log SHA256 567021bee5e8419a9a08161dc68d7a7a56fdfcf6da40b131afb8afcdd056a620. Root cause of remaining jerk isolated: soft secondary-foot penalty in discrete pelvis optimizer jumps from shift0 to +/-12cm with same stance (case12/28 tick160, progress0.1309; descent20cm run300, dip4.749->9.720, world pelvis15.691cm). Case7 tick268 same stance shift12->0. Not a native root teleport. Replace discontinuous penalty with continuous feasible temporal offset/constraint solution; do not relax exact stance. STOP TIME, observed interval 12:12:58–12:27:42 UTC plus final evidence/commit.
