# GP-040 — Progress
2026-12-01 | PARTIAL / T1 PORTABLE VERIFIED / actual AST runtime NOT_RUN.
Branch work/gp-040-astra from f2a00c667570369f1deb2d7e55e7e0f51e50c54e.
Plan commit ea3c2788e469cfe720128e4fe7172de177a4e9e3 was read back before source implementation.
T1 implemented: pure rollback-state ticket, phase-required multi-target validation, coherent view receipts, unavailable vs removed, bounded lifetime/identity/profile checks and replay-stable release events.
Tested code: `09ff23c1c0ad1b5a414b8cb69c73518e186bd9b7`. [CI 46593496896](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46593496896) Windows/MSVC and Linux/GCC ASan+UBSan: **45 checks each PASS**, warnings-as-errors, no compiler warnings/reported sanitizer error. Actual job logs read:142456834247 /142456834558. This is portable contract proof, not AST/MP runtime. Provider is an abstract seam; no J3/AST/field adapter yet.
T2 next: confirm active AST signatures and one hang/release path under coordinated slot, before broad query work. T3–T5 pending per plan.
No local edits/processes/slots; main and J3 untouched. No new world/restart needed for portable tests; gameplay not installed.


## Continuation checkpoint — native boundary
T2 PARTIAL: actual local C++ and four unchanged AST assets inspected; timer/RPC replay hazards confirmed. See Docs/Stages/GP-040/NativeBoundary.md.
New native MotionWarping target projection and two UE tests authored. **WIP / NOT_COMPILED / NOT_RUN**. Not wired to Pawn or original AST action. Existing portable code/test result09ff23c1c0ad1b5a414b8cb69c73518e186bd9b7 unchanged.
User authorized necessary local work without separate slot approval, then requested immediate save/stop at reported8% quota. No local write/deploy/build/UE launch, no resource reservation to release. New commit intentionally skips unchanged portable CI; do not mistake it for native verification.
Next: compile exact native delta, run PWGv3.GP040.* then implement opt-in action split described in NativeBoundary. Backup backup/gp040-before-native-boundary at1e60162657a7a87b456c2076af5741c9ac2cf593.

## Native02 — UE contract verification complete
Tested source2b8c9b5adb04f42f486dc3892bee4a505cbc27a6. UBT7/7 Succeeded, actual UE automation3/3 Success, exit0; historical warp seam implemented. Full restoration verified. See Docs/Stages/GP-040/NativeVerification.md. T2 remains PARTIAL: no original action dispatched and no MP/runtime gameplay proof. User resumed work, lifted15min stopping and authorized native Codex tooling/local work. Next: one native selection/simulation/presentation split. Earlier NOT_COMPILED describes superseded checkpoint only.


## Lokalna kontynuacja 2026-12-02
Kod a4e3ff0abde88d5cbe054d5e79adabb6713582f2, nieopublikowany na polecenie oszczędzania GitHuba. [Bieżący raport](GP-040-LOCAL-REPORT.md) zawiera dokładne wyniki, ograniczenia i pakiet do przekazania. Etap nadal otwarty: brak pełnej native integracji/input/MP; nie oznaczać jako tests-only.