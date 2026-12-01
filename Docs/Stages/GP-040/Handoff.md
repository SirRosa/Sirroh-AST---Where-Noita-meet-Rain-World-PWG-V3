# GP-040 handoff — T2 native boundary WIP
Read GP-040-DetailedPlan.md, GP-040-Progress.md and [NativeBoundary](NativeBoundary.md). Branch work/gp-040-astra.
## Latest delivery
NativeWarpTargets.h/.cpp + NativeWarpTargetsTests.cpp and private MotionWarping Build.cs dependency. New code is **NOT_COMPILED / NOT_RUN**, not connected to gameplay. User requested immediate save/stop at reported8% remaining quota.
The helper publishes real MotionWarping targets from verified tickets with bounded anchors, leases, stale-callback protection, coherent coordinates, conflict rejection and owned cleanup. It does NOT implement action dispatch, root-motion cancellation, D5 hook, selection or rollback montage.
Read NativeBoundary for exact current asset hashes, graph nodes exposing RPC/timer hazards, and concrete native split patch. Do not invoke Find Air Montage or Check Parkour Drop from replay. Don't add another writer of platform motion/detach velocity.
## Verified earlier work
Plan ea3c2788e469cfe720128e4fe7172de177a4e9e3 was published/read back BEFORE implementation.
Portable ticket tested code09ff23c1c0ad1b5a414b8cb69c73518e186bd9b7: CI46593496896, Windows and Linux45checks each PASS, Linux ASan/UBSan, logs142456834247/142456834558. Unchanged in this continuation. No rerun required just because native WIP was added.
## Next executable step
1. Fresh current process/source/hash check. Prepare scoped reversible staging/backup; user authorizes local work, do not request slot again merely due old instructions. Preserve J3 and existing live modifications. Apply only owned new paths plus targeted MotionWarping dependency, never whole newer J3 Build.cs.
2. Build correct UE5.8.1 and run PWGv3.GP040.NativeWarpTargets + NativeAirGrabSchema; inspect actual results, fix failures. Current native code may contain compile/API issues until this is done.
3. Implement opt-in native selection/simulation/presentation split from NativeBoundary, then actual single-action gameplay and destruction/correction. No query expansion before this proof.
## State and recovery
No local code changed, no build/UE started, no persistent lock/slot/session. Read-only PowerShell sessions finished. No local restore required. Main and J3 untouched.
Backup backup/gp040-before-native-boundary preserves1e60162657a7a87b456c2076af5741c9ac2cf593. Earlier backups before-ticket/before-evidence retained. Native files and documentation are saved in the current branch commit; obtain its exact SHA from git/ref or final report.
User's latest direction: stop now and close reports; no automatic continuation.
