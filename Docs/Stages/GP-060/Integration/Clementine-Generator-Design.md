# GP-060: generator design candidate (128/10)

Approval gate (Paweł, Dec 16 at 12:02 CET): first prepare and present actual generator output; no new terrain or UE gameplay tests before his approval. Do not work on 256/5 now.

Render-only cross-sections v4 delivered: three independent recipe seeds (11, 722, 3367), each 51.2 by 32 metres, same scale, no art or collision claims. The images use the actual pre-publication material mask. Dark = native rock; light = sky and carved space. No screenshots of old manual fixtures and no generated added floor/platform matter. Rim shading is only to make edges legible. The preview compiled and generated the three displayed samples without launching Unreal or executing terrain tests.

Rules under consideration:
- broad seeded valley/ridge relief with a separate shallow shoulder detail layer;
- horizontal connectivity uses existing canonical border keys, deep shafts are sparser (one per deterministic three-sector stripe) and keep their cross-boundary ownership;
- fewer, asymmetric larger chamber lobes; rounded, diagonal, irregular cuts between them, with a retained throat at shared portals;
- entry cut starts at actual generated surface height and heads toward the shallower chamber instead of a straight shaft; portal and chamber position follow the seed, rock stays where it is not carved;
- opt-in proposal only, not plugged into default runtime; tests unresolved. Next after approval: 128/10 natural entry, shared border geometry, and continued traversal after landing. No change to other projects or saved campaigns.

Source artifact: `Tools/GP-060/DesignPreview.cpp` uses PWG's actual G1/G2/G3 geometry to write a PPM; the paired Python converter only writes a nearest-neighbor PNG. The image is a shape study, not final colour, decoration or a gameplay guarantee.

## Revision after silhouette feedback

Paweł rejected the 12:08 CET shapes because cavern geometry visibly resembled round stamps. The 128/10 design proposal now derives cross-sections from continuous rock susceptibility, angled bedding and fracture fields. Passage axes retain only the structural itinerary. Floor, ceiling, and lateral swing respond separately to the field; chambers open along rock bedding and pinch at their ends. The experimental design mode skips the previous ellipse/lobe stamps. No rock supports or decorations are added. Discrete profiles, old directions on active branches and default runtime are unchanged.

Same three recipe seeds 11, 722 and 3367 rendered at the same scale for direct shape comparison. The preview compiled and generated its images; terrain and gameplay were not tested. No default Unreal integration or aesthetic approval asserted. 

## Open valley revision after the third cut

Paweł preferred the third erosion cut (seed 3367) as a starting point, but did not accept the direction: the scale lacked open spaces and visibly flat/round forms repeated too frequently. Re-inspected the eight Astra references. In 03, shelves from opposing thick walls frame a tall central void; in 05, large openings continue between several uneven levels; 08 uses vertical scale and undercut banks more than tunnel repetition. Decorative/background layers are not solid terrain instructions.

This opt-in revision resolves the wide opening as a valley-scale landform separate from narrow route clearance. The walls taper on different runs, the ceiling and floor have independent bedding, and opposing banks preserve existing rock at offset heights. Some bands open to the sky; broad enclosed pockets and narrow corridors remain distinct. The proposal's bounded preview removes only disconnected solid islands wholly inside the preview extent. It preserves those touching its boundary; this step is currently in the presentation generation pipeline, not in the default runtime. Protected banks can intersect earlier routes; do not treat any shown connection as gameplay proof.

Rendered 128/10 design output for the same seeds 3367, 11 and 722; compare the former third cut to revised 3367 directly, same scale, plus 722 variation. No game launch, terrain test, new physical platform, or profile 256/5. Authority for the visual direction remains with Paweł.

## Single coherent cross-section

Paweł asked for one good design, not variants, and called out both smooth long stretches and the risk of large masses hanging from flimsy connections. Keep seed 3367 only for this proposal. Shorter-scale roughness breaks up the skyline on top of existing broad relief. Ordinary cavities retain a variable-depth crown of native rock; genuine daylight ravines and graded entrances remain openings. Opposing banks thicken toward their roots. No support is added outside the base rock.

The bounded preview pipeline checks connectivity of thick geometric cores after a distance erosion (17 cells at 128/10), preserving border continuations as unknown, and can leave original rock around a short neck rather than filling an opening with added matter. Before crown protection the diagnostic found two substantial cores cut off at that stricter geometric threshold; after the crown edit the same cross-section found zero. No extra cells were needed from the final local neck-retention pass. This does not predict collapse, physics/load behavior, or playability. The legacy fixture path keeps its original mask precedence. This remains a 128/10 silhouette preview only; no gameplay, runtime blowup, 256/5 or load tests before approval.

## Replace stamped shapes with an implicit cave field

Paweł explicitly rejected incremental smoothing as the solution. For the single 128/10 design preview (seed 3367), the renderer now samples a new continuous strength field. Every cell is derived from world-sampled bedding, fold displacement, fractures, water-rich galleries and erosion; changing these factors moves the pre-raster boundary. The previous planned chamber ellipses, corridor solids/air masks, box-defined landform, outline smoothing, and neck-retention experiment do not participate in this draft. A small optional preview mask pass closes only completely enclosed sub-room pores within original rock; it does not simulate or trigger terrain detachment. No square-room/circle stamping is used by this preview; the 128/10 output necessarily still snaps to cells.

Scope correction: GP-060 remains shape/generation only. Dynamic detachment, collapse, and load/failure tests belong to a later stage. Reverted the active earlier neck-retention experiment in the shared design helper. Default runtime, main, terrain physics, and project configuration unchanged. This design still needs Paweł's approval. Preview compiled and rendered one PNG; no Unreal session, playability, or multi-chunk runtime integration verified.

## Discard unconstrained generation; keep access and coherent banks

Paweł rejected the standalone implicit field: disconnected floating-looking solids and inaccessible cave voids were a regression. Do not use that preview path. Keep the terrain plan for coarse openings, underlying original material, and bank geometry. Use a geology-biased continuous field to decide wall shape within those constraints, rather than allowing unrestricted density thresholding to introduce unrelated cave pockets. Close unconnected native voids before shaping, widen short existing air approaches when they are only a hairline, and reject boundary flips which disconnect either material.

Single 128/10 presentation (seed 3367, 51.2 × 32 m). Final preview-mask generation widened actual existing throats across 143 cells and saw zero cells of air disconnected from daylight and zero cells of rock disconnected from the bank or window edge; off-image continuation is not tested, and reachability here is not player traversal or stability. No collapse, terrain-piece detachment, new supports, 256/5, or gameplay/world tests. Continue only after visual feedback. Keep the legacy native/default routes untouched. 

## 128/10 native presentation after Paweł's approval

At 12:47 CET Paweł approved this shape as the current starting point and requested actual generation in Unreal over more than one seed. Climb-edge design, climb acceptance (Paweł), and secondary mineral layers are later work, not part of this demonstration. Terrain detachment remains out of scope.

The standalone shape renderer and the opt-in -PWGv3GP060Guided128 scene now call the same 128/10 generator. The active runtime scene admits the four central owners from the exact larger design mask and translates it vertically as a unit for the sandbox spawn; renderer identity cannot reseed the approved recipe. The runtime logs a reproducible mask fingerprint and preserves Developer no-save and capture gates. One material only. This is a bounded demonstrator and does not prove arbitrary-window streaming, climbability or general playability.

The first native 3367 session generated the expected field hash `bad74e9eb43756ef` but publication rejected four active owners under the unchanged 512-run budget; no viewport pass. Independent admission on the exact same immutable field admits three containing the spawn and both upper chunks with 409 runs. Seed 11 admits four with 199 runs; 722 uses three with 348. Runtime now retries only the budget rejection with the three-owner set (southeast left outside this local witness). It does not simplify or alter the accepted shape. This is a local demonstration, not production streaming or a replacement for climbing acceptance.
