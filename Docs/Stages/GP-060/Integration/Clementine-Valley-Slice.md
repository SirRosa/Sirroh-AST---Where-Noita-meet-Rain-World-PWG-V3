# GP-060 — generated valley slice, development evidence

This test is the actual generated cell field, not the GP-050 course with a roof overlay. It uses the same canonical field owner, collisions, texture upload and physical AST pawn. No second renderer, copied scene, production save or multiplayer acceptance.

## First playable revision: 939c556

- UE build succeeded. Native standing support was observed at x=-400 cm, top z=10 cm, with the captured 30×86 cm standing capsule. The actual 1280×720 rendered-pixel witness passed and the authoritative scene became interactive with 225 contour runs.
- The pawn walked from -400 to -1105.652 cm in phase 3. It subsequently went off the left landmass, fell and hit the native domain bound (exit 43; the launcher exit 0 does not override the native result). Do not count the complete GP-050 route as passed.
- Both original save directories have unchanged hashes. Native evidence: `Saved/ChatGPT/PWGv3/GP-010/GP060-Relief-e2d63ae4/GP-010-B/roles/standalone/1/UE.log`, actual J2 and gameplay captures adjacent under `Saved/ChatGPT`.

## Revised cave boundary: ccc2a1f

- A selected underground portal opens to the surface; the top region is now open air, not a second cave grid. The other vertical portal no longer makes a shaft through the left surface. The viewport includes the underground silhouette for this diagnostic only.
- Opposing portal states match; surface structure confirmed from x=-1240 to +400 cm on both profiles; standing spawn and capsule sweep pass on both. Contours: 215/512 (128/10), 402/512 (256/5). Default region graph regression: 31,775 checks. Unreal built successfully; real traversal test running.
- Do not interpret the legacy automatic step route as the design contract for the right-side entrance. Report surface traversal, actual descent, standing support below and return separately. This first silhouette is not visual acceptance. No automatic PASS on save/restart, MP, destruction, second biome or final art.
