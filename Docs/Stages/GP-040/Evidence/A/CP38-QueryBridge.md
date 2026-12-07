# GP-040-A4 CP38 — original AST terrain-query bridge
2026-12-07, work/gp-040-a. Code commit bcc14260ae455e70862572d6d2eb5b531f7a92ca; local/remote source Git blob 7ccef04962c5bacb92c3ec4ddcfe0bbd260a3445.
## Diagnosis
CP37 actual bilateral state=3, all authored IK curves 1.0, target X210 Z240, settled left/right hand Z140.669/137.810. Original CR_ParkourIK Find Constant/Dynamic Hand IK calls complex sphere sweeps on TraceTypeQuery1; root graph converts world target to rig space. J1 terrain render components have NoCollision. Missing original query surface is a testable cause, not yet proven by successful runtime.
## Implementation
PWGv3J1RenderUE.cpp: one transient hidden query-only mesh/component per J1 batch, built from exact existing canonical GeometryPacket contour runs (max 512), extruded in presentation Y +/-128 cm. Complex double-sided trace, only original TraceTypeQuery1 channel blocked, no simulation/overlaps/nav/replication. Batch switch disables old query and enables new; retirement destroys query. Opt-in PWGv3GP040NativeAstVisual. No new IK, no physical solver or prediction edits, no original AST assets modified. Runtime suitability, profile coverage, trace contact and performance still need proof.
## Evidence / handoff
- Build exit 0, cp38-build.log. Local preimage source and DLL CP38-preimages; CP38-post.json and CP38-source.txt exact provenance.
- NeoStack compact graph evidence: 20261207-192217-71feed83 and 20261207-192300-f45bbbdb; editor clean/no PIE verified 192610-a78a7568 and standard quit 192738-9ba72fcc.
- Braced 128/10 MP: cp38-mp.py 128, PID 34936, host 37940/client 16064, output CP38-BRACED-IK-TRACE-R01. Running at checkpoint; do not interrupt or overlap.
- Free script cp38-free-mp.py 128 staged; run only after clean slot release; inspect actual host/client hang PNGs and bilateral state=3 IK socket coordinates, not only harness PASS. 
- If CP38 does not fix contact, inspect GP040_AST_QUERY_BUILD and collision trace evidence before changing any rig data. Check query visibility, cooked mesh, component transform, trace channel and expected world target. Keep CP37 rollback available.
- Next: Free bilateral; original CheckParkour; W40-4/5/6; both profiles and Acceptance.md. Do not mark complete without verification. Main untouched.
