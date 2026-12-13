# CP129 — NP11 live course scene selection

- CP128 source/build: `fc2495f1f64a9a2eb8e35bd4e2f39a9db37602d5`; UBT 20/20, exit 0.
- Real 128/10 MP attempt: `20261213-GP050-MP-CP128-594bd3cbd00f`, host 35056, client 47484, runner 48404, exit 1. Both native writer receipts observed. Host refused F9 activation before terrain publication or protocol negotiation. No movement, archive, or visual acceptance evidence.
- Host log: `GP031_SCENE_SELECTED role=host showcase=1 side=128` immediately before `GP020C_ACTIVATION_REFUSED`. `SceneMode.h` selects Showcase by default for scaled MP; the existing course explicitly requires non-Showcase canonical terrain. This is a fixture configuration incompatibility, not a permission problem.
- Launcher-only fix `2efb4c3afdd0e563d565ef8fe12d11f23178e28b`: explicitly select existing `-PWGv3GP031DiagnosticScene` for both roles. Existing admission, terrain/pixel, protocol and writer checks remain unchanged. Exact local launcher blob `d44e4c95578a12e6f758ae56d98b5e9ba2831bfb` matches GitHub. All 46 pins and both DLLs verified; build receipt retains CP128 source commit and records CP129 launcher commit separately.
- Attempt 1 result: protectedUnchanged=true; owned processes terminated. SHA256 host log `607051d8c7c43b8eca612806cf148d246ff005ec40592a8104e8715e4a58f10c`; client `97918216c8e82450ce5b89c01be485c920d1e2853db1e49037d0ab30e79ac431`.
- Corrected run `20261213-GP050-MP-CP128-bfb050a82f17`: runner 3048, host 45836; launched with no observed conflicting processes. Outcome to be recorded from actual result, not inferred.
- Full MP acceptance remains OPEN: remote presentation, mutation, cold replay/correction and 256/5 live course; product/rejoin/recovery gates unchanged.
