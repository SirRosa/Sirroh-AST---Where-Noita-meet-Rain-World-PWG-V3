# CP248 — GP-040-A16 / LEDGE + WORLD / independent slot
2026-12-08 Europe/Warsaw. Continuation from CP242 a264457f54e70dcc346ef529d61584bcf25f4dba. DEC-040-024, assignment A16 and current AGENTS read. No NP:131 reopening, no CP237 motor repetition, no CP78 bypass, no NeoStack/IK/RIG overlap.

## Commits and independently executed evidence
| CP | Commit | Result |
|---|---|---|
|243|2433591d01bdf6e9681afc820724f373da9de8fe|Portable hosted CI introduced, exact plugin Box2D pin 178495ba35695aefe9c321e569d2277f06db3b90. Run 48112262518 job 147640200282 SUCCESS; 142 style checks.|
|244|6af915abf6bdf2a942107f4529b99c66bd3a8026|C04 fix: nonzero path had been passed to instant sweep, which rejects such paths. Discover both authored Braced-up 36/38 offsets, recheck actual selected terminal with exact frozen capsule pair and terrain path, preserve scheduled root witness and predecessor. Run 48112501357 job 147641077600 SUCCESS; 154 checks.|
|245|9abf7de7e6b43c52302a07c7c87279b8ad6e266f|C11/C14/C19: exact canonical shape signatures sorted instead of exhaustive pair matching; reject duplicates, ghost/friction/orientation mismatch, preserve actual binding. Run 48113124190 job 147643251018 SUCCESS, 154+298 checks.|
|246|f004881ab8f23894c7b1ceee307fcbf61e891c6d|C11/C14: exact relative sweep of two upright capsules with certified chord error; reject inconsistent rotation and mismatched querying capsule center at same tick. Run 48113861989 job 147645861017 SUCCESS; 154+334 checks.|
|247|07ab9220492e36bf9d472f8b771faa981565fa0a|C11/C12 witness: compare body and POI points and v+omega*r at five parameters each against actual native rotating Box2D body and restored receipt. Run 48114431328 job 147647873455 SUCCESS; 154+538 = 692 assertions, 2/2 CTest targets.|
All runs: https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions . Final source run: https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/48114431328 . Build is portable hosted Ubuntu, NOT UnrealBuildTool/UE/MP/visual. Actual native J1/CAS and Box2D, mock render backend, authored test bindings (not production POI admission). No new solver/writer. No blanket acceptance.

## C19 measurement, CP247 runner
Same physical area at 128/10 and 256/5; sparse vs extra 32 rectangles.
| profile | runs | former exhaustive pair count | sort comparisons | exact pair checks | full movingFrame p95 us (20 samples) |
|---|---:|---:|---:|---:|---:|
|128/10|71|5041|902|71|11.323|
|128/10|199|39601|4764|199|36.550|
|256/5|71|5041|902|71|11.227|
|256/5|199|39601|4764|199|37.185|
Former count analytical from previous loop; not timed former implementation. Sort comparison costs not necessarily equal to former matchesShape calls. Not UE frame time, memory, retained leases or actor count evidence.

## Staging (no deployment)
D:/0 Sirro/Reports/GP-040-A/CP246-Stage contains exact CP247 changed source/test/workflow blobs relative to CP237. CP246-stage.py initial validation stopped on absent local NativeMovingTraversalTests.cpp; CP246-stage-test.py explicitly stages its complete verified GitHub blob (no live file created). PID42428 exit0. CP247-stage.py PID32780 exit0 updates only staged test. All four live source preimages checked before writing isolated copies:
- Runtime32.inl 46d1f80b9921eab5f3774bc361fd48431a399894 -> bf78e639f346489c3621713ee0eba010ed2df0ce
- BoundFieldTraversal.h 78265677a76c1fa5db124ba21c67fa0d68686a57 -> 54978900c7a05328bd23f5447070d4da7f460ab4
- NativeMovingTraversal32.h e3732abae8f9969dd7334e572b5b0e8ba7eee951 -> d10fbd36c1043be4a750dd3bbfc0f276093aca8a
- MovingFeatureView.h 962d098d88d1347deedd762f14d2ee409f9ed3a6 -> ec34dd41de6916b75448c4b772004d354bb33bac
- NativeMovingTraversalTests.cpp 295b34207d6036f5338fb99b8a8562842411cc8d; LowerDropStyleTests.cpp 7273942ebf5cd9c69d6ea8852d0a4de033b1990f
- CMakeLists.txt c7c3032a3f1b60e1c48f0aa67cb310badd6b0da5; gp040-portable.yml 55dad834d76868913ce96e9afe4fc7885d37b10c
Live D:/PWG not modified by A16; no main changes.

## Remaining
C04,C06,C07 native geometry regression PASS_SCOPED; UBT and real AST chooser/BPC/MP still NOT_RUN for staged delta. C04 36/38 only; other authored rows not guessed. C08 CP242 static XZ limitation unchanged. C11/C12/C14 portable native provider evidence expanded, actual game integration and joint/support action/release still open. C19 measurement scoped. C01/C02/C05/C09/C10/C13/C15/C16/C17/C18/C20/C21/C22 unchanged; C03 NeoStack separate. No stage 040 FINAL.
Production C11: live headers UPOIStateComponent and APOIGenerator own persistence (module namespaced PersistentKey is private); UPOIMovingTraversalComponent uses existing Mover/warp component tracking, not authoritative GP020 target admission. TerrainCatchObstacles32 still explicitly accepts only two capsules, no groups/joints; do not extend empty-complete inventory to other modes. AttachedFixture32 semanticFeature refers to mount; no implicit ledge capabilities from dynamic solid or raw body ID. Need trusted authored owner-to-native body/shape/feature binding and historical command/wire admission before real moving support actions. Preserve legacy v2 Mover path; no second writer.

## Slot / next
User specifically reserved first safe UE/BUILD window for NeoStack. A16 did not use local UE/build; only hosted CI. Do not infer completion of NeoStack from process census. Continue offline C11/C17/C18 where independent; after explicit return of slot, verify preimages again, backup and deploy owned deltas, compile and run real input acceptance. Parallel K8C permitted.
