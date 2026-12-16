# GP-060 — generated valley slice, development evidence

This test is the actual generated cell field, not the GP-050 course with a roof overlay. It uses the same canonical field owner, collisions, texture upload and physical AST pawn. No second renderer, copied scene, production save or multiplayer acceptance.

## First playable revision: 939c556

- UE build succeeded. Native standing support was observed at x=-400 cm, top z=10 cm, with the captured 30×86 cm standing capsule. The actual 1280×720 rendered-pixel witness passed and the authoritative scene became interactive with 225 contour runs.
- The pawn walked from -400 to -1105.652 cm in phase 3. It subsequently went off the left landmass, fell and hit the native domain bound (exit 43; the launcher exit 0 does not override the native result). Do not count the complete GP-050 route as passed.
- Both original save directories have unchanged hashes. Native evidence: `Saved/ChatGPT/PWGv3/GP-010/GP060-Relief-e2d63ae4/GP-010-B/roles/standalone/1/UE.log`, actual J2 and gameplay captures adjacent under `Saved/ChatGPT`.

## Revised cave boundary: ccc2a1f

- A selected underground portal opens to the surface; the top region is now open air, not a second cave grid. The other vertical portal no longer makes a shaft through the left surface. The viewport includes the underground silhouette for this diagnostic only.
- Opposing portal states match; surface structure confirmed from x=-1240 to +400 cm on both profiles; standing spawn and capsule sweep pass on both. Contours: 215/512 (128/10), 402/512 (256/5). Default region graph regression: 31,775 checks. Unreal built successfully. The pawn stopped and reversed on the left. It later fell through the right-hand opening without landing; native exit 43. The user rejected the block-like silhouette as a basis for further visual work. Do not retain it as the valley's design.
- Do not interpret the legacy automatic step route as the design contract for the right-side entrance. Report surface traversal, actual descent, standing support below and return separately. This first silhouette is not visual acceptance. No automatic PASS on save/restart, MP, destruction, second biome or final art.

## Single-mass sloped cross-section: 0d5093a

The old arrangement has been replaced for this development case, not coated with new textures. A physical section with an irregular valley, a downward route under the rock rim, and connected, skewed chambers now produces the field. The first set of cross-section knots is provisional and hand-directed; full seeded region composition, second-biome variation, final visuals, destruction and MP acceptance remain outside this result.

Offline with native capsule size: all 32,889 solid cells belong to one connected component at 128/10; all 131,556 belong to one at 256/5. Both prepare exactly 312 contour runs under the existing 512 limit. Continuous capsule clearance passes downhill and uphill across a 351.5 cm difference in the physical approach; that is geometric evidence, not actual walk results. `Tools/GP-040/G6ValleySilhouetteTests.cpp` reproduces it. No change to existing external ownership, renderer or normal production startup.

Unreal compile corrected and succeeded in `GP060-Clementine-BuildSculptedValley2.log`; run `GP060-Sculpt-22978885` reached a real stop in the cave (x=982.268, z=-514.007 cm), but hit the return lip and failed phase 7 with native exit 44. Initial saved games remained unchanged. Old GP-050 endpoints are not acceptance criteria for this profile.

## Full return, narrow physical section: 6a61aed

After extending the usable cave floor past the observed landing, the real pawn descended twice and returned once. On profile 128/10: stopped at x=1108.071, z=-374.006 cm; walked back up to x=-646.187, z=165.756 cm; descended again to x=1089.885, z=-374.000 cm. `GP060_VALLEY_RESULT complete=1 descent=2 return=1`; native exit 0; exact rendered-pixel witness passed and original save hashes were unchanged. Full log: `Saved/ChatGPT/PWGv3/GP-010/GP060-Landing-d303c9c3/GP-010-B/roles/standalone/1/UE.log`. Offline capsule clearance also passes in both profiles. Do not equate this with a biome being ready, or repeat the unchanged narrow route.

## Wider prototype: 8ebfdcdd1129aac0659f6d4b01c65cae4624db75

New 51.2 m cross-section with a central valley, a western undercut and two joined levels under the eastern ridge. Offline 128/10: all 9,649 rock cells are connected; the lower eastern chamber joins the upper; 438/512 contour runs; four owners and 18 resident chunks. Existing owner budget unchanged. Wide Unreal presentation is a separate no-save proof through the normal owner and render gate; wider route, second profile runtime, destruction, multiplayer and final aesthetic acceptance are not implied.

## Full wide view, deeper shoulders: bb860ff

The improved 51.2 m layout is an actual 1280×340 Unreal view, not a rescaled narrow test. The greater shoulder height preserves the central low spawn and makes the western undercut and linked eastern galleries readable. On profile 128/10: single rock mass (15,704/15,704 in the offline material check), 270/512 real contours after the existing detail fallback, real field standing floor at +20 cm, pawn z=105.993 cm, J2 rendered witness passed, native exit 0, original save hashes unchanged. Run GP060-DeepWide-b066c390, `Saved/ChatGPT/PWGv3/GP-010/GP060-DeepWide-b066c390/GP-010-B/roles/standalone/1/UE.log`; exact screenshot under the same run in `Saved/ChatGPT/StepCourseAuto/phase-02-wide-landscape.png`. Report and frame sent at about 10:53 CET. This is not a new art criterion, not proof of wide traversability and not a complete biome.

Wide-lower route candidate d6bdb471f7b089e018e4fb6df93466d57a40a16c uses actual input to stop in the west and east lower galleries, with physical X/Z and velocity requirements, no teleport or production edits. It is not a test of climbing between the lower and upper galleries. Build succeeded; active run GP060-WideWalk-8836b296.
