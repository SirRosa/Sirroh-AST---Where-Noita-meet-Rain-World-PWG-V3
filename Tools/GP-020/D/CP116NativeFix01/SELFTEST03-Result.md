# GP020-H03-OWNER-SELFTEST-03 — PASS_SCOPED / RESTORED_SLOT_RELEASED

Owner authorization and immutable input: admission e9980038ac53d5ae64f6de9f1eccd4b1b22e0f28, CP116 cb7df576d8b9809bec6d71e26319932f9fdc0afc, FIX01 988dcb45b98166577416be6eb0b3115c58b85d1f, DLL f8bb4ccb7927e5373e0fa011ff8d751b35c43c20ece068578b363312a740b685. R02 release daafe33d965143fc166255bba31599903267abbc, fresh census 25176 exit0 PROC=0. One changed-risk owner attempt. No compilation, no source modification, no changed physics, no queue update, no original/backup writes.

## Diagnosis
R02 host raw SHA4f9164d3c50e8ffb99ee3f9babde068c5235c3b6fc9f5899f3ea8ea3fd011655 L2531 writer accepted, L2594 scene isolated, L2596 missing /AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3, L2597 GP020C_ACTIVATION_REFUSED frame794. GameMode F9 authority path L627–651 -> DynamicPlayground L501–523 -> Runtime32.inl L93–130 -> PWGv3J1RenderUE.cpp L201–209 material load returns null. First failing precondition: absent exact asset, not F9 delivery. R02 client interpolation ensure not proven cause. Exact material from retained B045 A3Material archive, 5843B SHA54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5, same as B042 retained copy. Destination absent before run. Add one asset to existing exact 96 stage inputs, no fallback. Reuse DLL.

## Actual run
D:/PWGT/H03-OWNER-SELFTEST-03, supervisor owner-selftest.py SHA8469fc767ec90c07e1450ff54b8f2ef831b0f603de58dadaf017897ea77c0c6b, session26536 exit0, runner23640, actual host19956/client23896. Preprobes host21348/client24980 2206B each verified exit0. Admission 06:15:51; MP start06:16:42. Actual preflight 97 sources (7 original/90 absent), 20 protected, 2 saves; 156 candidate pins. Adaptation from pinned R02 supervisor: asset/destination and rollback, unique namespace, foreground voice/idle/ownership safety before SPACE, preprobe cap120s and bounded final census wait. No gate relaxation. Initial prep shell failed before writes, corrected via ReMCP exact file operations; Python syntax checked.

Actual host writer accepted L2551; scene isolated L2593; J3H_READY player257 epoch1 protocol5 L2666; J3H_FINALIZED frame55 epoch1 L3074. Client J3H_CLIENT_AGREEMENT L3261. Transfer serial1, TX1 394508->9539 bytes envelope1, digest a8f0c86f1e2fb187548aec4014df4a78790cd0bc4bde35ccf43ff8445877c1b6; NP5 matched save/load frame106 geometry1 own2 raw1286 packed694 codec1. Agreement/align 3.156s after F9. Client also emitted same interpolation ensure L2463 before successful activation: not sufficient cause of R02 stop.

## Single foreground SPACE
Original controller APWGv3SandboxController::PostProcessInput, correct BP_SirrohCharacter_C, grounded x=-577.9371948242188 y=0 z=115.99317932128906. HWND6357412, owned PID23896. Voice and idle guard completed. One keydown/up, hold0.156s. Client L18233–18234 received/forwarded press engine4418; L18254–18255 received/forwarded release engine4432. 14 active H03J_ACTION rows mapping=1 instance=1 event=1 value=1; bp_edge=1 on first two rows, 0 thereafter. Input receipt PASS. H03_CP109_CONTACT_OBSERVATIONS pass=true, rise59.409790cm, client_hits17, body motion55.409256968cm, forward_frames909. Actual observations PASS_SCOPED; independent acceptance of complete H03/prediction remains with project supervisor, no H04 acceptance. No repeat.
Three distinct 880x540 PNGs archived; PRE 0e048331f17d14c77d24bf629399da75eac7200c130bf46a4dc1ed019d289168, INPUT 211a5c7291c17c5a3dfc4a76eafa26d96cbbb5f13e9e1d506d3e95cd7bf3bb6e, POST 173698691d9d1938ea5947dd98c8a74f232faddd9e998d29b92a880420b56392. Capture metadata verified; visual contents not independently adjudicated.

## Restore and evidence
Both owned processes exit0, no held keys, no role saves, no ready remains. Supervisor terminal 06:20:31.230892 +01:00 RESTORED_SLOT_RELEASED, runtimeExit0/preprobeExit0, failure null, sources97, protected20, saves2, processes0, ownedRunRemoved=true, disposableRemaining0. Independent readback baseline DLL SHA967cab2bcc03f19e6dae6610a9c744b8f9de867272020406e92cb61bf3f24758 (1258496B). No live slot reservation remains.
- evidence.zip SHA54313e3e9e7b5ada48f5b588cdf415604ce9b40529de360ea85e1f8def10a840 (1010684B, 26 files, CRC clean)
- H03.stdout.log SHA83dd5340666d3a958ed8aaa3f784005448348c8e0b8e6afeb329c06ec11132d1
- transaction.json SHA7d814326021475df821197b2a86c6ba8bda5bbf59a0448bd4bee8c3d546f29b2
- host UE.log SHAc11573a697a88f7c0166d1564b1513e349c73d31e3479cafbd666e2523565882
- client UE.log SHAb2d912dd94d0e75930c6b8a3d96620842491375e99c215a51db271d960f7b41d

Next: integrate exact asset dependency into future H03 package manifest and independently accept retained physical/prediction and visual evidence; no blind rerun. No reset/late join/CP127 modifications. Owner slot returned.
