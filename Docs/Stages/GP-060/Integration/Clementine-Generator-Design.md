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
