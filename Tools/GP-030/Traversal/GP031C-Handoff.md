# GP-031-C — native standing support / traversal handoff

Status: BLOCKER for integrated acceptance; independent native fixture PASS_SCOPED.
Base: f96b560ae833afd8f3c81fef7008de7e0a64fdd8. Date: 2026-12-06.
Adapter: 584b4336939aad94d4e04ef1ffa94d9c01c7b547.
Final fixture test source: b9cfae1da050a53f35cd91b639bbc578e8c15c33.

## Delivered
Read-only NativeStandingSupport32.h under Private/WorldField/Traversal. Real native ground contact, actual standing capsule dimensions, exact current JointRuntime feature resolution; client local seed + actual contact + local binding and exact canonical endpoints/ghosts. BoundLease weak handle, full FeatureKey, geometry stamp, frame, epoch, halo, origin and descriptor checks. Reject old/foreign lease, wrong frame, missing/underived cells; no fallback to current geometry. Capsule-cell clearance is TERRAIN ONLY (not dynamic bodies), bounded and negative-coordinate safe. Any lease replacement conservatively invalidates handles. No second runtime solver, history owner, new wire format, mutation, parkour or animation.

## Evidence (isolated D:/GP031C/Traversal; current D:/PWG headers read-only)
MSVC /std:c++20 /EHsc /MD /W4 /WX /O2, actual Box2D-3.2.0 Win64 library. Final fixture process 30428 exit 0:
```
StandingSupportFixtureTests.cpp
profile=128/10 client local native contact + exact history + clearance PASS
profile=256/5 client local native contact + exact history + clearance PASS
PASS 172 checks; standalone native Box2D, prepared fixture activation; NOT host joint/UE MP acceptance
```
Fixture uses real prepared canonical field and actual FrozenDomain stepping/restoring. Test-only activation envelope and cloned lease identity; does not prove wire round-trip or host CAS. Tests include negative seam, blocked/clear/unknown, wrong revision, stale descriptors, foreign lease, missing native binding, exact history restore. Actual post-edit invalidation test is in StandingSupportTests.cpp but was NOT reached.

Integrated standalone attempt (process 33360, exit 1):
```
profile=128 first=0 committed=1
FAIL line 68 runtime.step(clock.nextNative(),events).stepped
```
Initial CAS succeeded but subsequent step failed; root cause not isolated. Fixture test first attempted wire encode on uncommitted prepared activation and was refused, so deliberately decoupled it; no wire PASS claim.

## Shared contract decisions for A
1. Local TerrainBoundary32.h cellsSafeFor uses legacy MaxCells=512*1024; a 256/5 profile has >=9*65536 resident cells even with one owner, 16*65536 in this fixture. JointBoundary32::plan uses that function. Reconcile cap with validated activeSet/limits in the shared owner; do not bypass admission. 256 host integrated test not reached.
2. Investigate integrated 128 step failure in standalone fixture before interpreting native host acceptance. Re-run both integrated profiles, actual removal, snapshot encode/decode, and MP.
3. Call hostCurrent on current authoritative domain thread. ClientCurrent requires existing FReplica Interactive/Bound/Gameplay/Ground and a trusted local binding callback; expose narrow forwarding through ClientDomain/ReplicaDomain/FReplica to FrozenDomain::binding with existing roster/NP/install gates, or invoke clientView from existing gated client owner. Never accept remote key claims or unconditional true. Integration not performed (A owns).
4. For historical queries existing owner must supply exact lease and restore exact tick; unavailable geometry returns NeedResync. No retained geometry owner added. Dynamic clearance, cross-revision restore, network transport and UE MP not proven.
5. Native tests must be run by Tester04 in exclusive UE/BUILD slot. This work only used standalone MSVC in D:/GP031C; no writes to D:/PWG, no UE process, no common branch changes.

## Reproduce standalone
Copy adapter and selected test .cpp to isolated D: directory (or use -I adapter directory); run from that directory with TEMP/TMP on D:. Use existing VS vcvars64.bat. Set SRC to D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3 and BOX to D:/PWG/Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0. 
```bat
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"%SRC%/Public" /I"%SRC%/Private" /I"%BOX%/include" StandingSupportFixtureTests.cpp "%BOX%/lib/Win64/box2d.lib" /Fe:StandingSupportFixtureTests.exe /Fo:StandingSupportFixtureTests.obj
StandingSupportFixtureTests.exe
```
Use StandingSupportTests.cpp for integrated probe (currently failing).
