# GP020-NP131-PREJ3-FIX-01 — DIAGNOSTIC_DELTA_STAGED / BUILD_RUNNING

Base 67e22271c4191f3d77b51ea3d90d9193f03634ea; runtime failure c0e0d66caadfbb2b2c04565880f98fad8fea1f92. Rehashed receipt 38dfb7ba54698fd7f0db376083be3b2e36a19b47f4079d7b543c09d0e69c0523 and host/client excerpts 0f83baad776b116be6f1b069182bc05e2782948df0be38a50b296196cd94c09d / 0bece89e79d3bb687e637fb60b23a5cb01bea86cdff0cbabae127a29b177b845. Auto-fixture preceded client join; CP46 historical reset after both and F9 differs. Client first install AP role2 player/epoch unknown, pending0 offset0 confirmed3986 latest_ap3986; rollback4021 ahead of pending0; invalid interpolation LastWritten4021/To4030; rollback4028 ahead of pending15; handled ensure 02:58:44.031 UTC tick133 line2472. Zero J3/TX1/writer. Prior f75e8e56 TX1 starvation remains a valid trace-specific mechanism. No exact per-instance offending received frame in retained excerpt.

Native engine read-only source evidence (UE 5.8.1 installed, not edited):
- NetworkPredictionSerialization.h SHA c58997f5eadf0fc844308a5b177c28d3483b1c32b6a6ad4125c37665b68b0448 lines 414–474 AP receive: if LastConsumedInputFrame==INDEX_NONE, Offset=0 by design. Actual native baseline for forward prediction is a processed input acknowledgement, Offset=ServerFrame-LastConsumedInputFrame-1; not a new game-clock value. ConfirmedFrame=ServerFrame-Offset; SP lines649–664 record actual ServerFrame independently; compression disabled (full int32 lines70–78). AP offset alone cannot validate SP.
- NetworkPredictionWorldManager.cpp SHA 4b3a2618fd91cd30c56b5d7c7d8ea8cd0f80f8ec8ac9bea0a30b911de2908522 lines122–153 reconcile before rollback; lines380–455 shared interpolation cursor begins at max(AP,SP) minus desired buffer. This is global, not an individual SP receive.
- NetworkPredictionService_Interpolate.inl SHA b94f8d2c4f74891b8f3947acd856b6704868d04dda8ffbf075edce95530fa3c9 lines123–131 LocalFrame=ClientRecvData.ServerFrame; ensure LocalFrame-ToFrame<Frames.Buffer.Capacity(). NetworkPredictionInstanceData.h SHA 214fed06e40ec4c59792175ff51559593f25d6e49c78b25d509d9f09b2ff11fc lines68–85 source capacity64. Exact offending SP instance/frame not proved. Native SimulationScope/NetRecv trace and SimulationConfig contain trace IDs, roles/service masks, frame data; use those, not global latest fields, for attribution.

Actual delta: patch commit 3ef3129a44b6a88418626223cd6250d410e12d11, git blob a73980e1892f88d07845666a68fcd9d69107327d equals local git hash-object; SHA256 d7ca8f2845eda34211c1a9f38fdf2436c7f108fa86f23d4a54750c02e98a1168. Two actual files +132/-0, no replacement of existing behavior. D:/PWGT/GP020NP131PREJ3FIX01/{Stage,Preimage,delta.patch,manifest.json}; 113 effective pins, only two changed. 6288 exit0 forward/reverse git apply --check and numstat; base all113 rehashed unchanged. Probe flag -PWGv3NP131PreJ3Trace, only validated client sandbox D32 fixed NP attached pre-J3 before writer. Native controller BeginPlay adds world tick start/post-actor delegates, ack pre-Super/post-install markers. At most 4 pre-receive and 32 post-first-receive world ticks, 4 acknowledgement pairs, max4 Mover pawns per sample; permanently stop upon observed writer/active J3, remove delegates on EndPlay. No auth, NP state writes, clock manipulation, J3 pacing, reset, logout, readiness change. Reads exact reflected NetworkPredictionProxy type and its existing public ID/role getters (read only; native source designates ID getter for Iris); bookmarks map NP trace ID/actor role/cached role/pawn epoch to actual world-frame samples. No claim of engine internal exact per-instance buffer read. Timing overhead could perturb rare failure; no NP131 absence PASS alone.

Hypotheses for one changed native trial: H1 first AP acknowledgement/mapping is late while actor/proxy identity still consistent, track Offset/Confirmed plus native input/receive; H2 actual SP receive > shared cursor by >=64 before or during reconciliation (or cursor initialized from different instance), identify traceID via SimulationScope/NetRecv/SimulationConfig and compare exact received frame to prior ToFrame or first-init calculation, correlate wall/delta timing; H3 actor/proxy role or NP ID/epoch changes across acknowledgement/reconfiguration so history belongs to old identity, compare native config and ID transitions. If missing native trace or per-instance association, verdict inconclusive, no synthetic guard. One repeat of c0e0d66c auto-fixture native host/client profile with added client flag and -trace=net,NetworkPrediction,bookmark; preserve bounded client trace file and key excerpt outside scratch, no F9, no writer receipt, no active J3. Require both DLL links, hashes, actual map/pawn/runtime material and 113 pins, original input hashes and no reparse; measured post-assets reserve >=20GiB with 9GiB runtime allowance; both clean close, census0, exact own scratch cleanup only after preservation. Do not mix with CP46 TX1 conclusion.

Build started after final verified diff: fresh census0, previous scratch absent, D:/PWG read-only baseline exactly matched previous source inventory. C scratch C:/Users/piski/AppData/Local/Temp/PWG-NP131-PREJ3-01; staging PID24444 exit0, 112 native pins, asset deferred; free before build 46,290,968,576B (>40GiB); preflight SHA 3e7242b163e7616dce485b2b66c0b5b83debe026026b77826e171d325b231589. Normal UBT AST_V1_18Editor Win64 Development PWGV3_BOX2D_VERSION=3.2.0, session18492/dotnet23468, logs scratch/UBT.log and build.stdout.log. UHT observed, 237 actions queued, checkpoint build RUNNING 8/237; do not interrupt, do not release slot or run an old binary. No runtime yet. NP131 open.

## Native compiler correction — latest, supersedes initial source pins/build checkpoint

Initial full UBT session18492 exited6 (365.48s); first concrete diagnostic compile error C4458, line413 local Pawn shadows AController::Pawn. Preserved original failed logs D:/PWGT/GP020NP131PREJ3FIX01/BuildAttempt1, stdout SHA256 0b6828235d7481ac12a5a9fbd75c821b56fc799dfd3e865e77f3146f6f916907 and UBT SHA256 be9bc31251f78bdfc94fb7ff793383dc0689e27e07fc43f42658c45b91cdc226. Only local identifier Pawn→ObservedPawn (13 occurrences within observer block); no semantic change. Final actual patch commit 0d35d256c19b44cb0422a61b5de9fa32d98e8286, local/GitHub blob ae9723148a849e7eecc1bc14bc838c14b3f48a42, SHA256 5240166aad36ec9d58deda456c2c38e00fbceab549b3cb716b6e5882daedccd5; final manifest 0e7b92aee78529bda7472f57ae11bdf707b6ec8382827073e45edcdedfe78153. Forward/reverse checks PID11408 exit0. Scratch corrected only after prior UBT terminal and fresh census0, PID23092 exit0 and 112 effective input hashes verified. Measured C free42,393,415,680 B, >20GiB reserve+5GiB conservative incremental allowance. Real incremental retry session20628, dotnet30148, cl22088 observed; four native actions queued. Logs scratch/UBT-retry.log and build.retry.stdout.log. **BUILD_RUNNING, slot occupied; no MP, no DLL acceptance yet.** Poll existing PID, do not restart/interrupt. If pass, rehash linked plugin plus game from same build tree, qualify assets and native trace, then one real changed trial. No original/backup changes. No runtime start in this checkpoint.

## Terminal native build — latest status supersedes running checkpoints

Retry 20628 exited0 after 29.22s, four actions completed including actual PWGv3SandboxGameMode.cpp compilation, AST_PWGv3 DLL link and WriteMetadata. Initial full attempt linked game; same scratch final game DLL SHA256 2741079ceaf921e7c5edcfec9f42102374b9c75c44df0d6a216b07d200c3d1a5 (6,266,880B), newly linked plugin aab91a7260fced49df351663ab0ec4d55988355d87e808cdd18d58deccae9cb1 (3,389,952B). Both verified at scratch. Retry stdout SHA 8773d50a4400ce79e96b00ac47701d09175d2ce0e809457d836216f2996a9b75; UBT-retry.log SHA 157939ed5cce2cbebd323f7f5d16d40c7dff036ae931626b36662be4127a5294. Final census zero, C free42,285,113,344 B (~39.38GiB), D free39,414,038,528 B. SLOT RELEASED physically; keep only own scratch pending one diagnostic MP (no current UE or build process). No runtime assets copied yet, no MP in this turn, no diagnostic result or NP131 fix claimed. Next: use this existing scratch (no recompilation), recheck final pins/baselines/census, measure actual runtime asset copy including pinned terrain material and ensure free>=20GiB+9GiB after copy. Same native auto-fixture/loopback profile as c0e0d66c plus client -PWGv3NP131PreJ3Trace and -trace=net,NetworkPrediction,bookmark; preserve per-instance actual native trace (not just excerpts), compact logs and hashes outside scratch then close and remove own copy only. Checkpoint due turn budget; no autonomous continuation claimed.

## Effective final source inventory
```json
{
  "status": "DIAGNOSTIC_DELTA_STAGED_NOT_BUILT",
  "base": "67e22271c4191f3d77b51ea3d90d9193f03634ea",
  "baseManifestSHA256": "11a0301d393f295edd7ef5d4eeb25e2334882fc76b07010881eb4f586f38a5d4",
  "runtimeReceiptSHA256": "38dfb7ba54698fd7f0db376083be3b2e36a19b47f4079d7b543c09d0e69c0523",
  "inputs": {
    "Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset": "54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/AST_PWGv3.Build.cs": "14deb1be60704751a77739e2a831526f9850ef6b185cb5182b8b44143051c294",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp": "ab5c093f28a55f6113f888a81a442506c3cd5ed5f830f9310e659e7a6f9e58c9",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.cpp": "58a997bef4efb5411d2baa97bb03e1585affc2b15ad76157515b43a5ebb62e13",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.h": "d53670529662cbe924f642fe615e4db7629b3a477556d5971f3aebd06f765967",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3DynamicPlayground.cpp": "ff0bf8033c636ba60ac42d16f41259eddd1ce8ef52d70710c3bf19bab01280ef",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3DynamicPlayground.h": "d7479e4127cbaa8e293d909ccbbfe03a8c2806343fe826426833ce971d4bcc64",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.cpp": "8afa0c614f2702daf7ad1cd778ce76d843929b3d1c6cf3880503c184e2c57129",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.h": "1e330e63d1ad84c8167f5d1828f12560551c483f12bf66a8954ab79bca69e2f3",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Coordinator32.h": "c4140a5cb537e1ab32f019e324bf0771294e5a01f2d677a4d6e2d2e814a6d832",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Prediction32.h": "50d00fab6010b34c6ce33babf7b7af99905ddf8a4bf5526778d0bea26805183c",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Runtime32.inl": "92a9c5c9c2aa9e46644481f3eff330185665a8c05b73d55bbd49af235f51e1a8",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Session32.h": "f51b186188f6d4ba151fbfbdf0931c8927edeef512a77baec184bc066c8b3f71",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/SPStartupPolicy32.h": "7bef9ea478183ad7f2103d6ec515c4a31b27aa4283affed6e31c454d2a106182",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h": "f62140194fa86ce56046cc8e020126331df54dd326c54bac37d2687448ced62a",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020HybridPendulum/GP020HybridPendulumPresentation.cpp": "d039e1b085eff5dd0cdc0ea9428d3cdd00053178b2ee6407bfede7624980b46d",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020HybridPendulum/GP020HybridPendulumPresentation.h": "af8c10e012c54560623c16bc6a7ed535bf17c7890d077f2548769bf61bc18c49",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020HybridPendulum/HybridPendulum.h": "b3bea85d08466ad74e4b50b6a52c5c8e44222feb071edaf8e338a32bffc96c89",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020HybridPendulum/Presentation32.h": "a542743f1cb3db9de166fb6b9e4bc048bb2291c609b815b9644d1094349aa829",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020HybridPendulum/StageFootprint32.h": "a303c2f7d12e30c1bea2de7e899f1eaf0ac2a9060bf162691624fc87dd9bb2e5",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Native/AuthoredCrateReview.h": "4dd797566101e9f69578593134e2e20c7a47b649b73f7d3cb678886d17018983",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Native/CrateProjection32.h": "7a530ec4bc2b5f2a73a2ebc888b011c3fc468337deda6ed196be751315cf76dd",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/ActiveRig32.h": "5e9f1cd869044deb95123c1049dd38f9775e08b040015af33069fa22c98e3e19",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigBoundary32.h": "68d00074137b37cd4bc6bdc89a0c697817fb8cba60f01d70d08b7ccf9e1fe4c4",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPlan32.h": "3799a8ec44e242fe489a00c8cd3e882fa368561467a673ccfc67a8fea4a2969c",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPolicy32.h": "422a3518b81601200a9f4c9b4041ee52991ff2cfb6c16084d7abb3f441eed75a",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h": "1fb805c5d0061b4913b525642260de370d1e6bc66922fe76a4b8ed04344aa8b4",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J2ViewportUE.h": "2d0293ba762a2048173c66c7ce445245a6c1770c88e4878eac7be1c1856c3fab",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3AdmissionProjection32.h": "6d0402198cca5714017fcac12644b703bca268e4ab1133fc41ddf41aa9589519",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3AttachedAgreement32.h": "7b8bbc06692aaa498743a257ca9db2bee3ae7e404f6b0e5c032037064c92bd45",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3AttachedFixture32.h": "030add53cb3d4c44da927ab52750e017183e6620dfcc581cd92c09cb4847af46",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3AuthorityUE.h": "6bfb6525c1bca8bfabf05803d934fc66abbcc16ca0af6f4a13b56aa2d79fd123",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ClientDomain32.h": "bea7706e27b3f58a51ae45fb1e9e7b325872c0632c80d6bdf675310023384b8b",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ClientJoinReplica32.h": "7318442522c61e9488a300f6ae3efcf1bed45100c0d2875befaa8eaa913a72eb",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ClientRosterObservation32.h": "4bbe0d1544ceed3ba5ba263c4b2bd6bd00a061adaa751c7dd44c81ee145f80e1",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3CutoverReceipt32.h": "1aa2e0d5fe976eb5c38d221c45113cc6005f1fcc0510883236158b4459d1f78d",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3D8ComposedCompileProbe.cpp": "c9049ca26e4a322add8423aa7efdcfbd4435171d5e796d7f1feba04ff5018007",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3DormantJoinReceiver32.h": "bd489a8689813b844bdfc26b183c2ca055ed6ee7fb1f1c3a2c32d9d49ea48ac4",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ExactReceipt32.h": "d269b5737bff5176a137d7f059d5903501e786f03c84b20ac510e3f7deeb42d6",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3FieldFraming32.h": "f9ae2b4ff5bd7ac1f63247841b6eef6bb4564e15e9e38c68d33fb886d1f9b378",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3FixedProfile32.h": "3e5648844717b2774baee17d00fddac4ad6c80688cdf8cbba80bfae3bc0e661c",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3JoinAdmission32.h": "766b5b8a278f90dba880bbf963e409d038d64e117ffe27fd86b7321c543d75de",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3JoinTransfer32.h": "1eb89d4fffb60a80b1bdb8c739971e85582ea836591c63abf3a242e091d7e434",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3Membership32.h": "e6cedc458e5d7a80c448f10d4e93f9c4cd8d5e21fa3527b230e7577bc5c8a801",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3NativeJoinOwner32.h": "a5ec5cbf62b12a826fe6b2a4d884611c20c2a68db01345a45f1608afd2b915db",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3NativeRegistry32.h": "5652ace1790a2701f7586c2233a17316acf9b3bf1021bd3b61cf257961b6d8eb",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3NativeRegistryUE.h": "c2d45cfd626c20a1018ed2c9d677e0b7cc0ee79e1ea4099fc51cfe93d6577307",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3NPCompact32.h": "e373ae113a5bd72fe212f7839eb719ff2684bf90a39aeaad661ac2ca48e42c7d",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3PeerBinding32.h": "752c6650b73a4c05df65abd99a2fd1fc072307185efbc667cc3b901f611c7615",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3PeerIdentity32.h": "7c617f5bf8e349fc567e9681778172d3107ccd16869c155e4424405019e2ce08",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3PreparedClientUE.h": "09bb5017f0f78dbe87baeee64453ea226e3d963f488a0cf0288abf362e05aced",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3PreparedField32.h": "c72ef59dbc1b258346ac08e336aeb18fb7285bfbc79f280caf01ba382d4dc1fe",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3RemovalAuthority32.h": "5639fa73fffc9f0dc4609336dfaba975c1409904f5303c833de1c72252b06022",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3RepairPacking32.h": "87c9a59f279d4ac9f900fde3a61d2eb6531d38b782d6f25fae97ae64388e025c",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ReplicaDomain32.h": "8a51d5f537fc7f9f01cfb40690a50f588ea351b414693a362b39da04f3247671",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ReplicaUE.h": "9693fd220619d07eba071f4a8284887cd091705e7d53851f7da39c3019871f83",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3SessionCapability32.h": "4ac3e56174464797e26c6f85fb646b670fdf2cf5b34ce79bbc4e885db176a5f9",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3TransferWindow32.h": "9f48092f322a6f0f1f3b1eda46f29f1276f3288fa6d2f6b37799f65ad9aba072",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3VersionedAdmission32.h": "2b1af6ce98f94143178395b0ebb6a0abfda2cc60081a639edc80ad903d41b028",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/JointBoundary32.h": "79b786eb0d326fb7d59fd8aca6853faf321800c5435ed54ae12bff35f3f321c5",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/JointContentDigest32.h": "a0ee2498d5ae481201ba97e03cd037cfab9ab3dba313f7f63ded974205f2eb62",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/JointRuntime32.h": "c962295400d6f639116b6e85ee02bba2cf01e1d313b1e75d9f384d7573f9d2a9",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/JointViewportWitness32.h": "524c0f6c7fc71620aaa760adfcaa7e98eaba33e554aaac50d41437a49119eefa",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/TerrainBoundary32.h": "e54f954a422a5bac2f208b4cf9e9061592c6464c9af79e4acdfa590189ad8b5c",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Topology/AuthorityReceipt32.h": "d1697e533cf077ac8331b9636b816933ffd656a6a1630a586e7dcd144bab32c7",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Topology/JointedSeed32.h": "3bc5dc33101efc9634eb21051630df851630fa9e94eede3e35812bd3488ae9aa",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Wire/TopologyWire32.h": "e6229706b0ffe1db2cbf88ef562a9ac22741e54eedf09c96f7fb8b1763638f6d",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/SandboxPanel/PWGv3SandboxPanelService.cpp": "a88fbcea71a09b0e81bde20b55be0edc7d74b130f8cba35f21b2df99091d8f94",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/PWGv3J1RenderUE.cpp": "d86286bab825642c0725083a66c10dc75ca9075b2e8da661db2cc803598dc0d0",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/PWGv3J1RenderUE.h": "ef0ab2648de63facc01363a68960a023548752024435cc3e4633a9cb0aefbdab",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/PWGv3TerrainA3GameMode.cpp": "e8390e3877f4951492dfef18fb80312609ce4b8a3a3bfb711d9ff468ed6f88f3",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/PWGv3TerrainA3GameMode.h": "af5235079badc045d0e07c685a25667e8d90bee472fd0c1561778b278e760562",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/PWGv3TerrainPreviewA2.cpp": "ae6083e9797bb4d7f30cd46fb067b8dda14f7d5c8055544da16bb74a9a1a0b26",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/PWGv3TerrainPreviewA2.h": "d804fd2dc4ab9cb946cf44bf201e4107bd56e46be6a5db46e87d2bb849648f0f",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/PWGv3J3Transport.h": "3443333375bbd5dff84329732883e5ab5209a231e69281ed9d4c0bdd3dea50a7",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/PWGv3SandboxGameMode.h": "5f04ce077aa16b03a12284dcf3841f3ddf1267a0e35d80df8389b41858121499",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Integration/GP020GP030J1.h": "c44bedf27a60ce4281bbf09335cfe4371148b6cc8c3186d4b56fc2d137d9f3a2",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/SandboxPanel/PWGv3SandboxPanelService.h": "0e3786fcf03fe5469a7f2e24014736906b6b3ea290285ca38b7279aead045ff8",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/ConsumerA1.h": "2bde533ecf48733bb527c8aa914ebeed41dc4026f79f220b09317298e0c4b4d5",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Contour.h": "461a240df611f817858e4da01113335d3cf633313922841f43253aac95653178",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Field.h": "46f0df9345526fce47be4e155ea41296d990ac07b1909c7bddbdaec4ad6eb784",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J1DigestA.h": "5be990acf8564023cf98b33e0e6862e509b64cb65b7c628fa7fa0729d58dd7e8",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J1FieldOwner.h": "02de27b02b2841f74711e1db514fd2efe3e8b8d1b8fbf61c4e1e19d0abe24682",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J1RenderOwner.h": "56ca2ba0faa2b717d8be7e71e8e7395b034f1f2692aa60c67ea7481b8013be93",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J3FieldWireA.h": "a75711d744e4c50ae8a313b0bd697eb2ec5179f03e16853b14d2baeb14f5a410",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J3InitialPacing32.h": "e5bc9cd32a50d8ae46efb1f328e81a3c1d1e39ab034c7dd29406f46c4a905326",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J3ReplicaOwnerA.h": "57f17654650416173605d2dd1a363cd8bf29eae365d82dc98dbf2979668d5b54",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/JointFixtureA.h": "d6980414e3343d9905c0a67dba3ff1bd4a7379bc1c193ae53d2bd222af9f8ab7",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/LifecycleA2.h": "64b57550cbb8138c42f4367753712a076cba82f9ca415262ca7a8069db2ac09b",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Publication.h": "61c12543a6de1d037eb200bd7a4408fdff2c11f7db020dcb2538c58487b08de9",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/RasterA2.h": "13c5819fe9549b8ae92d0c664a0507e986bc427e4b01613388e539e3ab4f68e5",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/LICENSE.txt": "0085a12e93e9f9fdc25a3fa206042302f9298d3d472ada43844c10ccad700a0b",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/PIN.txt": "384c316753be583b66808f178add0ed327be7fd0cd2ba598ed7d501f485f666d",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/SHA256SUMS.txt": "a2bf3050b847aa5ac5804128aa615abd585c842193275bdb552a8b9469ae4041",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/base.h": "e9dd76707c0a3d09e1a6bc0eef7f8e512bd61ce93fcda1b75a436a6a79eb9215",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/box2d.h": "a4533fbfc021aa607d8e9abb7ad040a30ad9532566356f6b15e568496b59cf28",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/collision.h": "3f738f1b538933902635502cd9272bae56b39a76fdea6ecdcfd0d5e03fc947b1",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/config.h": "49f4b25c368da4cf5a5843fc59f96fed537a24b07cbb5ff5adf9cd22f8d41daf",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/constants.h": "42107039336f5bd7c4e5561f446de553f81046803b0cbc990fecd37814c784ab",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/id.h": "78135fa8548a274e00d9e6d2c486a748ff8a901b6b614daf7bcc6ad55a2f4cc1",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/math_functions.h": "de7a4053c140971daa4e3c6ccd672a5a4b1edfdb2e095aa1c4b39732bd08f428",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/math_types.h": "8b03c10e2448088fec1945e45ee1b8b0a90ddbd12ba478a075ad7ca7f4b1d7b6",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/types.h": "053ff4e5f110d851e4a2ac6b788893d0bb127febd26bf28892bebfd083695d15",
    "Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/lib/Win64/box2d.lib": "993c647d886cdf667bc4ec11cad597780fe10f36aa4a975a3594e7c11e8a59f1",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatBodySolver.cpp": "d993b0bbd043c63b08493c595a9ad59e9e0506ff75719b27a193939d920d5fea",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionReactions.cpp": "0ce6c8053d64d08d02f31dd291b4d93491d928a368b9d765c6593f4b18cf93a7",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatReactionCatalog.cpp": "842cfc9fe5eea266ae335f6a57873a17568f9999bc36ce9d15af33c7d05b6610",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatComponent.cpp": "edb0cd73cf6978cdc88c5ec523b68de3c8a05123ae391b37a8c6e30035799b08",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatMotionCore.cpp": "85d07f9b1a9a61e26c4f4c7d26767c7e665f288e04991f627211daf3e90b01a4",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatRuntime.cpp": "31c63e53948788f9a4944d8b37ec3535ed0d0103876897ae8e2e34559427d9ea",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatBodySolver.h": "7a9b06b3a34e9bf81c5b8f9670e041556e9502034ce8b5ef90c4dfbbe5e6f6f5",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatReactionCatalog.h": "dc4883792b7b9c4f0263395d80f25b6d2301d9e19da66ead0f6607d006b3f839",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/DirectionalCombatComponent.h": "7a3223a415c437a93fc21a26ad80738f4d3d0a8c134c0f3d88c75a3ad7df47c6"
  },
  "changes": {
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp": {
      "before": "62d364b6f240d5304a054d2b54758919600e7078f7427ecfee86e5cca3001ba7",
      "after": "ab5c093f28a55f6113f888a81a442506c3cd5ed5f830f9310e659e7a6f9e58c9"
    },
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/PWGv3SandboxGameMode.h": {
      "before": "d0be0b5b1900bf0b6cd1987400316b6f3ac886b3dce6ce1bbed9122a24359243",
      "after": "5f04ce077aa16b03a12284dcf3841f3ddf1267a0e35d80df8389b41858121499"
    }
  },
  "patchSHA256": "5240166aad36ec9d58deda456c2c38e00fbceab549b3cb716b6e5882daedccd5",
  "flag": "PWGv3NP131PreJ3Trace",
  "nativeTrace": "NetworkPrediction,bookmark",
  "scope": "client pre-J3 only; max 4 pre-receive ticks, 32 ticks after first AP/SP receive, 4 acknowledgements; stop permanently on writer or active J3; read-only",
  "baseUnchanged": true,
  "build": "NOT_RUN",
  "mp": "NOT_RUN",
  "compilerCorrection": "C4458 local Pawn renamed ObservedPawn only"
}
```
