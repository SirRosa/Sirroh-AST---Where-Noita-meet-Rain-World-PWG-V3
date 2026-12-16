# GP-060: rule-generated terrain (not the authored regression view)

The earlier wide cross-section, its neighboring contrasting formation and the walk/tour test are deterministic *authored development fixtures*. Keep the receipts to verify locomotion and field rendering; do not use them as evidence that the game generates a biome. The phase plan requires seed-and-rule-driven geometry: shared portals, chamber graph, constrained traversal and organic material masks, followed by gameplay and visual acceptance.

## Actual generated path

- G2 now chooses the number, position and aspect of chambers from seed and sector. Edges connect seed-selected sites and use a real graph chord, with explicit drop/return roles and immutable shared portal coordinates. Neither the old skyline knots nor fixed chamber locations are used in this mode.
- G3 builds material from that graph, carves variable chambers and retained clearances, and uses the existing field/owner to produce collision/renderer input.
- Head `adb7e2b` ran in Unreal as `GP060-Rules-8924701e`: seed 847, five and three chambers, 32 and 28 directed route segments, 337 contour runs, actual 1280×720 pixel witness PASS, standing pawn +95.993 cm, native exit 0, original save hashes unchanged. This proves real field activation and standing support, not all generated routes.
- Offline `ed4af41`: eight seeds × two profiles, eight distinct graphs and occupied-cell fingerprints, different chamber/edge counts and physical standing capsule sweep through their canonical internal opening in both directions. The pilot did not test a random distribution of every world, and did not verify native gameplay on all eight.
- `56351d1` separates horizontal geological families from depth layers. Shapes vary from wider erosion chambers to steeper, narrower fractures near the adjacent family while canonical sockets still agree. Surface cave row now limits near-roof horizontal portal elevation and keeps non-entrance rock cover. The eight seeds in both profiles still pass sampled roof, physical portal body clearance and the original budget. Actual Unreal `GP060-GeneratedBiomes-b8648919` verified seed 847: 3/4 chambers and 24/32 directed route segments across eroded/fractured families, 273 contours, real standing at z=95.993 cm, J2 PASS, native exit 0 without changes to the original saves.

Next: variation proof in the native scene across more recipe seeds, then real input through generated terrain, not repeated walking tests on the authored fixture. Native no-save restrictions and canonical field/renderer admission stay in place. Seeded goals, density profiles, destruction and MP acceptance remain separate; no artistic or stage completion claimed.

## Wider sampling

A deterministic extended batch sampled 40 seeds × 2 profiles. 40 distinct chamber layouts and occupied-cell fingerprints; all sample pairs retained non-entrance roof, same canonical portal on both sides, actual 30×86 cm standing-capsule clearance in both directions at their shared opening, and admission below/equal to the original 512-run cap. Relevant limits: this is a physical test of an opening per pair, not a complete route or a statistical guarantee for every generated world. Near-cap candidates are present at 256/5; retain the bounded detail policy.

Native mode now accepts an explicit **material recipe** seed (and profile) only in the existing Developer no-save fixture. The sandbox/session itself retains its required seed 847 and original writer/authorization checks. Both values are logged to ensure nobody confuses recipe testing with a changed session. Recipe 1415 at 128/10 and recipe 3367 at 256/5 subsequently stood successfully. Native surface walking/stopping succeeded with recipe 11 at 128/10 and 3367 at 256/5; the latter also passed after anchoring horizontal routes and pruning detached internal debris.

## Validated entrances (not full-route acceptance)

- `433db13`: sample of 40 material seeds, two supported profiles. The original mouth has a clear supported drop in 14 of 80 individual cases, or 6 seeds on both profiles. Deterministic bounded alternative mouths before publication improve this to 23/40 seeds on both profiles; 17 were rescued, 17 were rejected. Selection uses the same candidate index at both profiles and never moves an underground horizontal portal. This is measured body clearance and support, not survival, full approach, exit/return, or world acceptance.
- Native Development build succeeded. Within Developer no-save scope, `GP060-ValidatedEntrance-847-128-30ddfff2` installed the chosen variant 2, local arrival x=210.00, expected center z=-583.95 cm, real geometry rendered (J2 PASS), starting pawn standing, exit 0, original hashes unchanged. The pawn did not descend in that smoke run.
- Added a separate opt-in real-input trial: travel from the default pawn position toward the selected actual mouth, release on the approach, and require real standing near the predicted arrival below the surface. No teleport, no artificial platform, no change to fallback live mode. Accept only the measured result of the run, not the presence of the harness.

## Remove additive floor volumes

The first live attempt `GP060-EntranceGameplay-847-128-b1e13518` used real input to reach the cave lip; release around x161 with ~294 cm/s lateral momentum overshot the previously measured vertical drop, fell out of the region and produced native controlled status 43; the wrapper's generic zero did not make this a pass. Original save hashes unchanged.

Paweł rejected the added straight shelves. They are deleted from the procedural plan, not retextured or rounded into another type of insert. The legacy authored fixture remains separate. Current procedural plans only subtract clearance and organically carve the original material; no generated support/material volumes. Extended 40 × 2 passes distinctness, inner seam clearance, roof preservation, bounded contours, no detached strictly internal components, and the no-insert assertion. The actual natural landing gives 9/80 original cases, and 10/40 seed pairs after common alternate selection; **30/40 seed pairs not accepted**. Proof is offline geometry, not game traversal. First retest uses a true supported seed and ordinary analog input, then distinct terrain profiles; the rejected candidate geometry is not the final look. Local trial of tapered floors was abandoned and not committed.

## Subtractive shallow approach

Baseline `a1e2cec` compiled and loaded with no added platforms; the exact J2 frame for `GP060-NaturalEntrance-11-128-4ba93f09` confirms visible former brown bars are absent. The native body reached the mouth at x278.02 with lateral velocity 375.60 cm/s; reducing analog magnitude did not prevent overrun and native controlled result was 43. No gameplay pass or save change.

The candidate derives one shallower approach chamber under a retained roof, before the deep network. It only subtracts matter. Extended 40 × 2 passes core assertions; common natural landing count improves from 10/40 to 23/40, 15 rescued by alternate mouths. Remaining 17 seeds rejected. Test is offline geometry and does not guarantee controllable traversal. Optional gameplay witness uses ordinary A/D while airborne to check existing steering, not edits to the movement model nor any positional or velocity snap.
