# CP259 — GP-040-A16 native integration
2026-12-08 Europe/Warsaw. Source CP258 dbcb8566e17da5d117e7f645471e49f66527931c. User returned exclusive UE/BUILD/D:/PWG. K8C may operate independently. No main merge, no base Mover/GASP/NP change.

NeoStack handoff 7016dfae0b71efc3bcdd33bf508db2b7e9847c60: vendor 6/6, isolated actual Limb IK and retarget write/read PASS_SCOPED. Producer shutdown FAIL_SCOPED, recovered persisted assets independently cold-read. No confirmed IK/RIG defect; not PWG contact/IK acceptance.

## Native integration
CP256 deployed six exact staged source blobs (CP254 f742229efcf5306bd907028dab295c0e4707586b), preimages and prior DLLs preserved CP256-preimage. CP256-deploy.py PID43564 exit0. UBT PID43488 exit0 7/7 103.69s; DLL SHA256 7c866d42159c5bfbbb67be6d1430d8a61cc557398e2ae8e5ab2785b3bc0be5a5.
CP257 81137906b8c8aeb3e766e70111219b1883ce8239 adds PWGv3.GP040.DropGraphOwnerSeam: actual original chooser rows 78/79, montage asset/root motion, J1 CAS terrain, two real native capsules, grounded contact and actual support binding, shape-backed capability profile, directed graph and LowerDropRootWitness32 with actual other-pawn obstacle inventory, no physics advance during witness. Selected fixture start clip 0.06666666666666667 s; not actual PoseSearch or human input. Mock renderer.
CP257 UBT PID39720 4/4 exit0 32.76s; UE PID44912 wrapper exit0 but formal test FAIL: Braced 4/4 root witnesses passed, Free fixture stopped at first J1 terrain install. Log SHA256 3d6d07fe9ffdfed0cd5b9004844fc0a8a7bd0ed0e2fb7e8e5afc28a450f7bbfd.
CP258 changes only isolated fixture initial height to top+86+10 cm, preserving conservative first-install guard and settling native capsules 60 ticks. Free authored Z327.784 vs Braced 328.072420, corrected initial AABB min Z248.000002 vs top240. Consistent with first-install clearance issue; no production guard relaxation. CP258-deploy.py PID40092 exit0 and CP258-preimage. UBT PID38488 4/4 exit0 33.58s. UE PID42032 exit0 and explicit Test Completed Result={Success}, 18:38:01 Warsaw.
| profile | Braced 78 | FreeHang 79 |
|---|---|---|
|128/10|left/right PASS 2/2|left/right PASS 2/2|
|256/5|left/right PASS 2/2|left/right PASS 2/2|
Eight distinct DROP_GRAPH_ACTUAL_ROOT PASS. Four J1 initial commits passed. Actual settled abs(X) 256.180267 Braced, 253.487823 Free, Z325.993256 both. C06/C17/C18 scoped graph/full-root witness; NOT actual gameplay execution, visual, or MP acceptance. CP254 hosted CI 1506/1506 3/3 separate.

## Final pin
CP259-pin.py PID14808 exit0; seven live blobs exact relative to Plugins/AST_PWGv3/Source/AST_PWGv3:
- Private/Physics2D/GP020D32/Runtime32.inl e5127dbe6f1988c439cea09e698afa651ccb20ba
- Private/WorldField/Traversal/NativeMovingTraversal32.h d10fbd36c1043be4a750dd3bbfc0f276093aca8a
- Public/Traversal/BoundFieldTraversal.h 54978900c7a05328bd23f5447070d4da7f460ab4
- Public/Traversal/LedgeCapability.h bca622cfa0689b0cd738247c6d8e728af6db5612
- Public/Traversal/LocalDropGraph.h 0a05e90bb90b74502e7a0038fa6006de1f91b46c
- Public/Traversal/MovingFeatureView.h ec34dd41de6916b75448c4b772004d354bb33bac
- Private/Traversal/NativeAstAirSelection.cpp 04e1eff56cb91cc80f3136ac7e4a86b220cb12bb
DLL SHA256 04baac7ba3b2bdb3d81ec74ad8ecbfba8a5e7e12a121aecd772fcc241ef8cf4e
Game DLL Sirroh_Reimagineg_v3 unchanged 4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000
cp258-build.log f2dc5d87b7898c0a2642524389df7eed950e5403e003b6696750879742b5c204
cp258-drop-graph-owner.log 9017a088be2ad81e0871e29544b45d0c5a5f5ca18677610c4b0b9637f3c5d68e
Protected saves PWGv2_asd and SirrohCharacter SHA256 unchanged.

## Independent C09/C10 audit
CP259-vertical-audit.py PID44712 exit0, original BPC X2 graph 32599a603cc2fd7fcba7.json SHA256 0cbc8b955bc51680b59fe1cc9485c90ea9e6edcb5ad9c18e79b66ad560c3b91b; 219 relevant nodes.
- Check Vertical Wall 280C9446 capsule R25 HH90, actor location +Z50, GetTraversalCheckInputs, Parkour tag and Check Ground Jump Surface Exist; original chooser B816F726 CHT_ParkourVerticalJumpMontages, Far input EE57F4B9 driven by comparison 77BBD5AC. Need actual near/far chooser and root envelope.
- Check Vertical Run Ledge 48E6B387 Multi Capsule R25/H35, attach socket +Z200, original offset literals 65/-25 along negated ledge normal; CheckLedgeDirection; separate success chooser 8A2453C3 CHT_ParkouVerticalJumpSuccessMontages.
- Check Narrow Passage 46F3E952 capsule R35 HH60 and Narrow tag 896A0B39; Beam Walk uses GetMovementBase 0190D998 and Beam tag 6AB2F359. Explicit semantic mapping required, not inferred from generic shape.
- C17 actual common movement settings inspected: MaxSpeed, JumpUpwardsSpeed, MaxWalkSlopeCosine, MaxStepHeight, FloorSweepDistance, Acceleration, Deceleration, GroundFriction, PerchRadiusThreshold; original mode instance accessible via UPWGv3PlanarMode::Original. Not yet captured on admitted pawn; do not use class defaults as observed values.
- C11 FObject32 has Key/HX/HZ/bBall; existing POI LocalId module-local, persistent key private. Authoritative POI-body identity binding remains open.
These findings are audit only, not implemented actions.

Next: C09/C10 original chooser/action mapping, C11 existing-owner POI identity, broader C17/C18. Actual PWG IK/contact, gameplay/MP/visual/original ingress still open. No repeated CP237 suite or NP:131 reopening. At 18:39:28 process census no UE/UBT/cl/MSBuild/ShaderCompileWorker; slot retained by A16, no pending launched test.
