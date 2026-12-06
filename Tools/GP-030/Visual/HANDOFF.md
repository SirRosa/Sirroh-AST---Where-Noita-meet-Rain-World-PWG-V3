# GP-031-V — isolated visual package / integration handoff

Status: portable field-derived implementation PASS; UE source integration, native materials and actual frames PENDING (sole A / Tester04 ownership). Do not merge this branch wholesale: it descends from the doc base, not the current local source baseline. No D:/PWG modifications, no UE/BUILD/DESKTOP slot, no saves touched.

## Deliverables and ownership

- Public/WorldField/Visual/FieldStyle.h: exact immutable root + packet admission, stable palette IDs 7 (rock), 42 (earth), air 0; deterministic physically-scaled 20/80/160/320 cm texture, interior erosion rim from explicit nine-chunk halo, preserved BGRA8 alpha; same cell dimensions and occupied cells. The design is intentionally original muted rock/earth + blue-gray atmosphere; no copied game assets.
- styledBatch(): optional bounded worker prep, all-or-none up to four owners; output 256 KiB (128) or 1 MiB (256) per batch; do not retain another persistent root or uncharged cache. expectedTexel() is an expected color sampler only, NOT a displayed-frame receipt.
- Public/WorldField/Visual/BackdropUE.h: real runtime UE textures, MIDs and three noncolliding static-mesh components, no spawned actor. Separate cosmetic lifecycle, camera from +Y, fixed bounded parallax travel envelope (not GP060/070 streaming). Uses existing masked material with TerrainColor. Reinitialize if viewport or domain exceeds its envelope. No collision, overlap, nav or shadow.
- Public/WorldField/Visual/CharacterRimUE.h: optional reversible translucent rim overlay on the actual opaque skeletal mesh, no fake character, no new rig, no changes to base materials. Refuses existing overlays and nonopaque base slots (do not fill holes in masked clothing). A selects actual pawn/mesh; if unsupported retain existing silhouette and judge contrast with backdrop.
- Tools/GP-030/Visual/create_material_ue.py and create_rim_ue.py: original UE asset-authoring scripts, new /AST_PWGv3/GP031V only, fail on existing asset. Python syntax checked, **not run in UE**. Existing accepted real M_TerrainA3 can be reused for terrain and backdrop immediately; new masked material is optional equivalent authored variant. Rim asset is required only if optional rim selected. No .uasset created by V; Tester holds editor slot.
- Tools/GP-030/Visual/FieldStyleTest.cpp, run-portable.cmd, ppm_to_png.py, check_scripts.py: local MSVC C++20 proof and field-derived preview, not mock concept and not native screenshot. Workspace D:/0 Sirro/Reports/GP-031-V (only D: writes). Four PNGs in Evidence, inspected final 256-after.png; no user assets in repository.

## Exact source dependency pins (read from D:/PWG, not historical main)

SHA256:
- ActiveSetA.h B0C4B95B08AD1F076889E00EDF3FD320BD6F505714B346B4C0395229039DBC02
- ConsumerA1.h 2BDE533ECF48733BB527C8AA914EBEED41DC4026F79F220B09317298E0C4B4D5
- Field.h 46F0DF9345526FCE47BE4E155EA41296D990AC07B1909C7BDDBDAEC4AD6EB784
- Publication.h 61C12543A6DE1D037EB200BD7A4408FDFF2C11F7DB020DCB2538C58487B08DE9
- RasterA2.h 13C5819FE9549B8AE92D0C664A0507E986BC427E4B01613388E539E3AB4F68E5
- PWGv3J1RenderUE.cpp C01BFFB9C55F675A8D58D28A7D372B13A39D34B77188CFC7180E9CCA739D3C6E
- Content/GP030A3/M_TerrainA3.uasset 54264DA8540A44990BDA5F71BBA89BF06CCD7D3BAE4DDE25A75E91F622DB77B5
- Final FieldStyle.h D0F848F2ABC002981C0C7A87B5AD031B3233A01AA4D440F6F6D8639AF3698FE6
- BackdropUE.h CCB835A0F7DB1358616B20D4F5C9814B002AC8C3FB941A353B86D94D014C442D
- CharacterRimUE.h DA93B4ABAB793122BAADA17C95E770A6D712AB289F63D876D5D4E84F781E9863
- Final FieldStyleTest.cpp B8D8CECC08E75543810AB6B36D1BFEC1D3477815D0AAF5FF15D63ECE5223A074

## A / Tester integration (one scoped delta, no automatic activation)

1. Stage only new Visual headers and Tools; keep A-owned current renderer, field, transport, fixture and publication unchanged until an exact A-owned hook is reviewed. Preserve existing source/asset preimages and existing debug behavior. Do not copy entire branch or rewrite historical shared code.
2. In admitted style opt-in, call pwg::field::visual::styledRaster(Packet,content->unboundPreview,Count) in place of existing a2::raster for GPU upload, or preferably prepare styledBatch on existing immutable worker and consume only matching admitted ContentLease after checking exact identity. **Measured 24.63 ms at 256 on four owners; do not put that work into every frame or bypass GT budget.** Keep original texture PF_B8G8R8A8, nearest/clamp/sRGB, no mips, masked alpha, plane transform, resource lifecycle, fences and atomic visibility exactly intact. Reject style error without mock/partial display. No new authority state, protocol, physics, collision or acceptance rule.
3. Important: existing JointViewportWitness32.h layout requires legacy 128/10 and validates fixed debug RGB (66,58,48 and 137,91,43). **Do not enable style in a gate that still expects those values; do not relax/bypass the receipt.** A owns adapting real capture verification with expectedTexel from admitted uploaded raster, projected world sample positions, independent exact geometry/root check, actual air/backdrop or clear-frame witnesses, and appropriate measured SDR tolerance. Keep unchanged diagnostic mode for baseline; collect styled TX1/TX2 frames on both profiles with actual validation, not just fence.
4. Only after admitted isolated scene/camera exists: construct FBackdrop on GT, Init(Owner,Plane,Material,CameraLocation,OrthoWidth,Aspect,Seed,0), Update(camera location) in presentation pump; hold instance on GT, Reset before owner teardown. No extra actors, gameplay or Y collisions. Use existing +Y camera from J2ViewportUE.h. Backdrop is separate from atomic terrain batch (does not claim geometry). Do not confuse background with collision witness.
5. Tester can run material scripts only when UE slot released, e.g. via UE editor Python with PWG_V_ART_WORK=D:/0 Sirro/Reports/GP-031-V/AssetWork (do not overwrite existing assets). Reuse M_TerrainA3 for first styled native frame to avoid needless asset work. If material created, load /AST_PWGv3/GP031V/M_FieldStyleV1.M_FieldStyleV1 and verify masked/unlit graph and asset hashes. Optional rim: generate /AST_PWGv3/GP031V/M_CharacterRimV1, attach FCharacterRim only to actual admitted opaque main mesh, verify silhouette/overlay and release. No AST asset modifications.
6. Tester actual MP both profiles: capture real host/client before and after admitted destruction across seam; check existing geometry/support receipts, no invisible walls or added collision, no discontinuity after halo-only RGB change, readability of actual moving character, parallax on camera motion, cleanup of decorative resources, GPU/GT/worker and frame timings. Report asset and DLL hashes. User approves style. If native script or compile fails, preserve exact error and repair only own delta. Rollback remove new headers/assets and A-owned hook from verified preimages, retain accepted A3 material and original AST materials, do not roll back live consumers individually.

## Evidence / scope

MSVC 14.44 C++20 /O2 /W4 using exact local portable headers: process exit 0. Both 4-owner/16-halo profiles, actual FieldStore prepare/commit TX1–3; same physical 10cm authored control shape, not a generator. Alpha equals canonical debug raster for every texel. Seam TX2 removes 231/914 actual cells and exact corresponding alpha, retains color-rim response 142/538 pixels. TX3 single-owner edit leaves right revision and alpha unchanged while halo changes its RGB (10/33 pixels). Repeat deterministic, stale snapshot rejected, tampered channels/local transform rejected, max pixel cap rejected, rebasing unchanged, full batch budget and expected texel tests. Matched alpha across 2x2 subcells; mean abs RGB difference 0.678338/255. Four-owner style worker 6.1785 / 24.6319 ms (one measurement, not game FPS or production budget). Actual GPU, native UE compile, asset graph, screenshot, player silhouette, MP not tested by V due explicit slot ownership. The PNGs are CPU composites of actual field-derived raster, not claimed game frames. No decision on D-02.

Next: A accepts exact scoped source, integrates with current real gate; Tester owns native build and captures. V does not request new concurrent slot. If implementation compile errors are found in own files, V can repair with exact logs. No process left running.
