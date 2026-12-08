# GP-040-NEOSTACK CP03 — IK/RIG: availability verified, live BLOCKED_PRECONDITION

Date 2026-12-08. User authorized nearest safe slot before GP-040, not interruption or production edits. AGENTS main blob 3f26e3fe46e2002127f138969b405aa8e6800e0f. No operation on D:/PWG, no Mover/GASP changes, no UE/BUILD started, no MCP requests, no profile inspection beyond existence, no denied-operation retry. Slot returned unused.

## Sources and offline verification
- Local official installed API map D:/0 Sirro/Reports/NeoStack/NeoStack/05-rig.md, 6 domains, 0 allowed dedicated UE ToolsetRegistry actions in this category in the previously recorded catalog. Availability of a binding does not prove execution.
- Staged NeoStack 4.0.17, UE 5.8.1 BuildId 55116800, manifest 2444 entries. Authoritative vendor source under D:/0 Sirro/ATI-H1-20261201/Deployment/Stage/4.0.17/NeoStackAI/Source (read only). NSAI_ControlRigModule.cpp registers graph capability and ControlRig/ControlRigGraphOps Lua bindings. NSAI_IKRigModule.cpp registers asset capabilities and IKRig/IKRetargeter Lua bindings. The staged source also has Skeleton binding. LiveLink is in recorded domain map, not tested here.
- ReMCP 43564 exit 0: exact SHA256 match against stage manifest for two relevant DLLs and six test-name literals found in the binaries (UTF-16LE/ASCII). This is evidence of compiled names, not runtime registration or PASS.
  - UnrealEditor-NSAI_ControlRig_Integration.dll 916cc97893a3b823af28ffe91ed0b5cc649a914922a81fc4186e6aaf6aea4cca
  - UnrealEditor-NSAI_IKRig_Integration.dll 07717c822b27d61e1600001ae6ac043df285c3b92e3591825c54c36461828eca
- Source SHA256: ControlRigPinBridgeUndoTests.cpp d71fb85708d29504efb43c6ad3eaf80b538c64ab791b00d5caa9de2b817da76f; ControlRigTransactionTests.cpp cc25abc11d51cbd96e0952691b7c30881d492645fcc7bb038e89f09110ddb6; IKRetargetOverrideTests.cpp 9e01dcc3757fb6a4aa060a8037bc756528dd5973b2b5e005527bab75ec31fd9e.
- Existing engine assets verified present by read-only census 16636: ControlRig/Content/Modules/Modules58/Root.uasset, ControlRig/Content/Modules/Root.uasset. Official tests duplicate these into their own /Game/_BindingTests; no production rig needed. IK override tests create transient transactional UIKRetargeter in /Temp and clean up transaction buffers. Existing ATI fixed fixture has only BP_H1 and two curves; other owners' workspaces are not ours. Stage vendor Content/TestFixtures only contains remote-journal-v1.json. No complete test skeletal mesh+IKRig+retarget animation fixture established.

## Official available operations, scope
| Family | Advertised/source-confirmed scope | Runtime CP03 |
|---|---|---|
| ControlRig | add/list/remove/configure hierarchy bones, controls, nulls, curves and variables; parenting, metadata, tags, control values, selection, preview, export/import, save | NOT_RUN |
| ControlRigGraphOps | read_graph/find_nodes/add_node/connect/get_pin/set_pin/delete_node via graph bridges; exposed/local/array pins, traits, collapse/expand, bindings, graph metadata | NOT_RUN |
| ControlRig Sequencer | cr_sequence_add_track/list_tracks/get_euler_values/set_euler_keys | NOT_RUN |
| IKRig | mesh compatibility/reference pose, add/remove/configure goal, chain and solver, connect/disconnect goal, auto_fbik/auto_retarget, solver bone settings, exclude/include bones, retarget root | NOT_RUN |
| IKRetargeter | source/target rigs, preview, chain maps, FK/IK chains, ops, pelvis, root motion, pose/offsets, auto map/align, batch retarget | NOT_RUN |
| IKRetargeter 5.8 override sets | actual staged LuaBinding_IKRetargeter.cpp lines 589–590, 749–750, 842–847, 1093–1098, 1688–1689, 1765–1782: add/remove/list/configure override_set; list overridable_properties; configure_override/remove_override/clear_override_set/duplicate_override_set; batch override-set gate. Missing from compact older index; source evidence, live help not confirmed. | NOT_RUN |
| Skeleton | bone queries, socket/virtual bone/curve/slot/profile and retargeting/preview | NOT_RUN |
| LiveLink | source/subject/role discovery and lifecycle, frame query, virtual subject, settings/presets | NOT_RUN; external connections outside this test plan |

Historical GP-040 reports CP38 show compact read_graph/find graph pin exports on actual PWG assets; this is prior PASS_SCOPED of reads, not isolated CP03 or full IK evaluation. CP01/CP02 address separate client defects, not evidence of IK/RIG failure. No new vendor defect reproduced; no patch justified.

## First live pass (one isolated editor, six exact built-in tests)
Use a fresh owned ATI fixture workspace with the unmodified stage and normal supported Unreal automation runner, no raw MCP/Lua injection. Tests are vendor-authored and explicitly named, not a way to repeat a refused call. The native launcher preconditions, slot, profile isolation, per-run process ownership, existing monitor and loopback protections remain mandatory. No source/full project copy, no production asset change, no network configuration change. No compilation required if compiled tests register. If test registration is absent, mark NOT_RUN, do not claim PASS.
| Exact test | Coverage | CP03 |
|---|---|---|
| NeoStack.ControlRig.PinBridgeUndo | duplicate engine rig, read_graph, find_nodes, add_node, get_pin/set_pin, missing pin refusal, delete/Undo and closed transaction | NOT_RUN |
| NeoStack.ControlRig.NestedRefusalPreservesOuter | duplicate rig+EulerTransform control, track creation, Euler keys, injected failure compensation, outer transaction and Undo | NOT_RUN |
| NeoStack.IKRetarget.OverrideSetUndo | transient retargeter, override add/configure/readback, native values remain unchanged, Undo/Redo, remove/duplicate | NOT_RUN |
| NeoStack.IKRetarget.OverrideRefusals | invalid overrides/properties/parents, no dirtying or state changes, property enumeration | NOT_RUN |
| NeoStack.IKRetarget.OverrideSetHierarchy | parent/child hierarchy, rename/default, list/reparent/remove/Undo | NOT_RUN |
| NeoStack.IKRetarget.BatchGate | validates override set names and version support; does not execute batch retarget | NOT_RUN |

Acceptance: actual automation log lists six exact tests, one run each, assert outcomes and end process code, no skips passed as PASS. The two Control Rig tests can warn "Not exercised" and return true when fixture missing; those must count NOT_RUN (not pass). BatchGate emits a specific warning that actual RunBatchRetarget is not exercised: gate may PASS if assertions ran, actual retarget stays NOT_RUN. Verify duplicate assets cleaned, owned UE exit, no production file writes, guard/monitor/loopback and profile restoration. Record test names, assertions, logs, PID/exit, hashes, any skip/refusal, slot state. Do not retry an actual security refusal. On a confirmed vendor defect, preserve isolated evidence and prepare smallest separate patch with a targeted regression + the original relevant tests, only under permitted build/slot.

Further live acceptance requires separately admitted fixture with skeleton+mesh, goals/solver, 2+ bone chain and test animation, and documented bounded operations on that fixture. Compare solver/retarget output against native readback and repeat after cold load/save on test asset only. Actual IKRig goal/solver, retarget animation/batch, pose alignment, additional graph mutators and Skeleton APIs remain NOT_RUN even if six built-in tests pass. Do not use production rigs or unapproved source. Current ATI query allowlist covers help/asset.info/list/get/read_graph etc., not unrestricted IK/RIG mutators; no broadening without an authorized isolated environment and reviewed narrow test path.

## Actual blocker / next action
ReMCP 39884 exit0: no UE/build matching census, no active.lock, 234.77 GiB free; LOCALAPPDATA NeoStack profile exists, two other PROFILE_PATHS absent. ATI launcher SHA256 a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e, lines 240–241: profile_preflight() requires NOT any existing PROFILE_PATHS, error "existing NeoStack per-user state; do not touch". This is an explicit host isolation precondition; existing profile is not itself evidence of a defect. The current connected device list contains one device only. No launch attempted, no profile data opened, no profile removal/rename/redirect, no disabling preflight or security.
Required for safe live run: owner provides a dedicated authorized clean isolated test environment compatible with ATI (or resolves the existing profile via an approved owner-controlled workflow preserving its state and confirms unmodified preflight now passes); confirm fresh UE/BUILD vacancy and slot before launch. First window: one editor, six built-in tests, timebox max 15 min including close/receipt. No claim about duration of actual tests. Do not block GP-040 now; slot unused. No new live test result, no deployment, no change to main/D:/PWG/Mover/GASP/vendor.
STOP: BLOCKER_LIVE_PROFILE_PRECONDITION; offline availability verification complete. Actual IK/RIG PASS=0 FAIL=0 NOT_RUN=all planned operations. No evidence that installed vendor integration is defective, and no claim it is fully working.
