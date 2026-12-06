# Evidence — ASTRA GP-030, 2026-12-06

Imported historical results; publication did not run tests, build or Unreal. Source SHA256 pins in source-manifest.json. No full logs or binaries published.

| Check | Result | Scope |
|---|---|---|
| ActiveSetTests | 146 PASS | C++20 MSVC /W4 /WX /O2, mock render, no native activation |
| J1OwnerTests | 27 PASS | portable, permit/CAS/receipts require integrated tests |
| Compatibility | 96 before + 96 after PASS | J3 portable codec/replica; 5 concatenated v1 messages byte-identical (FC: no differences encountered) |
| Legacy J3FieldTests | 96 PASS | portable only |
| PWGv3J1RenderUE.cpp | single TU compile succeeded | final gather/ForceRulesCompile, process-local Box2D 3.2 request; per Astra/user PWGV3_WITH_BOX2D32=1; log itself confirms compile and success |
| Full UE module build/link, gameplay, MP, GPU, performance | NOT_RUN | new code not loaded; DLLs remain INT25 |

ActiveSet log excerpt:
\`\`\`
v2 snapshot=526356 delta=13195 resync=538028
profile side=128 resident=16 cells=262144 radialRuns=128
v2 snapshot=2099220 delta=40335 resync=2138032
profile side=256 resident=16 cells=1048576 radialRuns=240
PASS 146 active-set checks (portable, no native activation claim)
\`\`\`
Compatibility logs: J3_FIELD_WIRE_BYTES snapshot=394508 delta=2299 resync=398556 for both variants; PASS 96 J3 A wire and replica preparation checks; FC: no differences encountered. Not exhaustive of all v1 messages or native transport.

Native final log native-render-box32-gather.log excerpt:
\`\`\`
Using Unreal Build Accelerator local executor to run 1 action(s)
[1/1] Compile [x64] PWGv3J1RenderUE.cpp
Total time in Unreal Build Accelerator local executor: 16.97 seconds
Result: Succeeded
Total execution time: 117.91 seconds
\`\`\`
Original NATIVE-STATUS.md was an interim checkpoint, not final verdict. Earlier renderer successes with macro=0 did not prove the guarded path; earlier runtime TU had undeclared UNetworkPredictionWorldManager under that profile. Do not treat final single TU success as full module compilation. The gather log does not print the macro itself; its value of 1 is the supplied final evidence attribution, not an independently re-read historical Definitions file in this synchronization. Check generated Definitions on next actual build. No changes to GP-020 to address the earlier error.

Installed DLLs at Astra handoff: plugin SHA256 812522c383abc49ac227600984b57341ca78b45c222b3783cda8a402f078b9a8; game SHA256 4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000 (INT25, not new source runtime). Existing Tester04 b58e7d97857ce4f1625f76cc01d55b3085a2497f legacy J3 evidence is separate, not evidence for this opt-in.
