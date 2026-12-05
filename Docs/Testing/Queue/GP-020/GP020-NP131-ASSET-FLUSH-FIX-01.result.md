# GP020-NP131-ASSET-FLUSH-FIX-01 — ACTUAL ASYNC ASSET DELTA / BUILD_RUNNING

Base 67e22271c4191f3d77b51ea3d90d9193f03634ea + parent 56219c5b1b9e3f0eac424ca0498f6e42c74f9038; prior real failure 94d610f6cb696a94f9b9eecf2c646145e340d69c, receipt 2fd6ab343ef52198784d19ece1c02bfc229ffcde22934fac12f4ae39d0f654b2. Prior SP Assets operation1786.663ms, FlushAsyncLoading(231) frame169, NP131 frame170, both 48/48 ready. Exact package/caller not proven. Source distinguishes ValidateCatalog (explicit authoring validation at line132, unchanged and not shown on runtime call chain) from ResolveProfile (metadata inheritance merge, no animation loading), StyleForGrip/GetProfile synchronous table getters. Direct actual startup path: CollectStyle -> LibrarySources (CombatMotionLibrary.cpp:9–49) -> while (!Source.Animation.LoadSynchronous() && ...) even for rows without fallback. This cold synchronous probe precedes existing async Queue. Selection checks in ChooseForState and explicit ValidateCatalog unchanged.

Implemented real cumulative SP-only opt-in resident path: legacy source collection follows exact original selection filters and authored fallback chain (cycle detection, hands, enabled, order) using metadata only, records all alternative soft paths without loading. Stream union of required and optional fallback candidates through existing retained async handle; wait for completion without blocking game thread; then resolve original first-valid fallback using resident Get and verify actual selected paths before binding. Missing unused alternatives do not fail verification; selected unresolved paths fail closed as in parent. No removed authored reactions, no change to explicit catalog validation, role gating, atomic publication, selection, NP/clock/ensure, TX1 pacing, auth. GetProfile/StyleForGrip/LibrarySources/Catalog/Find accept resident-only flag default false; propagate through SP startup and resident solver, reaction resolver. AP/off-opt-in/authority keep original sync API behavior. Split SP Assets into actual substeps (phase1 grip,11 defense,12 primary paths,13 other paths,14 defense paths,15 queue,16–18 actual resident selections); per-phase ms and queue counts. Phase enum exact source authoritative. Does not guarantee engine async postload itself cannot hitch; runtime needed. Additional optional fallback packages may increase load footprint; test actual 48/48 and cost, no success inferred.

Actual Stage and Preimage D:/PWGT/GP020NP131ASSETFLUSH01. Additional 3 paths not in earlier 113-pin overlay sourced only from D:/PWG read-only and hash-equal to original preflight baseline. Final effective 116 pins, delta against parent eight files +104/-26. Patch commit 8d32cf1448a316c000b5fee1891c0cd9f5f9b830, Git blob f2c492ee09c0b3538d406b2d9ecbb117492074f2 equals local git hash-object; SHA256 af373c1ccf532d674dc4e35e77299fca5a27b8c8cf4fe499abe4c4f7e6246485. Manifest 115afbbed5fb711dbaf6149ba64435281ad90731df0ed7f5cf22496bbe9fbcd2. Forward/reverse git apply check PID30408 exit0. All baseline source hashes and preceding stage pins verified. Fresh census zero, previous scratch absent, one new scratch C:/Users/piski/AppData/Local/Temp/PWG-NP131-ASSET-01, stage PID26248 exit0, 115 native pins, preflight SHA 8d0f2e5e57135f962223ec6200ef3d1df3efde7364cdaed65f13a6169860962e, C free46,053,068,800 B (>40GiB before full build). Actual UBT session5560, Box2D3.2.0, native AST_V1_18Editor Win64 Development, logs scratch/UBT.log and build.stdout.log. BUILD_RUNNING; slot occupied. Do not interrupt.

After both native links and exit0, preserve DLLs + manifests, qualify exact asset inventory, measure free>=29GiB before native MP, reproduce same cold auto-fixture/loopback profile with client sliced flag, actual native trace net,NetworkPrediction,bookmark. Compare actual SP/AP 48/48, phase timings and FlushAsyncLoading during rig prep, NP131; no attempt to use ordinary input until existing controller is genuinely interactive, no writer receipt fabrication or F9 gate bypass. Prior gate not_interactive means movement cannot be accepted just because rig ready; active J3/TX1 separate. Preserve actual traces and compact logs outside scratch, close both exit0, check no links, remove exact own scratch after terminal trial, census zero. No D:/PWG deploy or backup changes. No Work/Codex. NP131 open.

## Effective source inventory
```json
{
  "base": "67e22271c4191f3d77b51ea3d90d9193f03634ea",
  "parent": "56219c5b1b9e3f0eac424ca0498f6e42c74f9038",
  "runtimeReceiptSHA256": "2fd6ab343ef52198784d19ece1c02bfc229ffcde22934fac12f4ae39d0f654b2",
  "inputs": {
    "Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset": "54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/AST_PWGv3.Build.cs": "14deb1be60704751a77739e2a831526f9850ef6b185cb5182b8b44143051c294",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp": "62d364b6f240d5304a054d2b54758919600e7078f7427ecfee86e5cca3001ba7",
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
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/PWGv3SandboxGameMode.h": "d0be0b5b1900bf0b6cd1987400316b6f3ac886b3dce6ce1bbed9122a24359243",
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
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatBodySolver.cpp": "30522217f0eb9cc1d2bd4bef8d4965c6f3d014da58f6041037c0aefaf0338261",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionReactions.cpp": "0ce6c8053d64d08d02f31dd291b4d93491d928a368b9d765c6593f4b18cf93a7",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatReactionCatalog.cpp": "e72dcdf8cfb476c828174a3cb3b88e62b941a495a7e114b23b31f47d593c7227",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatComponent.cpp": "edb0cd73cf6978cdc88c5ec523b68de3c8a05123ae391b37a8c6e30035799b08",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatMotionCore.cpp": "b6e430b898adaa7966b2da0a8b7fb40a63ac1e1e4d82d4eafc979b1899d1e464",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatRuntime.cpp": "31c63e53948788f9a4944d8b37ec3535ed0d0103876897ae8e2e34559427d9ea",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatBodySolver.h": "7c96c10fbf4e2f7fc89385d7bc658cd5194d546dc687f488560dca0ea720efd1",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatReactionCatalog.h": "9ad5e13d92a90964eecbcb554551960ba34baa8d852659c71078b4b85137f0fc",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/DirectionalCombatComponent.h": "7a3223a415c437a93fc21a26ad80738f4d3d0a8c134c0f3d88c75a3ad7df47c6",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionCatalog.cpp": "0aca739aaac7c415e919588d2b0c212b1958c4dc728c91ad09fb0c3c11eace87",
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatMotionCatalog.h": "1a02d9d10c0600525fac062c4ab5b192aeb9bd16db24ae19f405e94d9a63071a",
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionLibrary.cpp": "2d89e40abd107339570536da20133bae138a2c25522d5b63cf96f59d7e5bcada"
  },
  "changes": {
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatMotionCore.cpp": {
      "before": "8549c800afec42396b3209e924cb1d695d5ea366265d70917a76a98383a0b5f7",
      "after": "b6e430b898adaa7966b2da0a8b7fb40a63ac1e1e4d82d4eafc979b1899d1e464"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatBodySolver.cpp": {
      "before": "350da8af77653248196a45c0d9eda61ce10683a93e52c6f4b8acd6ff528c054a",
      "after": "30522217f0eb9cc1d2bd4bef8d4965c6f3d014da58f6041037c0aefaf0338261"
    },
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatBodySolver.h": {
      "before": "c27f253e1bd73634e09d173a59ef4ad8d8ff3a125bcdf1c7b952b076ff186d32",
      "after": "7c96c10fbf4e2f7fc89385d7bc658cd5194d546dc687f488560dca0ea720efd1"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatReactionCatalog.cpp": {
      "before": "3f4e5d6b8e072c2c6c3597fb033b28c7d2d37d4538e573b88beaf25280ab2815",
      "after": "e72dcdf8cfb476c828174a3cb3b88e62b941a495a7e114b23b31f47d593c7227"
    },
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatReactionCatalog.h": {
      "before": "e13ae5d407fedddc076e42f505b39539b37632eb8a518425c14aa45f15a7a023",
      "after": "9ad5e13d92a90964eecbcb554551960ba34baa8d852659c71078b4b85137f0fc"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionCatalog.cpp": {
      "before": "83e4ad86f8e6e8a40044241d0f793d0173ad89a4bbced354e656abfbc9be0d99",
      "after": "0aca739aaac7c415e919588d2b0c212b1958c4dc728c91ad09fb0c3c11eace87"
    },
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatMotionCatalog.h": {
      "before": "90be06d55767b1bcf37ae5bd48f9bef1a4a868e626fbfbf8f2107f350401b7b4",
      "after": "1a02d9d10c0600525fac062c4ab5b192aeb9bd16db24ae19f405e94d9a63071a"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionLibrary.cpp": {
      "before": "0fb47bf9b722aaf2996466d1c00f57c9c175916d5cedf4806ecec4da4c462d2f",
      "after": "2d89e40abd107339570536da20133bae138a2c25522d5b63cf96f59d7e5bcada"
    }
  },
  "overlay": {
    "Source/Sirroh_Reimagineg_v3/Private/Combat/DirectionalCombatMotionCore.cpp": {
      "before": "85d07f9b1a9a61e26c4f4c7d26767c7e665f288e04991f627211daf3e90b01a4",
      "after": "b6e430b898adaa7966b2da0a8b7fb40a63ac1e1e4d82d4eafc979b1899d1e464"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatBodySolver.cpp": {
      "before": "d993b0bbd043c63b08493c595a9ad59e9e0506ff75719b27a193939d920d5fea",
      "after": "30522217f0eb9cc1d2bd4bef8d4965c6f3d014da58f6041037c0aefaf0338261"
    },
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatBodySolver.h": {
      "before": "7a9b06b3a34e9bf81c5b8f9670e041556e9502034ce8b5ef90c4dfbbe5e6f6f5",
      "after": "7c96c10fbf4e2f7fc89385d7bc658cd5194d546dc687f488560dca0ea720efd1"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatReactionCatalog.cpp": {
      "before": "842cfc9fe5eea266ae335f6a57873a17568f9999bc36ce9d15af33c7d05b6610",
      "after": "e72dcdf8cfb476c828174a3cb3b88e62b941a495a7e114b23b31f47d593c7227"
    },
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatReactionCatalog.h": {
      "before": "dc4883792b7b9c4f0263395d80f25b6d2301d9e19da66ead0f6607d006b3f839",
      "after": "9ad5e13d92a90964eecbcb554551960ba34baa8d852659c71078b4b85137f0fc"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionCatalog.cpp": {
      "before": "83e4ad86f8e6e8a40044241d0f793d0173ad89a4bbced354e656abfbc9be0d99",
      "after": "0aca739aaac7c415e919588d2b0c212b1958c4dc728c91ad09fb0c3c11eace87"
    },
    "Source/Sirroh_Reimagineg_v3/Public/Combat/CombatMotionCatalog.h": {
      "before": "90be06d55767b1bcf37ae5bd48f9bef1a4a868e626fbfbf8f2107f350401b7b4",
      "after": "1a02d9d10c0600525fac062c4ab5b192aeb9bd16db24ae19f405e94d9a63071a"
    },
    "Source/Sirroh_Reimagineg_v3/Private/Combat/CombatMotionLibrary.cpp": {
      "before": "0fb47bf9b722aaf2996466d1c00f57c9c175916d5cedf4806ecec4da4c462d2f",
      "after": "2d89e40abd107339570536da20133bae138a2c25522d5b63cf96f59d7e5bcada"
    }
  },
  "patchSHA256": "af373c1ccf532d674dc4e35e77299fca5a27b8c8cf4fe499abe4c4f7e6246485",
  "status": "ASYNC_LEGACY_FALLBACK_STAGED",
  "build": "NOT_RUN",
  "mp": "NOT_RUN"
}
```

## Terminal native build and MP (supersedes BUILD_RUNNING)

Actual UBT session5560 exit0, 237/237, 311.60s. Game DLL fd67adcc41fc4a0ced956f5f95b6689edc2105d67ddb9322e7ae285ddd3a5ec0, plugin 957f3369a23fc7985982d77733c0945895163bffc089e87565e154e0ca512e57. Preserved verified artifacts in D:/PWGT/GP020NP131ASSETFLUSH01/BuildEvidence; verifier23480 exit0, build-manifest 05689b75c08b1b0d4ff1a5964568362355c055912b474b38316bdc4ab809ea9e, stdout be22f824565f7e1fdb54133b4d9ec5f4ca440eb090029699320bb119c3da282b, UBT 4bce6097e3ec582848d2e16bec75cda121ab833db39c99e39d18838d8e89db86. Asset staging PID12668 exit0, 9451 assets / 9718888461B, all 116 pins, exact map/pawn/material, inventory 06b081cf95991776738d44ee923e666ba77d4eb412ee9f72834d81eb93542508, receipt b5b4ba82499061406ab65e88debeae6703de3a5a4e6af60d6ee1b521568e9828. C after assets 32,309,121,024B; 9GiB allowance leaves >20GiB reserve.

One native MP trial, same auto-fixture/loopback profile as 94d610f6 (actual argv retained). Host session22188/PID23084 and client session8516/PID29700. Host fixture status0, client joined proper map, candidate DLLs actually loaded, both roles C_INPUT_READY. No writer observation, J3/TX1 absent, J1 interactive not demonstrated. No physical input sent; movement NOT_RUN. Both roles normal exit0.

**FAIL_NP131_PRE_J3_AP_ASSETS_HITCH_SP_REDUCED.** Client raw lines2458–2459 rig begin frame158 04:21:09.227–228 UTC. SP phase1 0.023ms, 11 0.000ms, primary metadata12 0.429ms, other13 0.460ms, defense14 0.000ms, Queue15 1.522ms; required54 fallback candidates200 total254. Queue log 04:21:09.363 UTC frame161; immediately following FlushAsyncLoading(485) 255 queued packages, 0 async packages at 04:21:09.364 UTC line2477. NP131 line2485 frame162 04:21:11.072 UTC. SP resident selections phases16/17/18 0.490/0.538/0.000ms. AP role2 max operation phase1 1583.118ms, max slice1583.119ms, primary1 other1 reactions48/48 ready1 elapsed15871.7ms; SP role1 max operation phase15 1.522ms, max slice2.490ms, primary1 other1 reactions48/48 ready1 elapsed16432.9ms. Prior SP max1786.664ms AP2.161ms. Thus explicit SP synchronous probe removed, measured SP preparation no longer stalls, but AP retains synchronous Assets branch and now exhibits 1.58s stall. Strong evidence AP's synchronous path can flush SP's queued assets; exact individual call/package not traced. Next minimal code change extend resident metadata/async path to both AP and SP in existing opt-in client startup, keeping role invalidation and authority/default behavior unchanged. Do not claim engine-wide flush eliminated or NP131 fixed; no new build in this terminal report. Scope movement requires independently proven normal J1 interactive gate, no bypass. Prior TX1 mechanism not exercised.

Evidence D:/PWGT/GP020NP131ASSETFLUSH01/MPEvidence: runtime-result.json SHA256 96ddff3605932edbbd30b75b282d50018e66024bacbf40078c145ac099474d69, host excerpt ffad02369e5ebc530503bb9ac7f139a6a8816463f8fb6e098e4ce1b666618666, client excerpt 59cc9b37824ebd2d87acdd36aa167d912a08ad18878504facdfeba1f053b6538, host.utrace feb93888bfbb842791bd2d18e33d5e7963f16db871ef21bb58a5e3782c3689e9 (4983403B), client.utrace 18f6e652cf0f4f1d7ca0b65d69b850a6bd6af0fce9bdeadc786ea880509f95b9 (2045303B), both trace and manifest hashes read back. Preservation verifier exit0 (PID23084 reused by Python after UE exit; host session22188 independently exited0). Original baseline source and DLL/map/pawn hashes unchanged. Scratch 11457 files / 13744980633B, no reparse points or hardlinks; C before cleanup 32,290,537,472B. Exact authorized scratch deleted, Path not found verified, final C free46,063,812,608B (~42.90GiB), D free39,333,842,944B (~36.63GiB), census0. RELEASED. No deploy D:/PWG, backup, refused script, Work/Codex. NP131 OPEN.
