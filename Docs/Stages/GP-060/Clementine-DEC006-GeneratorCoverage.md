# GP-060 — Coverage of the current egress and shoulder rules

Purpose: do not mistake the native seed-3367 success for variation coverage. This is a focused eight-seed diagnostic sample, not a random acceptance corpus.

| Seed | Both directions + spawn, existing G4 geometry | Optional mantle shoulder geometry |
| --- | --- | --- |
| 3367 | yes | yes; separate native trial passed |
| 1415 | yes | no candidate |
| 5150 | yes | no candidate |
| 11 | no candidate | not evaluated |
| 722 | no candidate | not evaluated |
| 41 | no candidate | not evaluated |
| 102 | no candidate | not evaluated |
| 106 | no candidate | not evaluated |

Primary result: the reported optional shoulder is not a global fix. Failure is handled by the existing rejection; do not publish incomplete terrain as a traversal pass.

Reproduce from the PWG root in a Visual Studio x64 development shell:

```bat
cl /nologo /std:c++20 /EHsc /O2 /I"Plugins/AST_PWGv3/Source/AST_PWGv3/Public" /Fo"Saved/GP060-GeneratorCoverage.obj" /Fe"Saved/GP060-GeneratorCoverage.exe" "Tools/GP-060/GuidedGeneratorCoverage.cpp"
"Saved\GP060-GeneratorCoverage.exe" 3367 1415 5150 11 722 41 102 106
```

This is a portable offline replay of checked source, not Unreal or a substitute for graphical, multiplayer, or persistence acceptance. The accepted standard seed and source were not changed. Separate experiments with a single narrow lip (1415/5150) and extra layouts using the same second-exit strategy (11/722) yielded no additional candidate. Next use the existing planned portal and check the original route in each direction before considering the smallest generator repair.
