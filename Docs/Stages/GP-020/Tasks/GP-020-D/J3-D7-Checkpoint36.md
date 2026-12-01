# GP-020-D7 CP36 — WIP_NATIVE_GUARD / CI_PENDING / UE_NOT_RUN

Continues verified CP35 (195/195 Linux and Windows). Source aedf9474e5145edc6dcbcb865375906574515543 adds an admission-time native possession pin to FPawn32 and validates it at PumpJ3, JointInteractive, J3 removal, authority registry capture, Mover Resolve and StepDomain. Legacy RequestJointRemoval explicitly refuses J3 to keep its ledger as sole mutation authority. PendingRetire still skips departed actors before domain step; no live actor required for exact logout. Non-J3 behavior unchanged. Existing wire/fixed roster/login denial retained; no authenticated provider implemented. Candidate UE code not compiled.

Exact source for next review: 309cebb4bc3d6f3482a9cfdd32da92afe4ee0ee3 (workflow additionally watches Runtime32.inl). Actual run 46640266268 IN_PROGRESS at checkpoint; portable tests do not compile UE. Do not mark accepted until original exact-source CI verified. Overlay manifest J3-D7-Checkpoint36-SourceOverlayManifest.json committed 90471ae3807b2a1dea9691b0e5be282858392f5a. All old CP31 60 source/baseline pins verified against complete Git trees; 12 plugin paths changed vs R02, including four added files; resulting 64 overlay paths and exact C baseline blobs verified. No local work, no queue write or Tester grant.

Resume: inspect exact run 46640266268, update manifest portableTestedSource only on success; verify current Tester queue; then prepare exact source pinned focused UE compile and ordinary fixed-roster possession validation request, no repeat of accepted CUTOVER R02, no post-activation reconnect. Follow TESTER.md and resource gate. CP35 authenticated provider and logical roster protocol boundaries remain. RIG and PENDULUM integration hazards recorded CP35. No merge or shared/engine/assets changes.

Checkpoint at end of response interval; D7 retains sole writer ownership. No context-exhaustion claim.

Final queue reread: Tester Active.md now B004_NATIVE_RUNNING, RIG R03 / DRAGREF R02 on isolated C baseline, supervisor PID16276 and UE PID14980 as recorded by Tester (not independently observed locally). Exclusive slot HELD; do not interrupt, reuse or expand that grant. CP36 manifest reread confirms 64 unique paths, blob 820beab93a526d7e9aae2a74aa60f13a20906f64. Exact CI still in progress at last read.

Final CI API read: run 46640266268 COMPLETED SUCCESS, exact head 309cebb4bc3d6f3482a9cfdd32da92afe4ee0ee3, updated 11:51:14Z. Job logs still to be checked for precise assertion counts before manifest acceptance/Tester publication. No UE verification implied.
