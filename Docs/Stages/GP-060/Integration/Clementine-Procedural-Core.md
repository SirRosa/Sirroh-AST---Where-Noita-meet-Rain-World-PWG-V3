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

Native mode now accepts an explicit **material recipe** seed (and profile) only in the existing Developer no-save fixture. The sandbox/session itself retains its required seed 847 and original writer/authorization checks. Both values are logged to ensure nobody confuses recipe testing with a changed session. Next native samples: recipe 1415 at 128/10 and recipe 3367 at 256/5 (pending).
