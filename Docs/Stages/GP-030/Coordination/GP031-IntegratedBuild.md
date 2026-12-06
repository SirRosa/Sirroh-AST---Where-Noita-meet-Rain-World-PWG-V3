# GP-031 integrated build — RUNNING

User directly authorized shared incremental full PWG build. NeoStack accepted scoped native compile/ABI at e5877d16839572d92180bb1204be68cc8d3187e4. PWG compiler repair scoped native compile PASS at 8374fc41d6fe48926a3111c6f082f33a47b2caa6; both owners previously released slot. Physical preflight empty; four PWG source postimages and current NeoStack core hash verified. Existing game/plugin/NeoStack DLL SHA256 and timestamps captured to pre.json.

Started 2026-12-06 19:05:27 CET, ReMCP session 35536. UBT AST_V1_18Editor Win64 Development -Project=D:/PWG/AST_V1_18.uproject -gather -NoEngineChanges -NoHotReloadFromIDE -MaxParallelActions=2. No source changes, no clean, no Work/Codex. Shared UE/BUILD slot occupied by this session; no parallel compile/editor. Logs D:/0 Sirro/Reports/GP-031-NEOSTACK/Integrated-20261206-190527/{ubt.log,build.log,pre.json}; exit.txt/post.json written after terminal. Full build outcome pending; not runtime acceptance.

## Attempt 1 — configuration mismatch, terminal exit6

Session 35536 exited 6, 88/91 operations, 170.24 s. All observed NeoStack link actions passed; seven PWG error entries stem from selecting default Box2D 3.1.1: J3D8ComposedCompileProbe.cpp:15 C1189; PWGv3DynamicPlayground.cpp:1069/1086 C2065 UNetworkPredictionWorldManager and cascading C2672/C3536. AST_PWGv3.Build.cs explicitly reads PWGV3_BOX2D_VERSION, defaults to 3.1.1, and enables the 3.2 integration and NP declarations only for 3.2.0. Shared.rsp confirms Box2D-3.1.1 include. No source fixes needed for this observed mismatch. Prior scoped TU verification used original 3.2 response files. First build omission of required environment is operator error. Game/PWG/NeoStack core DLL pre/post SHA256 identical; UBT log SHA256 B63CC1B62627B2CB89824E1CFBFE8EC0BD11857018E9D7A2BEE6D823025056F0.

## Attempt 2 — pinned configuration running

ReMCP session 26772 launched 19:08:59 CET after confirmed free slot. Set process-local PWGV3_BOX2D_VERSION=3.2.0 and verify existing PIN 178495ba35695aefe9c321e569d2277f06db3b90 and library presence. Same full build with -ForceRulesCompile to regenerate selection. No source modification. Evidence D:/0 Sirro/Reports/GP-031-NEOSTACK/Integrated32-20261206-190859. Slot remains reserved; await actual terminal. No duplicate build.
