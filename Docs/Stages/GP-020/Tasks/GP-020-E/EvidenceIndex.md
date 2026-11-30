# Evidence index — GP-020-E iteration 1
Source root: local PPT Content/PhysicsPlatformerToolkit/ProjectContent/. All raw graphs/exports remain in private %TEMP%/GP020E-20261130-PPT. No third-party graph dump in GitHub.
Method: inspect.py validated UE5 package tables, export bounds, owning pin records and reciprocal cross-node GUID/index links; props.py decoded tagged property streams; summarize.py and pindef.py for selected traces/defaults. Existing uasset_read tolerant output rejected (invalid export sizes/indices). Static only, not engine verification.
 
| Asset (relative to ProjectContent) | SHA256 | Evidence |
|---|---|---|
| Character/BP_PhysicsCharacter_SideScroller.uasset | 31cc1324c1985d19e18810d54b0aea8e7b7d0a3446f2fc2078842b38ca95c515 | 911 exports; 2382 pin records; 740 reciprocal cross-node links. CDO export4, capsule7, PC_FeetSphere870, PC_Grab871, FeetSphere905; Walk/Stand, GrabObject/UngrabObject, CanGrabObject, HorizAirControl, Jump traced. |
| PM_MovementSpherePhysicalMaterial (material object) | 751a005c9b714d6f39e4a684552400fc873695a10b25a583111b269bdd3e70cd | friction4 static4 Max; restitution0 Min |
| PM_CharacterCapsulePhysicalMaterial (material object) | bb99d42e7b66e85ed6860a53b0dc233843ca643f9577fc7d858cc905affb856a | friction0.2 Min; restitution0 Min |
| Character/Blueprints/ST_SideScroller/ST_Movement/BP_STT_OG_PP_AttemptToGrab.uasset | 93cc22263ce9e8def8477b94ae5af97195cea4a31a885c8e5fd33f9ff653fda0 | 15 exports 17 pins 3 reciprocal links; enter -> FinishTask(CanGrabObject) |
| same directory BP_STT_OG_PP_PushPulling.uasset | 6bc9dbb7b0007e74b9a2acc4951a0b5efb96ae12f645b3e4ce9023621cf678ae | 22 exports 43 pins 11 reciprocal; enter GrabObject or FinishTask, tick WalkOrStand, exit UngrabObject |
| same directory BP_STT_Walking.uasset | 1516a67fa1891001e9385b7a2e0995af9904c68d71fce2a55deea6ee75d1185f | 18 exports 24 pins 8 reciprocal; tick TurnTowardFacingDir then WalkOrStand, exit Stand |
| ST_Movement.uasset | be89e01e2592ab372fb38e1cd983392cd335887ac71eb3c2cc5966da10aedd10 | exports24-35 state hierarchy; transition arrays pending |
| Assets/Chain/Blueprints/BP_VariableChain.uasset | 0e22945d2f738bd2cd4b89c37cce589f8ac19710098e42ddee7ee299e5f3dc20 | 216 exports 562 pins 242 reciprocal; topology analysis pending |
| Assets/RopeBridge/Blueprints/BP_RopeBridge.uasset | cf21bbbd096a910cdb1d6c320ef6bf9a9043f6b41efb61a60afc2162ca1c8d10 | 108 exports 302 pins 106 reciprocal; topology analysis pending |
| Assets/SpringBoard/Blueprints/BP_SpringBoard.uasset | e8324765a34c3af8adb1fbd06e51ae4d16cfb0cbce403177fca34ff489347db1 | 20 exports 9 pins; zero reciprocal; not sufficient for behavior |
| Assets/SpringPad/Blueprints/BP_SpringPad.uasset | 3d63c3bc975c3b564148d7758d01240d4ce2fbcaf4ace6a3608f90daaf352c97 | 31 exports 38 pins 14 reciprocal; analysis pending |

Engine cross-check (local UE5.8.1, not source of PPT runtime evidence): CoreUObject/Private/UObject/ObjectResource.cpp, PropertyTag.cpp; Engine/Private/EdGraph/EdGraphPin.cpp native pin serialization; PhysicsEngine/ConstraintInstance.cpp 1109–1122,1207; Experimental/Chaos/Private/Chaos/Joint/PBDJointCachedSolverGaussSeidel.cpp:3005 zero disables maximum-force clamping. Version mismatch explicitly retained.
PWG C FinalDelivery at 5bb9e29cd2536147b6c60fb45d2f609ce5fb6ea6; D assignment, GP-020 plan and progress at delegation SHA a64652cf2c5829891bcd0febe00df551750ec377. More exact source comparisons pending. 
Alerts: D-Alert-01 commit 7668d1f2169ca6f6ae3cfea4116da4ac10d9ff45; D-Alert-02 commit 42df456b7c0bf7183b4374895eadfc178a538c33. Both verified. No runtime tests. No source modifications in local projects.
