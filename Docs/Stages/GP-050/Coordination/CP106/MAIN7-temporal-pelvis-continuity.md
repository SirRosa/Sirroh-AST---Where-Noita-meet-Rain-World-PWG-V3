# CP106 — temporal pelvis continuity, integrated in SP pose bridge
CP105 measured ankle solve 2872/2872 but 15.691cm peak world pelvis motion. Initial memoryless convex distance-penalty variant worsened peak to 29.554cm; moderated variant still 15.251cm. Changed to hard native stance reach disk intersected with bounded visual pelvis XZ history, convex continuous secondary-foot cost, no stretch/root writes. 1.5cm relative-axis limit had 50 feasibility conflicts (AnimatedTrace-d, exit0 for IK only, NOT accepted); retain tested 3cm/native tick, cap elapsed allowance at 12cm on missed ticks, explicitly log infeasible continuity fallback, never fake stance. The hard constraint is stance reach. Limits are provisional measured presentation tolerances, not biomechanics acceptance.
## Final integrated build and test
UBT PID47572 exit0, 18/18, 29.67s. Final commandlet PID46180 exit0, 40 cases, 2872/2872 IK, zero ankle drift/error within report precision, 1246 native air samples, 24cm max dip, max dip change 4.818cm, max shift change 3.234cm, world pelvis peak 8.542cm (includes actual movement), 0 temporal conflicts, 3.0000cm max relative X/Z axis displacement. 2872 repeated same-native-tick evaluations also identical, explicit stale tick rejection, new plan reset, skipped tick allowance and cap verified. Test fails on any continuity conflict, relative axis >3.001cm or world pelvis >9cm. Actual PoseBridge now shares exact FFrameHistory, resets on plan identity/absence, never accumulates budget on duplicate renders, commits after valid local pose assembled, warns on constraint fallback. No runtime, actual visual readback, natural sole contact or MP acceptance yet. CP104/105 SP opt-in still only. No Mover/GASP/native physics, original asset or other project edits.
## Evidence
D:/PWG/Docs/Backups/GP050-MAIN7-CP106
UBT-CP106-e.log SHA256 5d7947eda884160d735edcb7eef5823e8ca8442116ca77cdc4ce33c31a787eb0
AnimatedTrace-final.log SHA256 5b2de5bca3db0824ddca5337695781ba7dc63cc6c6ae9ec3dffbad1ab7ed26d7
AnimatedTrace-d.log SHA256 a8a5a0960e3c8330643c77a094ce4bfa408c7df5dbfee49493b7e864a29324fd
Plugin DLL SHA256 e6d32c2e1e9cfbea25a5cc15fddd091d4f1adf5dba094a2f1db1a6a77433dbfe unchanged
Game DLL SHA256 ecda1d226939972f5ae152baae67b013b3f83c7ee344f5d19c53f59ea5dd7146
## Byte-exact verified commits
Solver.h 66d8ba2da0c4890053899a10a8c98bb81b7c7aca
Solver.cpp bf71ac7d4a4d675edcdc8817144b79f4f9c6376d
ClipTests.cpp b362fc235f786ec1d6a71402e25b5359a8f3949b
PoseBridge.cpp b63200d99c7ea5e893c6db6542a1fb8e4b2f89f2
PoseBridge.h 063033f2439569e9359ca4ea7587759d50219ba0
Next: actual isolated SP course and manual/ordinary native gameplay; retain writer admission and no ACL changes. MP V3 negotiation still pending.
