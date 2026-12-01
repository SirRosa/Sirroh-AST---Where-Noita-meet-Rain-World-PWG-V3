# GP-040 native verification — 2026-12-01
Tested source **2b8c9b5adb04f42f486dc3892bee4a505cbc27a6**. Scoped local overlay:9 exact Git blobs, baseline C retained/restored; no J3 source import.
UE5.8.1 UBT AST_V1_18Editor Win64 Development: **Succeeded**,7/7 actions,15.67s, exit0. No compiler warnings; normal include-order upgrade notice.
Automation PWGv3.GP040: **3/3 Success**, process exit0:
- HistoricalWarp
- NativeAirGrabSchema
- NativeWarpTargets
Actual installed AST reflection and real UMotionWarpingComponent tested; original traversal graphs were not dispatched, no gameplay/MP/visual claim.
Candidate DLL SHA2566765f5461d4b33ab0ba4fc466d45bc5339de10c819499b4533d82164cbe7f65c; candidate manifest d4150c12178bf9e8ed21fc1032a6a336aed3fa4549ee57e4612bf701eb035ec9.
Evidence in Saved/ChatGPT/PWGv3/GP-040/20261201-Native02/:
| File | SHA256 |
|---|---|
| build.log |421c277488163cefd1f2e05ae82d79245231df29dfb2183858c3a317467545cb|
| UE.log |65f939ae3f039e5ea8595d42ee37bea5de384cfb7a7b88d1f1294a4eb12c5dc7|
| test-result.json |cd300f14988bfcdf804cb198653494ecd449173799eea8dc582d4dd5f5883271|
| restoration.json |436cef6b45940d54561974d9dc3790dd846353286f1b2b8aeb76f480a559696b|
| run.py |2a21072989e2eb7ad2580546b972e38865617f83ced5075a3ab36f5d9be1694c|
| source-pins.json |55cc0f3fd04c117417773583768df5bb514d21eaa54715ca22223666daca8ae9|
Restoration verified C66/save3/shared6/meta705 and binary/intermediate directories16/3/73. Baseline DLL b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690. No UE/build remains from this run; actual source preimages restored. New C++ remains on GitHub, not deployed to active gameplay.
## Failed first run, retained rather than hidden
Native01 at69de9c2b3f469e38572a640ed29cd6c62b34df39 compiled successfully. Schema test used wrong field name; corrected to actual 'Parkour Result'. Test world was initialized twice (CreateWorld already initializes WorldSettings), causing fatal duplicate WorldSettings name. Removed second initialization; production helper was not implicated by that crash. Initial restore encountered locked DLL and shutil.move attempted copy/delete fallback; explicit recover.py completed verified restoration, no data lost. Native02 wrapper uses checked os.rename with bounded retry, no recursive-delete fallback. Baseline hashes verified before next run.
Portable T1 unchanged; prior45 checks per platform remain applicable and were not repeated.
