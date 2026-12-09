# CP402 — A24 native build preflight / deployment BLOCKED
2026-12-09 Warsaw. DEC-040-034, formal exclusive UE/BUILD/D:/PWG handoff received. HEAD verified CP401 6d461627a64783777c3dec66249798521770633b. CP348 source c6a21999016fd5dc7bba58ce0b4a4be50beb7858 from CP352 handoff.
- Census returned no UE/UBT/MSBuild/cl or KingdomTwoCrowns matches. Other ReMCP sessions not touched. D: 235749490688 bytes free (~219.6 GiB). No UE/build started.
- Actual plugin DLL SHA256 b047111bdc3cd426fac3816f061c2328b822fad0ff0bea72302ead603a78e0fe; Runtime32.inl SHA256 1d30a101e991dfd6d3d4e74dc62140eb2a885ba82318c3fc87764386bd082f88. Both CP348.
- GitHub comparison CP348 source→CP401: 63 commits, 27 changed production files (23 modified, 4 added), seven Tools/GP-040 files separately. Read-only git hash-object --no-filters PID46156 exit0 returned all 23 local blobs matching CP348 exactly. All four added production files absent per local directory census. **0/27 of this delta present at CP401.** This verifies the changed-file manifest, not every file in the project or binaries.
- CP360 deploy-build.ps1 was refused by PowerShell Execution Policy per A19 historical report; verbatim error not recovered. Read-only inspection confirms it included backup, writes of five actual production files and native Build.bat invocation; CP360 folder contains Stage and .ps1 only, no Preimage or build.log. Assignment explicitly forbids repeating/reconstructing operation or changing protections. No alternative deployment invoked. CP401 includes the same five paths; cannot accept stale CP348 as CP401 or claim a new isolated build resolves actual deployment.
- Resume condition: a verified, authorized deployment of the pinned current production source through the user's normal approved process without circumventing existing refusal or changing protections. Validate preimages/manifest and exact candidate before full UHT/UBT; then real MP 128/10 then 256/5. No PASS claimed.
- C11 independent source fact: local legacy APOIGenerator::RestoreVisibleMapStates validates unique LocalId then binds InstanceId/LocalId (lines 186–208); UPOIStateComponent stores private PersistentKey; generator header explicitly states local/SP only. Sirroh_Reimagineg_v3.Build.cs lacks AST_PWGv3 module dependency; those legacy sources are not present on candidate branch. Existing moving POI component uses legacy Mover/Chaos and pointer-based presentation, not an independent native owner ledger. Do not equate this with NP10 authored Body pilot, derive permission from geometry, or introduce a second writer. A real POI integration requires an explicit owner-side export/registration from the actual source, not a synthetic wire fixture; preserve legacy and validate on real candidate. C11/C12 and all required live criteria remain open.
- No D:/PWG edits, no policy changes, no K8C/GP050. No repeat of prior portable test suites.

## Exact production delta (read-only verification)
Paths relative to Plugins/AST_PWGv3/Source/AST_PWGv3. Git blob SHA-1 (not SHA256). Local = CP348 column; ABSENT verified. This is a manifest, not an executable deployment procedure.

| Path | Local / CP348 blob | CP401 blob |
|---|---|---|
| Private/PWGv3SandboxGameMode.cpp | 7e36b39240457e0d92a74f3ed493828659cc734e | a4687965b4d2f5c7af0ad8d2704c0dcf80e7c98e |
| Private/Physics2D/GP020D32/NativeCatchMotor32.h | 9c85172bd92351fbeace8a3ae2a552c72ff751c5 | 750cdbee6e6a32f4667e10236fdafe67972b26a2 |
| Private/Physics2D/GP020D32/Runtime32.inl | db6db900cc0549a1fa4cebecce82271d8ba23fde | 0d88f2d8bebd80d5af27bb525529d5860bccd7ee |
| Private/Physics2D/GP020D32/World32.h | cef1513c117d00b899466c275d75767bd9d46a1b | b2c556b45620428cf5cd7aec33552e316cbd6599 |
| Private/Physics2D/GP020Terrain/J3AuthorityUE.h | f5827044f7e06ffb5c659c58ac5841b2916482e9 | 908a9c2cbe0b469b445e3a2de5f4b3134732d04c |
| Private/Physics2D/GP020Terrain/J3ClientDomain32.h | 83488e7facd58a2ef8ffbe5f460c363bbdf808d4 | 0d9dfb9c29565df8d52487805b525d865103d92f |
| Private/Physics2D/GP020Terrain/J3CutoverReceipt32.h | 54c1744dcad8cf310cd2c20a8fbfd020386a075e | f684f06314c6de71ca349e3ab026d61e6fb3377c |
| Private/Physics2D/GP020Terrain/J3ExactReceipt32.h | a0255a344631f289dff505011ee9ead11bc670e7 | 200003c9e5cd00be1cc74168b40587f01faf7748 |
| Private/Physics2D/GP020Terrain/J3FixedProfile32.h | 7bb0e320d527fdf782ff53051187f5eacfe543cf | c4cf3d6eeb5a439410079e9659832662ba2520b9 |
| Private/Physics2D/GP020Terrain/J3GripCutover32.h | ab3d7572ec7c376c238b116e4bc2feb1837885a6 | 2ab505cda97908fba0400bcd6087358f4892f7a0 |
| Private/Physics2D/GP020Terrain/J3NPCompact32.h | 98a7a0689ac4fac5613da0e8eb86f669d741185d | b73a345b1a14d7991cf5c296ed4dbcfa00beb5a9 |
| Private/Physics2D/GP020Terrain/J3NativeObjectSpawn32.h | ABSENT | 1d140bf2f997ffd1958e14eddf4478d5389c8395 |
| Private/Physics2D/GP020Terrain/J3ReplicaDomain32.h | 014ff4b2522e19381d207f13a7b3fb0992e42fe6 | 441c658915801519432048d98a4c4cb9448d6539 |
| Private/Physics2D/GP020Terrain/J3ReplicaUE.h | 16fe0d70caf1e23444e3d11886e7f2347f8651d0 | 7f48c48d63657775e25790e419063bff982a12ae |
| Private/Physics2D/GP020Terrain/J3TraversalDependency32.h | db4be6076c123932d6f7f03c4c7455bf59755f95 | 5524832363541fe9a8b820cdc8c01b37dfac2ec8 |
| Private/Physics2D/GP020Terrain/JointBoundary32.h | 1aa1f4a5cea64aaf091247f8d48d4615dc9c1776 | 0a205bb81b364bada8dbbe500ac0af61f44f3f60 |
| Private/Physics2D/GP020Topology/AuthorityReceipt32.h | fb51c025a5dcd17ee31a985ca5fd5bf6d31b8bd7 | c5064a67ff0605ac3b39bd004a6a6f71b2802fa8 |
| Private/Physics2D/GP020Topology/JointedSeed32.h | a17f59973105a90d65ed6a4f97f55e111d9236ab | 117b75aa4f5cfd7abf4b9e94a2413aa2e5fcdba6 |
| Private/Physics2D/GP020Wire/TopologyWire32.h | 310e3c29af639d21513e95a8aa05d06aadf5e064 | 033661fdd829af34340b8e7a17a0771e1c56f32d |
| Private/Physics2D/PWGv3DynamicPlayground.cpp | 8a85e52a48bad0a9af87a4ef018be00b085586e3 | d32dc82a500a5c240bee98c134040e2547e2c3f7 |
| Private/Physics2D/PWGv3DynamicPlayground.h | 6435b5a8dfe3880f77c8f4a93a6774a7ce134eb9 | 2990d12746425188d71fc5d12dd0f7b3af4a1e4e |
| Private/Physics2D/PWGv3PlanarMode.cpp | ba06bcf4924f287dde8691a12f3bbc094da169e1 | 685b9c4d90d9ef95b18bfb8bf2997144207af688 |
| Private/WorldField/Traversal/NativeCatchGraph32.h | ABSENT | cd1b6ab499680dfee174233439857007b948055c |
| Private/WorldField/Traversal/NativeDependencyAdmission32.h | ABSENT | 6e73b29e58f3472dc62fc01698d63cf502c15dfb |
| Private/WorldField/Traversal/NativeMovingTraversal32.h | d10fbd36c1043be4a750dd3bbfc0f276093aca8a | 7a29859399ac7e5222b37738a41592774467dcd1 |
| Private/WorldField/Traversal/NativeObjectInventory32.h | ABSENT | 042d49e913bfc8397c0cdf542827f88ea6173b8d |
| Public/Traversal/LocalDropGraph.h | 0a05e90bb90b74502e7a0038fa6006de1f91b46c | 97ed76e6017fcc900172930f9490a355d4e992da |
