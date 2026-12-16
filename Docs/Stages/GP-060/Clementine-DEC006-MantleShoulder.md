# GP-060 — Original AST mantle on a generated shoulder

Status: **one confirmed native developer/no-save standalone trial**, not generator-wide climb coverage or stage acceptance. The standard developer preview is unchanged (3367/128-10, version 2, field `345976f846c66809`, 2529 contour runs).

- The generator extends an anchored shelf only when the existing G4 geometry checks still certify the full two-way route and both native obstacle corners. It makes five cell edits on seed 3367, publishes field `c0fbb0781535feb4`, 2525 runs, 12 active owners. Opt-in development recipe version 3 only. No change to the default AST movement or animations.
- Old native run `c3c25bf6`: real grip and native pull-up, then physical contact; early exit on the first Walking frame omitted the completion marker. Not counted as a pass.
- Native run `d5b6ca73`, 2026-12-16 22:11 CET: exact collision verified, original grip x900/z−550, original AST sequence 2 `GP040_HANG_COMPLETE` tick 906 with real support 1946, then `GP060_MANTLE_SHOULDER_STANDING` at x856.168/z−464.007. Game and runner exit 0, all 14 markers true; protected saves unchanged.
- Development build `GP060-DEC006-RearMantleTail-Build.log` succeeded. Tested plugin DLL SHA-256: `25c2b3bc9ddb150c6b38a5ae20b4b24d454a86c0c121acdf42fa0e9f36cf8c71`.
- Reproduce on the original PWG project with the exact experimental build and `Saved/GP060-DEC006-RearMantleNative.py 3367 128 DEC006-RearMantleTail`. Logs, input arguments and marker receipt are in the native harness session for `d5b6ca73`. Do not use that experimental build as the standard preview. Verified manual binary `dc04aad4…` was restored after the session.
- Not claimed: all seeds, all slopes or ledges, artistic approval, multiplayer, persistence, or full GP-060 acceptance. Seed 3367 was the only verified candidate for this shoulder during the initial three admitted-field comparison; 1415 and 5150 retained their ordinary geometric routes but did not find this shoulder.
