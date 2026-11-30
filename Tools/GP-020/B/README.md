# GP-020-B — portable Box2D solver probe

Actual native Box2D v3.1.1 / 8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3; MIT notice in LICENSE.Box2D.txt. Tested source: 033023d7a5da841554c62039ad84e4616be98f54; final CI: https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46342525410 . This is a solver/bridge, not a replacement player, generator, or finished UE integration.

## Reproduce

From repository root, using CMake 3.22+, Git, C17 and C++17 compilers:

```sh
cmake -S Tools/GP-020/B -B gp020b-build -DCMAKE_BUILD_TYPE=Release
cmake --build gp020b-build --config Release --parallel 2
ctest --test-dir gp020b-build -C Release -V
```

On Win64 explicitly select the UE-compatible Visual Studio generator and -A x64 where needed. A clean checkout of the exact upstream pin may be supplied instead of downloading on configure with -DFETCHCONTENT_SOURCE_DIR_BOX2D=/path/to/clean/box2d. CMake verifies commit and tracked-file cleanliness. No upstream samples/test dependencies, AVX2, profiling or shared libs are requested. Existing dependency cache must correspond to exact pin; do not silently substitute distro Box2D 2.x/3.x. The tested solver is compiled from source as part of this package, not downloaded as a binary. Subsequent build/test can run offline once source is present.

For consumer contract and Win64 Unreal integration, see [A handoff](../../../Docs/Stages/GP-020/Tasks/GP-020-B/IntegrationContract.md). The fixtures in tests.cpp are the normalized reference, not measured AST geometry. Actual game runtime, MP, performance and backend selection are A/Conductor responsibilities.
