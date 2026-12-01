# GP-030-A / J1 checkpoint 01
Status: PARTIAL_OFFLINE — FIELD_CANDIDATE_CI_PASS; NOT J1 COMPLETE. DEC-007/009 execution, GitHub/CI only; checkpoint at the 15-minute boundary. No local slots used, no main or integration-branch writes, no new approval requested.

## Coordination
D4 shared declaration received at 3023a32fdcf8680109c832fe600c894a2f390263, exact blob 085b842ca8afb7b21d02111c5122e3bcc13d0e59. Read-only pin on A branch; D4 remains sole writer to work/gp-030-gp020-f23. A response 9a912d112c2accd20cf6cafa0e8042fc2f65e990. No independent declaration or fake permit. D4 may inspect/test the field candidate at the tested SHA below; this is not the final A integration handoff.

## Evidence
Branch work/gp-030-a; base c9a48e2109d818550c32426309bcad15d0837e5d; tested source ededb55863208a8f922b851224cac4c08737659e. CI https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46574726096 SUCCESS. Linux job 142394246738 (ASan/UBSan), Windows job 142394246365 (/W4 /WX), benchmark 142394246652 SUCCESS. Each OS: foundation 24515, consumer 85, lifecycle 190, isolated J1 preparation 32862, J1 owner 25; 57677 checks total, 5/5 CTest targets. Identical initial canonical SHA256 on both: 1ead3833cb7763491b3c723bc7e19423b9948fefdcd831cc29f64ebe33c73d9f. Earlier run 46573582105 failed C++20 deprecated atomic shared_ptr operations; fixed in e0c7d35831b4df4afea5814e3e110effef96d67b using C++20 atomic specialization and C++17 fallback, no warning suppression; run 46574150215 SUCCESS.

Implemented: bounded explicit halo two-owner removal preparation with immutable root capture, canonical SHA256, exact material sink counts, derived render/geometry from same candidate, descriptor invalidation, one private Lifecycle-backed owner, actual asynchronous dispatcher/mailbox, cancellation/retry, dedup/high-water, receipt validation, private tick binding, preallocated seal/finalize and sole CAS implementation. Isolated tests cover preparation, async/cancel/digest; D4 capability minting and joint commit/receipt/CAS behavior require combined tests and are not proven by this run.

## Exact A candidate delta
Paths below relative to Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/ unless full Tools path. Old blob -> tested blob; NEW means absent at approved A baseline.
- Field.h: 24e052900c9cc1c55a719f611bb87fdc00436e6b -> d9fe68feb7aafe20507c9de3b87f222eb779739a
- LifecycleA2.h: a3699c9a9e3f405ed9aac2bb3b83b78f22dcf8fc -> e06f734de0aa87287ae89411a8238bf4d52b5ef9
- Publication.h: e0bb6f10c85757c47bf2bce4af5400117d3e1366 -> 0c29fabbf36b43e4710543cc9d26a936aa9a7883
- J1DigestA.h: NEW -> 1da2c383171118dc405dfc582b94ff1b37d99c48
- J1FieldOwner.h: NEW -> 402379543cf0519f9fe45107f26defd9818a7a8c
- JointFixtureA.h: NEW -> 7b1e1c89f08a8c6dc7026c8f41bdd770be9e70e8
- Tools/GP-030/CMakeLists.txt: 0e42fad0c28b901a2c2d85ed319baca9a46cf603 -> 732fc7af7858c83a510c761b2670dbe164c5cf5a
- Tools/GP-030/J1OwnerTests.cpp: NEW -> 67a698a81bf553f18969987ad3a60c7a62b36c33
- Tools/GP-030/J1PreparationTests.cpp: NEW -> b70d4fc7e4f01bd3758b248c3718791573394a52

D4-owned Integration/GP020GP030J1.h is NOT an A delta/import; identical pin already supplied by D4. Coordination reports are evidence, not source imports. D4 must reconcile harness composition on integration branch, not blindly overwrite its changes.

## Remaining work / direct D4 coordination
A3 preview still uses active root/immediate Clear; no J1 IRenderOwner or UE Tasks dispatch adapter delivered at this checkpoint. Implement hidden staging from exact ContentLease, discard without touching old view, bounded owner-thread finalization and retire. If using FRenderCommandFence, RenderCore is missing from current module dependencies; D4 as integration writer should handle necessary Build.cs dependency (no A edit to shared/protected composition). Render-thread fence is not first displayed frame or GPU proof. Visibility changes potentially allocating/enqueuing must stay outside the no-fail CAS section with D4 gate closed until coherent presentation. Do not equate modeled readiness with actual UE. D4 combined tests should cover permitted binding at N+1, mismatch/rejection retention, one CAS and exact receipt identity, dedup/retention, gate and solver coupling. No combined CI, UE compilation, runtime, native traversal, GPU display or J2 acceptance claimed. No user/conductor approval needed for continuing within existing allocation. Next A implementation checkpoint: renderer and UE dispatcher, then final exact manifest to D4.