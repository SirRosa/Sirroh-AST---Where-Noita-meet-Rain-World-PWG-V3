# GP-050-B — 050-D2, delivery CP01 (2026-12-11)

**PASS_SCOPED / OFFLINE**, ready for IP1. Plan pin `1c2548cb2f9deceb2616de383d9dd140d0af0efe`, DEC-050-001 `e34d2c7830fb1421f1d7335d3fed1c08f6688e68`; D1 value contract `a1f72ae06a250f53890bf5a1b04e2ae8d5192371` (parent of delivery). No shared declaration/writer modification and no UE/BUILD or D:/PWG write.

## Integration handoff to MAIN / D3

- Include `WorldField/GP050RemovalRaster.h` and call `pwg::gp050::prepareRemovalRequest(validatedIntent, immutableJ1Root, activeSet, authorityRequestId)`. Existing `j1::Request`, `RemoveCell`, `SinkCount` reused; no cell or wire ABI.
- D1 tool 1/1 is an inclusive disk around cell+mm offset; v1 permits all registered solids and has zero cost. 128/10 = 100 mm, 256/5 = 50 mm. Radius comes only from validated server ToolDefinition. Fixed-point, no global chunk multiplication.
- Ready: exact strictly ordered J1 cells (chunk x/z, local z/x), expected stamps and solid IDs, sorted exact sink. Request maps world/field epoch/domain epoch, authority id, principal, baseTx and **acceptedTick** as J1 minimum intent tick. Original client intentTick and connection/session/generation/sequence remain in D1/D3 key. D3 assigns requestId; raster does not assign a transaction or commit an outcome.
- NoChange: no request, no sink, no J1 writer call; D3 records terminal NoChange with the same request identity. Rejections likewise carry no partial data. Stale root/epoch must be resolved by existing ordered retry/admission, not by resampling historical ticks.
- Cap: min(server maxCells, active maxRemovals, existing J1 32768 removal cap) applies to selected shape centres including air. Bbox scan <=32768 before allocation/squares; no clipping outside active ownership, no implicit air for missing halo. A root with exhausted revision/Tx/tick cannot yield a mutating request. Existing J1/D4 closure and active run caps remain authoritative; no independent CAS or topology scheduler.
- MAIN owns actual D1 ingress, D3 outcome integration and D4/D5 writer/commit. This is a pure preparation path, not runtime gameplay or persistent NoChange evidence. Cherry-pick only this delivery delta onto MAIN with its D1 contract.

## Native portable fixture verification

Executed on Windows x64, MSVC 14.44.35207, VS developer command prompt 17.14.39, in isolated sparse checkout D:/GP050B. Command:
```bat
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat"
cd /d D:\GP050B
cl /nologo /std:c++20 /EHsc /W4 /WX /I Plugins\AST_PWGv3\Source\AST_PWGv3\Public Tools\GP-050\D2RasterTests.cpp /FoD:\GP050B\D2RasterTests.obj /FeD:\GP050B\D2RasterTests.exe
D:\GP050B\D2RasterTests.exe
```

Actual terminal session 14992, exit 0:
```
PASS profile 128/10: seam, inclusive boundary, mixed sink, NoChange, limits, stale, immutable root, J1 run cap
PASS profile 256/5: seam, inclusive boundary, mixed sink, NoChange, limits, stale, immutable root, J1 run cap
PASS checks=204
```

Both profiles: manually enumerated six exact addresses/materials across negative seam, including +/- radius centres, excluded exterior/diagonal and non-solid, sink {7:2,11:2,42:2}; exact stamps and repeat ordering. Exact selected-shape cap (22/81) passes; one below, huge radius, missing halo, owner boundary, stale base/epoch, invalid offset all fail closed. Empty/non-solid returns no request or Tx. Extreme valid anchors near both int64 ends preserve exact seam and sink; no wrap. Immutable root and original materials unchanged. Existing J1 initial fixture activation then removal preparation agrees with D2 sink and previews Tx2 without publishing it; four-run test cap rejects circular hole atomically with original head and solid retained. No production cap increase.

UE/gameplay, persistent NoChange/dedup, actual domain writer and MP: NOT_RUN here, assigned MAIN/C at IP1/D4/D5. No new world or game restart needed for offline fixture; runtime integration requires MAIN build. Next B scope M2/M3 only after D5/M1 per DEC-050-001.
