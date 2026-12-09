# CP424 — verification of CP423

- Source/test commit: `96ae7b3d35a8b6f2ac0181c1fee1f1b2d8d31649`.
- Native MSVC test PID 45772: exit 0, 104 focused POI ownership checks across both profiles, 14002 ms.
- Unreal UBT PID 46260: exit 0, 7/7 actions, 75.32 s, runtime 75706 ms.
- Actual DLL SHA256: `9e65370a1bc2c0bdbef12b24388037c744c77cce2cfa7f248f44da81702f27f8`.
- Game DLL unchanged SHA256: `4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000`.
- Archived build log `D:/0 Sirro/Reports/GP-040-A/CP423-build.log`, SHA256 `f80c1871e7688859edb20fcf3628f8ff839beb039237c50b4f7797351637e5b6`.
- `CP423-build-pins.json` records 30 production paths and source commit; four modified source blobs verified against GitHub.
- Existing C4305 warnings in ShowcaseUE remain; no new build failure.

## Scope
NP10 and NP9 TX2 real MP regressions passed on CP414/CP421, respectively, both profiles. CP423 provides an independently validated POI admission contract, not yet actual authored POI traversal. Production fixture still has an empty POI ledger; POI motor remains closed. No active original AST Catch, live moving-body grip, or visual acceptance is claimed. Separate opt-in nonshipping NP9 activation/removal harness was chosen for regression; no production bypass.

## Next
Inspect real authored data tables, POI layout/identity and original Beam/Narrow assets using permitted read-only asset inspection. Bind actual native owner to the authored identity before enabling POI movement. Manual gameplay input remains for the user. Do not repeat passed suites without changed risk. Preserve the existing single native physics writer.
