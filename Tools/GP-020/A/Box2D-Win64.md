# GP-020-A pinned Box2D Win64 integration
Source: https://github.com/erincatto/box2d at 8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3 (v3.1.1, MIT); B delivery 033023d7a5da841554c62039ad84e4616be98f54.
A uses the collision/character-mover functions of the same upstream library directly for immutable/replay-friendly geometry, not B's separately stepped dynamic world. The B bridge remains a portable independently tested dynamic-body prototype; this is not a claim of full dynamic-world integration in UE.

From a VS 2022 x64 Native Tools command prompt, use a fresh, clean checkout of the exact pin in a private working directory. No global installation, engine changes, or checked-in binary. Run the following in a fresh empty build directory next to the checkout named upstream:

    cl /nologo /TC /std:c17 /O2 /MD /DNDEBUG /I..\upstream\include /c ..\upstream\src\*.c
    lib /nologo /OUT:box2d.lib *.obj

This is the actual manual build route used on the project PC (CMake unavailable); default SIMD flags (no AVX2 override). MSVC 14.44.35207 toolchain in the native build. Preserve compiler output and verify source pin/clean working tree before copying. The output SHA is build-specific; no reproducible binary hash across different machines is promised.

Stage only the upstream include directory, LICENSE (as LICENSE.txt), and box2d.lib under Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.1.1/{include,LICENSE.txt,lib/Win64/box2d.lib}. Record hashes of all files. MIT notice accompanies the dependency/distribution. Do not copy upstream source twice; retain the clean checkout privately. Build.cs detects the complete local dependency; absent dependency permits K-only build, selecting S without it fails closed. For any partial or stale dependency, rebuild from the verified pin before UBT. Never commit generated libraries or include trees from arbitrary local sources.

Both backend switches are immutable startup flags: -PWGv3Physics2DK or -PWGv3Physics2DS. Both at once are rejected. Only the existing isolated, non-legacy Sandbox gate may install the adapter. Both use identical fixture data, native AST mode generation, contact commit, and Mover sync path. No production config or UE source modification. This document is a preparation recipe, not runtime acceptance.
