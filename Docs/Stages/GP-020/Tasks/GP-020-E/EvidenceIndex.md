# Evidence index — GP-020-E final static delivery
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
| ST_Movement.uasset | be89e01e2592ab372fb38e1cd983392cd335887ac71eb3c2cc5966da10aedd10 | exports24-35 state hierarchy; state links, instanced conditions and compiled property bindings decoded |
| Assets/Chain/Blueprints/BP_VariableChain.uasset | 0e22945d2f738bd2cd4b89c37cce589f8ac19710098e42ddee7ee299e5f3dc20 | 216 exports 562 pins 242 reciprocal; graph and authored component settings traced |
| Assets/RopeBridge/Blueprints/BP_RopeBridge.uasset | cf21bbbd096a910cdb1d6c320ef6bf9a9043f6b41efb61a60afc2162ca1c8d10 | 108 exports 302 pins 106 reciprocal; topology constraint and component defaults traced |
| Assets/SpringBoard/Blueprints/BP_SpringBoard.uasset | e8324765a34c3af8adb1fbd06e51ae4d16cfb0cbce403177fca34ff489347db1 | 20 exports 9 pins; zero reciprocal; no connected execution graph; authored joint and rigid-body configuration verified |
| Assets/SpringPad/Blueprints/BP_SpringPad.uasset | 3d63c3bc975c3b564148d7758d01240d4ce2fbcaf4ace6a3608f90daaf352c97 | 31 exports 38 pins 14 reciprocal; analysis pending |

Engine cross-check (local UE5.8.1, not source of PPT runtime evidence): CoreUObject/Private/UObject/ObjectResource.cpp, PropertyTag.cpp; Engine/Private/EdGraph/EdGraphPin.cpp native pin serialization; PhysicsEngine/ConstraintInstance.cpp 1109–1122,1207; Experimental/Chaos/Private/Chaos/Joint/PBDJointCachedSolverGaussSeidel.cpp:3005 zero disables maximum-force clamping. Version mismatch explicitly retained.
PWG C FinalDelivery at 5bb9e29cd2536147b6c60fb45d2f609ce5fb6ea6; D assignment, GP-020 plan and progress at delegation SHA a64652cf2c5829891bcd0febe00df551750ec377. Exact A/B/C/D comparisons below. 
Alerts: D-Alert-01 commit 7668d1f2169ca6f6ae3cfea4116da4ac10d9ff45; D-Alert-02 commit 42df456b7c0bf7183b4374895eadfc178a538c33. Both verified. No runtime tests. No source modifications in local projects.

## Iteration 2 additions
ReMCP read-only; final local time 2026-11-30T07:43:33+01:00. All assets listed below and in iteration 1 were reread/hash-checked; hashes match prior reads. No editor or commandlet. Paths relative to ProjectContent.

| Asset | Bytes | SHA256 |
|---|---:|---|
| Assets/HangingPlatform/Blueprints/BP_1PointHangingPlatform_NoArms1.uasset | 37105 | 6da694ab7cd4741b3646b26555bda9860560b3f8a725b6d060e5f0b997dc0860 |
| Assets/HangingPlatform/Blueprints/BP_2PointHangingPlatform_NoArms.uasset | 40754 | 98b12f1e9e07d459f9d6208b5c695692e1afea9fffbedef56c45bad571ab19fe |
| Assets/HangingPlatform/Blueprints/BP_1PointHangingPlatform_WithArms.uasset | 56413 | 400a4d0996860777a9f8552eef10d811eb34b0fcf5381537ebcfed0acf0e1a67 |
| Assets/HangingPlatform/Blueprints/BP_2PointHangingPlatform_WithArms.uasset | 79645 | e3b1393b316a46a7bd33b5c455c0a2eeadb0b613c22e7c1ae627860498224963 |
| Assets/PunchingBag/Blueprints/BP_PunchingBag.uasset | 89252 | 0c778423d2603ab23760a1c19e52a1e74486890f1b70be6dd265e51706d25aa1 |
| Assets/LiftBarrier/Blueprints/BP_SwingingRamp.uasset | 33696 | 9619496668efbac2f9f89b4cfd969c24ac87801d3a8b1468a0fc43af62f5f22b |
| Assets/BatteringRam/Blueprints/BP_BatterringRam.uasset | 58219 | 7cae4578529abac04e9a7fccfa7bb4ef2a122bee837825d6037f7439fb9e3162 |
| Assets/HangingLamp/Blueprints/BP_HangingLamp.uasset | 210655 | 53e3de7fe39e4bc0f5c61f9f36536415b99c6b8844f56a01bb19e0abe984f653 |

### Trace keys
- E01 SideScroller SCS: export903 RootNodes -> 880 capsule, 889/893/894 StateTree nodes; 880 ChildNodes contains 899 FeetSphere -> 898 PC_FeetSphere. Actor velocity graph GetCharVelocity CallFunction_1 GetVelocity(self). Capsule/FeetSphere/PC templates 7/905/870; CDO4. Material defaults independently decoded. Main source 1933299 bytes; final hash unchanged.
- E02 Walk graph CallFunction_1,28, SelectFloat CallFunction_4; exact pin literal force/position 0.0, target multiply, PC_FeetSphere through reroutes; Stand CallFunction_25,26. InAirDetection CallFunction_2,2187,2189,2190; source FeetSphere radius/location, GroundDetectDist. HorizAirControl CallFunction_1311 and operators 10/11/3, branch and ThrustStrength setters. Jump CallFunction_1323 AddImpulse, bVelChange=false. TurnTowardFacingDir CallFunction_2111 target SK_CharacterMesh.
- E03 ST_Movement state export30 AttemptToGrab -> PushPulling OnStateCompleted; export31 PushPulling release condition GUIDs 196bf90dcad3c1419449b04e508294df, 88f27bd1594ab240a746e64012972d60 both bound to LeftCtrlPressed with false right value; OnStateFailed -> idle. Idle/Walking enter group bindings 3c571523d7f69d4493c0df7becb262ff / b58e493cda41854c95fb3855180211ab both true. Group29 exit b25099f5a852804dab9b1f8fc2c95ad8 false. OnGround condition 6aec06813519944f9758d7d78d757c02 IsInAir=true. StateTree compiled PropertyBindings.PropertyPathBindings target GUIDs match editor condition IDs; typed payload sizes and nested termination validated. Task PushPulling K2Node_EnumEquality_1.B literal Succeeded, FinishTask bSucceeded=false. CanGrabObject sphere trace CallFunction_1, BreakHitResult375, true branch stores component/bone; object array literal ObjectTypeQuery4; false compiled path not proven. GrabObject CallFunction_7, UngrabObject CallFunction_1. PC_Grab template871.
- E04 MP: no detected authority/net/prediction member calls or custom events in SideScroller recovered graph; serialized UFunction tail flags (including Walk 0xc020000, GrabObject 0xc020000, ReceiveTick 0x8020800, PushPulling ReceiveLatentTick 0x8020800) no FUNC_Net bit. Not a complete all-project scan, native layout cross-check UE5.8.1 only. CDO/property absence does not prove inherited replication false. UE runtime not run.
- E05 chain: ConfigurePC CallFunction_13,19 connect and disable collision; CallFunction_9/6,10/7,15/14,12/16,17/20,18/21 getters/setters; ConstructChain CallFunction_25 previous/current; Create Link CallFunction_32 literal true. Template205. Bridge CreatePC CallFunction_4 connects components; AddPhysicsConstraintComponent template99; AddStaticMeshComponent template107 simulates. UserConstructionScript CallFunction_7/13 with LastPlank variable; EventGraph paired SetConstraintReferenceFrame and SetLinear[X/Y/Z]Limit. LastPlank simulation node identified, literal not claimed.
- E06 hanging: one-point no-arms exports11,19,20; two-point no-arms exports11/12,22-24; arms variant exports15-20 and 36-40; two-point arms exports17-26 and 50-58. Both WithArms EventGraph ReceiveBeginPlay -> IfThenElse -> else BreakConstraint on PC_ConstrainHorizontal; condition LimitToHorizontal. No force-triggered break verified. PunchingBag AttachChainEnds CallFunction_0/9, ChildActor export5, end joints38/39, bag51. SwingingRamp exports11/20. Ram exports19/20,32.
- E07 springs: SpringPad exports21/30/31, construction location/rotation calls; SpringBoard exports11/19/20. Static template evidence, no gameplay.
- E08 GrappleLatchAnchor CallFunction_18/6/3 sets limits, endpoints and frame; CallFunction_0 bSimulate=false. GrappleLaunchAnchor CallFunction_0 true,1 AddForce,5 attaches cable. GrappleReel CallFunction_3/18, signed speed and FrameDeltaSeonds; CableLength independent slack. Stop graph CallFunction_6 BreakConstraint, anchor simulation false. Component templates5/872/906. HangingLamp CableConstraint89, shade101, CableVisuals4; construction SetLinearLimits from CableLength, separate visual length offset; BeginPlay sets reference frames.
- E09 source integrity: exact hashes re-read for 18 selected local assets; no write to PPT/AST. All diagnostic outputs private in %TEMP%/GP020E-20261130-PPT. No full proprietary graph on GitHub.

### Private diagnostic tool integrity
- inspect.py C773A9C6CF17957CD837EAB658F65F066E0A9149FC980566C83CDE3F8F249F5B
- deep_props.py 3B4A37632ED36336FD117BB15ED9757E3FA69564C0C29FE76F73BD9923D23A88
- state_resolved.py 9C3F007B3ED6C96A05ACFA6E3E566428C77B2BE282134902344D02AA049DA7D2
- selected_pins.py 13DCD248C12C6DB8FE1850E8B6BCEEA613FD0AE7A4BF8482F6CDC452241D1184
- function_flags.py FD4EECD572E16256C7D384569E8BB748EB42148662CE879CAD802283438C1CA9
- secondary.py 4658B82CE0FCB7CCE6D39B8F15E91E20BD2D2855EF095D6BD1AB8CACC309E890
- templates.py 4DECD52B368402CF20ABD85FB2E2A9A702D9A926BF0389EC6340DA868EF5AE54
These are scoped analysis scripts, not a fully validated generic Blueprint parser. Reciprocal cross-node references and tagged property boundaries verified; no claim of complete pin serialization, native default resolution, compiler or bytecode equivalence.

### PWG references
A final delivery 467ebad59e1fc1c132623ddd0d600f9a76b42b48. B exact tested 033023d7a5da841554c62039ad84e4616be98f54, integration contract read from D branch 49de9141bc8c5724eb7a79def5625ffc8c53fe56. C delivery 5bb9e29cd2536147b6c60fb45d2f609ce5fb6ea6, PWGv3DynamicPlayground.cpp:149-160 actual finite impulse. D work 49de9141bc8c5724eb7a79def5625ffc8c53fe56, same file:202-240 WIP load-limited drive, no validation claim. Main decision 034250914cefadfdbf7c31aae096a9e4f29d42fd. UE5.8.1 engine source APawn::GetVelocity, APawn ctor bReplicates true, UFunction::Serialize and UStateTreeComponent::BeginPlay/StartLogic checked as version-sensitive cross-reference only.
