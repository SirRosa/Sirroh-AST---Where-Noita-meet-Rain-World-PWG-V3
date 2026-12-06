# Code map — verified local and branch-only source

Snapshot: 2026-12-06. Repo main 36d1d6469b57dac3955889baeab32c17a8c9738f; actual deployed GP-020 INT25 manifest candidate f7c1220de7d91f7dd6c45e2915d57772bd7aab91. Status: ANALYSIS CHECKPOINT, not stage acceptance. See 09-Evidence.md for provenance. No project/plan changes or new tests. Labels: VERIFIED = observed directly by analyst; REPORTED = pinned original report, not rerun; INFERENCE = source-based interpretation; OPEN = no sufficient proof. The user has declared GP-020 completed; prior test scope is not silently enlarged.

Prefix for paths below: Plugins/AST_PWGv3/Source/AST_PWGv3/. Local Source/AST_V1_18 is small game module; Source/Sirroh_Reimagineg_v3 includes older PWG, Character and Procedural_World_Generator modules; do not conflate legacy with v3.
| Path relative to prefix | Actual symbol/responsibility |
|---|---|
| Public/WorldField/Field.h | pwg::field::Key, split/address/offset/relativeAxis, Registry, Config, Stamp, Chunk::create/at/contentHash, controlBase; blob d9fe68feb7aafe20507c9de3b87f222eb779739a |
| Public/WorldField/Contour.h | Halo::bind/solid/boundary/next/previous, contours, Run, BuildError; aebccb0917920bc0cdf05348b1986a609c9a8948 |
| Public/WorldField/Publication.h | Snapshot::feature/resolve/derived, Prepared, FieldStore::captureForPreparation/prepareCaptured/bindPreparedTick, CAS & limits; b5347504fe72365409ced8f15bceb8499b2fe693 |
| Public/WorldField/ConsumerA1.h | geometry and origin-relative consumer extraction; 54c02007024268e498cb5592a1d33963e6705021 |
| Public/WorldField/LifecycleA2.h | State/Code/Work/WorkerResult, Lifecycle::request/requestDerived/take, generation/fresh/room, retirement; e90bf79a4859e8731a4bb3fec35459d2dbe76d6f |
| Public/WorldField/RasterA2.h | portable color/material raster; 64cfc3cecce5c5e979263f5f58b4998f714e9a9f |
| Public/WorldField/J1FieldOwner.h | IFieldOwner implementation, Dispatch, Mailbox, token, Work, start/poll/bind/seal/cancel; 2c1ce6c681add7f8d6bca0a0ba311668becf5fff |
| Public/WorldField/J1RenderOwner.h | staged renderer token/backend; d44a3745c619abbeff4564d89eb92285a329d12d |
| Public/Integration/GP020GP030J1.h | IFieldOwner, IRenderOwner, ContentId, ActivationId, ContentLease, BoundLease, FeatureKey, CommitPermit, ReadySet, Physics/Traversal/RenderReceipt; 085b842ca8afb7b21d02111c5122e3bcc13d0e59 |
| Public/WorldField/J1DigestA.h + JointFixtureA.h | canonical digest/fixture preparation; 1da2c383171118dc405dfc582b94ff1b37d99c48 / fcfae365d87313cc4f605a1e4787f52dd24b76ee |
| Private/WorldField/PWGv3J1RenderUE.cpp | FJ1Backend::buildHidden, FJ1Batch, resources/fence, UE Tasks includes, NoCollision, 128x2 limitation L80–123; fd4e4982840966a7fce63d6cbd981182be633936 |
| Private/WorldField/PWGv3TerrainA3GameMode.cpp + PWGv3TerrainPreviewA2.cpp | isolated A3 fixture/preview, not physics authority; 19c8eea64cade9ccf4557ff800ec4bf8105a023f / d7913edbed77c10767b58794ccacaabee1ebe93e |
| Private/Physics2D/GP020Terrain/TerrainBoundary32.h | meter conversion, ghost endpoint validation L35–44, b2CreateChainSegmentShape L186; 8ad2d82219419bd63680b3dd273863bccf917441 |
| Private/Physics2D/GP020Terrain/JointBoundary32.h | active bundle, support(FeatureKey,lease) L357, render/field seal L268/297, native ownership; 9c9ffe5a8271bd4ce50f5ed5c0a630e4da1252f1 |
| Private/Physics2D/GP020Terrain/JointRuntime32.h | begin/pump/attach, interactive, support L132, submitAnchorLoss L177, verifiedGeometry_ L300, one clock; 5219897628f226b43f82942418664683608dff62 |
| Private/Physics2D/GP020D32/Runtime32.inl | composition, F9 bootstrap/authority, J3 removal dispatch L761–798, support revalidation L648–657, NPC/rig/mover integration; 5ccbef7446addcf0d8c38cf291c1875121c2bd14 |
| Private/Physics2D/GP020D32/{Coordinator32,Session32,World32,Prediction32}.h | authoritative fixed step, membership/history/native solver/prediction |
| Private/Physics2D/GP020HybridPendulum/* | selected H native presentation and topology (HybridPendulum.h f42b01b3286eaa176ce25ae0e9e9b3b98fd251af) |
| Private/Physics2D/GP020P3/{RigBoundary32,RigDesignedOwner32,RigDesignedTerrain32,RigPrepareUE}.h | RIG body/capsule ownership, terrain/getup/prepare; preserve chosen path |
| Public/WorldField/J3FieldWireA.h | J3FieldCodec canonical snapshot/delta; local 6a2327ab71477835f886177f0e09184c06d8bcb0 differs from old B/C 88173be8dbb111eedabe81ca1ebbb930755b5597 |
| Public/WorldField/J3ReplicaOwnerA.h | client immutable field reconstruction/CAS; c42bc8a8189c60905736e7ec464e18b10d7c755e |
| Private/Physics2D/GP020Terrain/J3AuthorityUE.h | FAuthorityPeer::Pump/Ready/AckPart/AckInstalled/Resync, measured FBitWriter and pacing L337–392; ca8733b1b3bc8d614dd352ca6b7f4262cc55829c |
| Public/WorldField/J3InitialPacing32.h | scope/budget/chooseSlice/Assembly, reserved Mover bits; 318926dab8383a9c16921467e136f086ed78a45b |
| Private/Physics2D/GP020Terrain/J3ClientDomain32.h | GeometryClosure::deriveVerified L35 onward, full descriptors/ghosts & native world; anchorMatches/Lost; 91d61bcf64dd2b374b7c952e5089d75e43b584a7 |
| Private/Physics2D/GP020Terrain/J3ReplicaDomain32.h | presentation/NP gate L65, geometry derivation L90/179/193, seals L252–288; 0b8dc907bbdb77978e6e401d95edb77da493f942 |
| Private/Physics2D/GP020Terrain/J3ReplicaUE.h | FReplica::Interactive L149, Align/ConfirmExact/Gameplay/Advance/Restore/Ground L316–343; inspected no public Support(FeatureKey...) entry; 0b4b280ccdf956db9fba5599cd99745aec91a9be |
| Private/Physics2D/GP020Terrain/J2ViewportUE.h + JointViewportWitness32.h | native capture/projection controls, VMI_Unlit L167; distinguish actual pixels from fence; 384f3ab349daefe20dc207c64cb449401584e3f4 / d1f17c617fd98c8991646ca553b95e1db77ff79f |
| Public/Persistence/PWGv3PersistenceCore.h, PWGv3WriterCommitEvidence.h; Private/Persistence/PWGv3D2Runtime.cpp | isolated native writer/reset evidence; no F5 integration inferred |
| Public/PWGv3J3Transport.h, PWGv3SandboxGameMode.* | UE RPC/controller/Gamemode and native role, explicit sandbox |
## Verified absent candidate paths (not local)
A: Private/WorldField/PWGv3TerrainF6Fixture.h ec99abd33eff2ac8d408772074be4a8886bab35d and PWGv3TerrainF6Preview.h c0bc370391945701595fc5c1b28b72e6327a3b80; Shape Thin/Radial/Full/Diagonal and FPWGv3TerrainF6Preview::Tick etc.
B: Public/WorldField/Persistence/F5Journal.h cf72867b70d662b0dcb64ff34d4fd3af33da7bb8 — Journal, encode/decode, append/recover/abort/finishCheckpoint, MaxTransactions=8 fixture only.
C: Public/WorldField/Traversal/Query.h 941770ae0bf7aec5f451c94a5d976351bf3e4fd7 — ProfileSource J2PilotStandingCapsule, QueryBuilder, query/validateDependency/validateStartGeometry/validateInActionGeometry/validateFieldOwner/validateGameplay; no actual AST action owner. Branch tools and reports under Tools/GP-030 and Docs/Stages/GP-030/Tasks. CP114 generated header identities are different from local; see 09.

## Aktualizacja końcowa — 2026-12-06 (po Tester04)

**Delta kodowa:** synchronizacja 9bf663f1 i main 4423ee94 przywróciły 112/112 porównywanych tekstowych źródeł i 124/124 manifestowych wejść. Aktualne J3ClientDomain32.h 91d61bcf64dd2b374b7c952e5089d75e43b584a7, J3ReplicaDomain32.h 0b8dc907bbdb77978e6e401d95edb77da493f942, J3ReplicaUE.h 0b4b280ccdf956db9fba5599cd99745aec91a9be różnią się od trzech wygenerowanych CP114. CP114 prepare.py odczytuje literalne reviewed edits i wymaga R07/83 wierszy: nie jest patchem dla INT25. GP040 lokalny a4e3ff0a: FieldTraversalView.h, FeatureProvider.h, CapsuleClearance.h, TraversalDrive.h, ActionRuntime.h, NativeActionAdapter/RootMotion/MontagePresentation/WarpTargets. Legacy PWGPlayerController.cpp L718,741–809,849–898 wywołuje BPC_ParkourSystem/LedgeInfo i actor/spline/ProcessEvent; PWGSidescrollerInputComponent.cpp L70 detaches przez AST. Pełne dane prywatne lokalnie; nie publikować assetów.
