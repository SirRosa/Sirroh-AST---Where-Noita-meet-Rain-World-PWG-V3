# GP-040 — native boundary / checkpoint 2026-12-01
Status: T2 PARTIAL / NATIVE_CONTRACT_TESTS_PASS. User resumed implementation and authorized native Codex tools/local resources. Full native action/gameplay and MP integration still NOT_RUN.
## Direct evidence
Read current local PWGPlayerController.cpp lines705–730,733–813,849–904 and POIMovingTraversalComponent.cpp/.h. Controller marshals LedgeInfo to Find Air Montage; moving-support adapter uses selection-relative warp components, Mover dynamic base and detach point velocity. Do not layer another support-motion/velocity writer on top.
ReMCP on paired Windows verified four live package SHA256 values equal X2 sha256_after AND export hashes equal X2 index:
- ParkourActor b22dc55c6aba0584e22c1a0eb5e3a5bd689d40f12fc4329ce702d8f10fee7ebe
- BPC_ParkourSystem 0b5bc033cdb298ddf4b66056bb92d4cc02768cda86d973614951fcc33a10dc28
- BPI_ParkourActor 506e0e22ec64e2191759477e5667d4e4a47b1aeb62ea9a02ff6fa7a9ea7b4fa8
- S_LedgeInfo 48e35daf15a187ed027e4aae307c25483dadca6307e13ec1b31ad7f9155d4604
Private source: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/export-index-private.json; BPC export exports/32599a603cc2fd7fcba7.json SHA256 0cbc8b955bc51680b59fe1cc9485c90ea9e6edcb5ad9c18e79b66ad560c3b91b. No third-party graph published.
Targeted graph inspection: Find Air Montage entry163A023B496B1ED4063764B28CFEEC43 -> chooser/motion match/result fields -> Set Parkour Result DACB5EEA4813A76B23C2CCA86FF1B72B -> PerformTraversalAction BAB2D9CE459CB4EFD2F18F8004D830DA -> PerformTraversalAction_Server 140DE5014C4C02E080226EA35AEF5D1C. Exports contain duplicate edges: do not count them as extra executions.
Check Parkour Drop graph: branch NewEnumerator1 sets DropMoveEffect, disables CanAirClimb, requests StateManager state NewEnumerator0 then K2_SetTimer 8B17708D468EBBCE7C1C94BCF1F381A7 with function Reset Drop Effect and 0.01s. Other branch queries another drop ledge; this is not a universal cancel function. Enum names are deliberately not inferred from raw IDs.
Actual UE5.8.1 MotionWarpingComponent.h inspected: FindWarpTarget, AddOrUpdateWarpTargetFromComponent, RemoveWarpTarget; following a live support can be one frame off (engine comment).
These are STATIC observations, not proof of actual successful air grab or cancellation.
## Delivered implementation
Public/Traversal/NativeWarpTargets.h + Private/Traversal/NativeWarpTargets.cpp:
- bounded per-pawn projection of verified ticket anchors to real UMotionWarpingComponent targets;
- no actor per edge, at most four transient unattached SceneComponents;
- explicit action scope/sequence + presentation generation protects callbacks from a previous instance of the same corrected action;
- presentation serial orders delivered commands, permitting older NP tick on correction;
- validate full target set before publication; unknown/abort/complete removes own targets;
- foreign target name conflict refuses takeover; cleanup compares component identity and preserves newer native targets;
- body pose comes from caller's coherent historical view, never attachment to current live body;
- no animation, RPC, physics update, root motion or automatic activation.
Bindings explicitly map native names to roles (VaultLedge can reuse Front); rotation and X/Z offset come from native action data. Origin must correspond to the same view. Caller passes only final admitted presentation states, not every intermediate replay frame. On Suspended/Conflict/Invalid the caller must gate physical traversal through D5 before the solver; removing warp targets alone does NOT cancel root motion or release a physical constraint. Lease and publication serial are local presentation lifetime, not a network authentication mechanism.
Private/Traversal/NativeWarpTargetsTests.cpp includes real UE automation tests PWGv3.GP040.NativeWarpTargets and PWGv3.GP040.NativeAirGrabSchema. Tests instantiate actual MotionWarping and inspect installed AST reflected ABI; do not execute proprietary graphs. They cover ownership conflict, cleanup, correction, missing data and stale callbacks. These tests passed in Native02; see NativeVerification.md.
Build.cs: private MotionWarping dependency only. New runtime helper is not attached anywhere, does not alter baseline behavior.
## Concrete next patch
1. Compile above delta in an isolated reversible transaction; fix actual compiler errors. Run the two named UE tests; portable ticket suite unchanged, its earlier CI remains applicable.
2. On derivative/opt-in AST route split Find Air Montage at the boundary before Set Parkour Result / PerformTraversalAction. Keep existing selection and native animation assets; produce a serializable chosen action descriptor (montage stable ID/revision, section/start/play rate, in/out states, required targets). Capture selection once as tick command; replay reads captured descriptor instead of rerunning animation-instance MotionMatch.
3. Hook native SetWarpTargets to FNativeWarpTargets for the opted-in ticket only. Skip its legacy AddOrUpdate writes in that branch; otherwise ownership conflict is intentional failure, not permission to overwrite. Original path remains unchanged for v2/non-opt-in.
4. Dedicated tick-based cancel/recovery route replaces Check Parkour Drop as destruction handler; use original AST state semantics and confirmed enum values. No timer or traversal RPC in replay. Separate mode/root-motion removal from presentation cleanup; retain one owner of base velocity.
5. Native input -> one genuine air grab/hang -> authority removal -> release in isolated gameplay, then correction through that tick. Original Pawn/animation, physical collision retained. Record actual selected montage/time, mode, ticket/view and target owner, body/velocity, client/host. No claim T2 complete until that works.
## Resources and authorization
User explicitly removed the 15min response stop rule and authorized required local work without separate slot approval. Preserve existing concurrent tasks regardless. Last read-only census found no matching UE/build processes; this is NOT a durable reservation. Recheck before mutation. No local files modified, no session held, no UE process started; all read-only terminal processes completed. No changes to main/J3/A/D branches or proprietary assets.
Existing reversible build wrapper was read only: Saved/ChatGPT/PWGv3/GP-020/20261201-GP020D5-J2Build06/build_restore.py. It hardcodes44 source paths, Box2D3.2 and a previous metadata baseline: DO NOT run unchanged for GP040. Prepare own scoped manifest/backup matching current live source and protect current binary/saves; reuse guard logic only after adaptation. No wrapper for GP040 was yet created.


## Historical warping seam — implemented and UE-tested
HistoricalWarp.h/.cpp wraps the existing Mover evaluator in an exact historical view. Explicit domain tick↔NP frame/time proof; required active warp names fail closed instead of engine fallback; both LastResolvedMotionWarpTargets and LastPrimaryVisualComponentRelativeTransform are supplied only for synchronous evaluation and previous scratch state is restored. No client-supplied FMoverMotionWarpingInputs trusted. Caller owns the pawn's simulation step exclusively and must discard previous proposed movement on any result other than Evaluated; Await/Abort routes through D5 recovery, never a later unguarded extraction. No new history or network codec.
Read installed UE5.8.1 PlayMoverMontageCallbackProxy and AnimRootMotionLayeredMove: proxy plays the mesh montage and queues a layered move, disabling its visual root motion. Synchronous GenerateMove checks mesh-playing only outside resimulation; sim-driven variant consumes blackboard targets. OnMoverMontageEnded contains a scheduling TODO; do not conclude that stopping a visual montage universally cancels all variants. Explicit owned movement cancellation is required.
