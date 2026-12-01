# GP-040 — Progress
2026-12-01 | PARTIAL / T1 candidate / actual AST runtime NOT_RUN.
Branch work/gp-040-astra from f2a00c667570369f1deb2d7e55e7e0f51e50c54e.
Plan commit ea3c2788e469cfe720128e4fe7172de177a4e9e3 was read back before source implementation.
T1 implemented: pure rollback-state ticket, phase-required multi-target validation, coherent view receipts, unavailable vs removed, bounded lifetime/identity/profile checks and replay-stable release events.
Portable CI pending on first code checkpoint. Provider is an abstract seam; no J3/AST/field adapter yet.
T2 next: confirm active AST signatures and one hang/release path under coordinated slot, before broad query work. T3–T5 pending per plan.
No local edits/processes/slots; main and J3 untouched. No new world/restart needed for portable tests; gameplay not installed.
