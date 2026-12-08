# CP255 — GP-040-A16 / WORLD
Date: 2026-12-08, Europe/Warsaw. Continuation from CP248 a8d46b294ed70c6578e1a5500cfa5ff96aaa1627. DEC-040-025 conductor handoff checked; A16 scope and NeoStack slot reservation unchanged.

## Commits
- CP249 ab403b67964cd32f7c7383bae6e459fab6df978c: actual catalogue definition projection and shared Lower Drop/BackHop geometry evaluator in authority/AP runtime callsites.
- CP250 6733522f5c0f35de77d9c9a4f6b3f341ab155f7f: directed LocalDropGraph, stand interval/hang point, exact profile/activation, bounded source queries, explicit full-root witness callback; no cached traversal authorization, no inferred return edge, no new writer.
- CP251 58683230bcba4d0ebd73a9fb6ab27d66934532f6: graph/style regressions, actual independent J1 commit, stale edge refusal. CI run 48116566075 job147655507737 SUCCESS 890 checks.
- CP252 eeb76419fbcc374ac9ba325ed8a0e1b1a7682897: explicit feature owner dependency; strict asset/side/style identity; fresh geometry evaluation denies destroyed destination. Run48117126269 job147657455077 SUCCESS 894 checks.
- CP253 2c23d9f1cb39a932feafa8fcdf8be335b57c6877: actual existing native Box2D motor with accepted ActionState, rotating dynamic support 40/160kg, force bound, momentum, replay hash, release without double carry and real wall obstruction. Run48117265378 job147657951969 SUCCESS 1490 checks.
- CP254 f742229efcf5306bd907028dab295c0e4707586b: compare live capsule dimensions to captured catalogue shape, reject mismatch; test actual BackHop style projection. Run48117736170 job147659616474 SUCCESS 372+538+596=1506 checks, CTest 3/3.

## Evidence and limits
C12 portable motor: terminal grip error 0.00208893cm (40kg) and 0.00329782cm (160kg), angular velocity changes, release_once_replay PASS. Real colliding wall stops pawn at x=60.0101. Inputs and action definitions in the portable trial are synthetic; no actual UE montage/MP proof, no base solver/motor modifications.
C17: LowerDrop/BackHop/Hop row projection derives from actual action definitions, masks, side/style and captured dimensions. Runtime callsites for LowerDrop/BackHop updated; actual UE compile NOT_RUN. Full capability catalogue incl. locomotion/jump/vault/mantle/vertical run still open. Walk/run/sprint CDO values 165/375/585 observed previously, not measured current instance.
C18: first scoped directed stand-to-hang candidate graph for 78/79; both terrain profiles, two styles, both directions, no inferred reverse. Exact activation and owner+halo dirty closure, explicit full witness required. Actual independent J1 edit (not CP78 active-grip cutover) rejects stale edges and fresh destroyed target. All 4/4 edges dirty in small overlapping-halo fixture; unaffected locality case not yet proven. Full-root witness deliberately NOT_RUN; no confirmed traversable graph path, no POI nodes/other action edges or actual runtime graph consumer yet. Shared geometry used by existing authority/AP start gate, not graph authority.
C11 production POI identity/admission and actual moving-support gameplay remain open. No change to prior unresolved C01/CP78/NeoStack constraints. C03 separate.
No UE, UBT, MP or visual tests this turn; hosted portable CI only. No live D:/PWG modifications or main changes.

## Isolated staging
D:/0 Sirro/Reports/GP-040-A/CP254-Stage, CP254-stage.py PID44292 exit0. 11 exact file Git blobs:
```
.github/workflows/gp040-portable.yml c20fcb19de3312216ced1f9427d0e6e96a47e57d
Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Runtime32.inl e5127dbe6f1988c439cea09e698afa651ccb20ba
Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/Traversal/NativeMovingTraversal32.h d10fbd36c1043be4a750dd3bbfc0f276093aca8a
Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Traversal/BoundFieldTraversal.h 54978900c7a05328bd23f5447070d4da7f460ab4
Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Traversal/LedgeCapability.h bca622cfa0689b0cd738247c6d8e728af6db5612
Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Traversal/LocalDropGraph.h 0a05e90bb90b74502e7a0038fa6006de1f91b46c
Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Traversal/MovingFeatureView.h ec34dd41de6916b75448c4b772004d354bb33bac
Tools/GP-040/CMakeLists.txt 7fde272806cfcdfb4e15ea5ea8c115c104a0ea00
Tools/GP-040/LowerDropStyleTests.cpp 24ffa476afd0d915444cbe9722a003eb654318ce
Tools/GP-040/MovingGripAcceptanceTests.cpp 66fe5503bacdb7ec8681bdb5b915c1566254dd6f
Tools/GP-040/NativeMovingTraversalTests.cpp 295b34207d6036f5338fb99b8a8562842411cc8d
```
Next: continue independent C11/C17/C18, then after explicit slot return verify live preimages, deploy backed-up owned delta, compile UE and real input acceptance. NeoStack retains first safe window, no conflict started. TIME checkpoint, not GP040 FINAL.
