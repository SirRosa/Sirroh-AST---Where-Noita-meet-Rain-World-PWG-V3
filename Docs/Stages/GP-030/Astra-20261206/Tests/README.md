# Portable test reproduction (not executed during sync)

Use MSVC x64 Developer Command Prompt and a disposable output directory outside D:/PWG. Set PUB to the absolute path of Plugins/AST_PWGv3/Source/AST_PWGv3/Public in a checkout of this commit; set TEST to this Tests directory. Use the same compiler flags as Astra: /nologo /std:c++20 /EHsc /W4 /WX /O2.

```bat
cl /nologo /std:c++20 /EHsc /W4 /WX /O2 /I"%PUB%" /I"%TEST%" "%TEST%\ActiveSetTests.cpp" /Fe:ActiveSetTests.exe
ActiveSetTests.exe
cl /nologo /std:c++20 /EHsc /W4 /WX /O2 /I"%PUB%" "%TEST%\J1OwnerTests.cpp" /Fe:J1OwnerTests.exe
J1OwnerTests.exe
cl /nologo /std:c++20 /EHsc /W4 /WX /O2 /I"%PUB%" "%TEST%\J3FieldTests.cpp" /Fe:J3FieldTests.exe
J3FieldTests.exe
```

Compatibility before/after: prepare a separate checkout of the base commit d8470b94d9a50f616a7688452364ecb37a000988 (all 7 preimages verified exact), set PREPUB to its Public directory. Compile the exact same Compatibility.cpp twice with /DOUTPUT_BYTES=\"v1-before.bin\" and /DOUTPUT_BYTES=\"v1-after.bin\" respectively, using /I"%PREPUB%" for before and /I"%PUB%" for after. Original before harness used preimage overlay plus current include paths; a parent checkout supplies the same old headers without overlay. Run both from the disposable directory, check exit codes, then fc /b v1-before.bin v1-after.bin. No binary artifacts belong in Git. These adapted commands are reproduction instructions, not a new successful execution.

Fixture is the exact test-only adapter used by Astra, originating from F6 Fixture.h d5e1fcf000d1cc093a638a8c07b3ea76c479c444. Results and scope: ../EVIDENCE.md.
