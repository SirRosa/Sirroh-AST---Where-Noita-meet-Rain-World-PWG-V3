# GP-031 integrated build — RUNNING

User directly authorized shared incremental full PWG build. NeoStack accepted scoped native compile/ABI at e5877d16839572d92180bb1204be68cc8d3187e4. PWG compiler repair scoped native compile PASS at 8374fc41d6fe48926a3111c6f082f33a47b2caa6; both owners previously released slot. Physical preflight empty; four PWG source postimages and current NeoStack core hash verified. Existing game/plugin/NeoStack DLL SHA256 and timestamps captured to pre.json.

Started 2026-12-06 19:05:27 CET, ReMCP session 35536. UBT AST_V1_18Editor Win64 Development -Project=D:/PWG/AST_V1_18.uproject -gather -NoEngineChanges -NoHotReloadFromIDE -MaxParallelActions=2. No source changes, no clean, no Work/Codex. Shared UE/BUILD slot occupied by this session; no parallel compile/editor. Logs D:/0 Sirro/Reports/GP-031-NEOSTACK/Integrated-20261206-190527/{ubt.log,build.log,pre.json}; exit.txt/post.json written after terminal. Full build outcome pending; not runtime acceptance.

## Attempt 1 — configuration mismatch, terminal exit6

Session 35536 exited 6, 88/91 operations, 170.24 s. All observed NeoStack link actions passed; seven PWG error entries stem from selecting default Box2D 3.1.1: J3D8ComposedCompileProbe.cpp:15 C1189; PWGv3DynamicPlayground.cpp:1069/1086 C2065 UNetworkPredictionWorldManager and cascading C2672/C3536. AST_PWGv3.Build.cs explicitly reads PWGV3_BOX2D_VERSION, defaults to 3.1.1, and enables the 3.2 integration and NP declarations only for 3.2.0. Shared.rsp confirms Box2D-3.1.1 include. No source fixes needed for this observed mismatch. Prior scoped TU verification used original 3.2 response files. First build omission of required environment is operator error. Game/PWG/NeoStack core DLL pre/post SHA256 identical; UBT log SHA256 B63CC1B62627B2CB89824E1CFBFE8EC0BD11857018E9D7A2BEE6D823025056F0.

## Attempt 2 — pinned configuration running

ReMCP session 26772 launched 19:08:59 CET after confirmed free slot. Set process-local PWGV3_BOX2D_VERSION=3.2.0 and verify existing PIN 178495ba35695aefe9c321e569d2277f06db3b90 and library presence. Same full build with -ForceRulesCompile to regenerate selection. No source modification. Evidence D:/0 Sirro/Reports/GP-031-NEOSTACK/Integrated32-20261206-190859. Slot remains reserved; await actual terminal. No duplicate build.

## Attempt 2 terminal — stale graph

Session 26772 exited 6 after 5.36 s; cached UBT makefile still selected Box2D-3.1.1 despite environment change and ForceRulesCompile. No source changes. Changed approach rather than repeating unchanged invocation.

## FINAL — INTEGRATED_BUILD_PASS

Session 36984, 19:09:58 CET, process-local PWGV3_BOX2D_VERSION=3.2.0, verified pinned library; full AST_V1_18Editor Win64 Development build with -NoUBTMakefiles -ForceRulesCompile -NoEngineChanges -NoHotReloadFromIDE -MaxParallelActions=2. Regenerated shared response file explicitly selects Box2D-3.2.0/include. Actual terminal exit 0, Result: Succeeded, 20/20 actions including AST_PWGv3.lib, AST_PWGv3.dll and target metadata, 172.00 s. No C++/link errors. Both previously failing TUs passed. Fresh PWG DLL SHA256 E7E68D9417D569C63279AA156B41A682CBDC7A9F35A7E5E9F3C2AD0139426BC6, UTC mtime 2026-12-06T18:12:50.0232280Z. Previous SHA 812522C383ABC49AC227600984B57341CA78B45C222B3783CDA8A402F078B9A8. Game DLL remains F4D5F7C1091FE8DACDE0838B61EE72453363A55E1AA37597BC379F36B477A629 (incremental build did not relink it); NeoStack core remains 3C71B3D5F450244220F69A8A3C7F8BC7BC007155289294D866E9F1D9809E85D5. Evidence D:/0 Sirro/Reports/GP-031-NEOSTACK/Integrated32-FreshGraph-20261206-190958. UBT log SHA256 6673F70BB8201DE81C7C8E399A9A6F8307CE11D7C15007535A320DE1BCFD6580. Physical build process census empty. Slot released. No source edits in integrated-build task, no Work/Codex. Runtime/MP/NeoStack functional tests NOT_RUN; Tester04 should use new PWG DLL for coordinated runtime acceptance.
