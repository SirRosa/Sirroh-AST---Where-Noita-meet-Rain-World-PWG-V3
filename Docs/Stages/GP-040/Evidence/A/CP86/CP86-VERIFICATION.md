# CP86 verification boundary
- Candidate commit 60581b0ffd41464bc9d3af48422570abcb2f992e confirmed on work/gp-040-a.
- Patch 74280 bytes, SHA256 8CBECC8548A035736D0E209C3558E68D3FF9B4781F4A76F39294B7EE44CC4EC7. Patch check exit 0. All 11 live preimages match CP84 pinned source (7 previously matched, 4 additional exact GitHub blob checks this turn).
- 04:59:02 CET: no process matches Kingdom/Unreal/dotnet/cl/MSBuild/ShaderCompile in census; DLL SHA256 6F120C0BE47FF2AE0229A8B58F35C2CBBCCFEF8B2DF856F9C153A8CB20584C5A equals CP84. No slot handoff confirmed; no live source/build/asset mutation. GitHub push workflow runs returned empty. Portable/native tests NOT_RUN.
- Do not interpret applicability or graph export as runtime/compile PASS. Next: pilot handoff, isolated portable test, UHT/UBT, actual BPC guard, test MP. CP78 untouched.
