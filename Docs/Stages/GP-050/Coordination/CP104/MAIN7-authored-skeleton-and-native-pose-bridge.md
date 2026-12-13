# CP104 — authored skeleton and native pose bridge

## Verified results
- Initial Unreal automation startup failed before test (PID42416, TNotNull). Replaced startup method with dedicated read-only PWGStepPose commandlet. Initial actual skeleton run PID18600: 68/80; 12 failures in stance transfer at 30/40 cm.
- Corrected pelvis constraint: planted leg controls pelvis dip; swing leg follows feasible bounded reach and lift. Frozen per-foot world lateral coordinate and rotation. No stretching, atomic failure, no partial pose writes.
- Final commandlet PID49752 exit 0: GP050_DRAGON_DIRECT_POSE 80/80 maxError=0.0000 maxDip=15.360; GP050_POSE_COMMANDLET_RESULT PASS. Actual authored UEFN reference skeleton, both directions, both source legs. Assertions cover stance position, rotation, lateral anchor, limb length, unreachable target. This is not a live animated or physical sole contact test.
- UBT A PID52168 6/6 PASS 121.65 s; final UBT PID45528 exit 0, 130/130 PASS 264.23 s.

## Integrated experimental SP path
Explicit Development opt-in -PWGv3GP050ContinuousStepSP enables continuous native World32; rejects MP/J3/attached/native pendulum/R3/R4. No default-path change. Read-only owner sample checks game thread, possession/generation, epoch, actual completed frame, native root vs Mover/actor pose, geometry keys. No fake floor or movement state.
Existing SirrohPoseBridge final visual sink composes direct DragonIK leg correction with existing hand layer, only on valid sample, outside combat pose and old Control Rig mode 2. Source stance leg selected from actual initial foot distances, stable per plan. Frozen reference lateral position and orientation, bounded swing, atomic local pose composition. Existing basic authored pose remains input; this is not yet a replacement of whole locomotion graph.
No vendor, Mover, GASP, or authored asset modification. No new gameplay launched or MP protocol enabled.
Read-only authored graph inspection PID39364 exit 0, 222 nodes: Update_States macro Update State Values CDD3F65C4EB2FF595B1EACB24233A169; CurrentState, LastFrameState, RecentState, TimeInState and LastStateTime connections confirmed. NewState producer not exposed in extracted links: must inspect property access before changing graph. Actual DDCVar.FootPlacementMode and a.AnimNode.FootPlacement.Enable found.

## Remaining
Live SP native owner + visual sink timing/pose acceptance, authored presentation state during supported step without falsifying physics grounding, full foot sole contact and momentum quality, explicit versioned MP negotiation and live local/remote test. CP103 offline V3 codec not production MP. No test-ready launcher. Do not reuse CP100 launcher for this build.

## Evidence
D:/PWG/Docs/Backups/GP050-MAIN7-CP104
DragonPose-cmd.log SHA256 1c47c381b56663949dd28da2515cfe014f5fe5030cd0a214a9dfd658cb72c62c
DragonPose-final.log SHA256 ba8087fe63247c5fb5e01d9ff307d3cf309061013142d85124ce6a550b6f4fbf
UBT-CP104-a.log SHA256 39c9916e84a0c9782527c2c0fe6e02ec4cc2b6c8dd627db983d25fba7559740d
UBT-CP104-b.log SHA256 25b805c6e04b0914c11230355aa2a9b4afeeefe41ad5d8db1385e6fe5a66f116
Plugin DLL SHA256 e6d32c2e1e9cfbea25a5cc15fddd091d4f1adf5dba094a2f1db1a6a77433dbfe
Game DLL SHA256 cce2531b35ae321486a0b264594b8c1fde430e1a6476d8fe527e39169fa40f03
locomotion-mode.json SHA256 79b9abe061263f632fe6a5feabeb9a28d40383dfb515aaf5e982cf5dcb90fcf8
CP103 binaries and touched preimages preserved locally.

## Verified commits (exact local bytes)
Commandlet.h 0ae0e3945e52d49963ebacd61e3f9b81422440c9
Commandlet.cpp d34235ad44e07eb5633dbf2a7269be7664ce654f
Solver.h c069a33637554e0e842e476679733a683ce5aeb7
Solver.cpp 58dd84c93bace4d6d849f0ab774357092bf7cbe9
Runtime32.inl 76acb9e2c9d96c1ae0da1081d771d9f1bc0c6293
DynamicPlayground.cpp f4467cd210a5294570727f9ee0dd939d53cacebc
DynamicPlayground.h b2feb2afd1f6b40bd79899db884f0e7d4eb25334
ContinuousStepPresentation.h 155c2c201bbe8dbc50d8e59bdb51da36107c42eb
Build.cs 457e5801a7d866a570588318c17690dd2cc0dd3e
PoseBridge.cpp fcb37b4b6d5585c778c2160563dedf9d376ded3d
PoseBridge.h 9a20ce8c7a38fa053ad693222b2b57a093497369
Build.cs and PoseBridge.h were absent on branch, added exact local changed files.
STOP TIME: start 11:38:12 UTC; graph final inspection 11:53:31 UTC.
