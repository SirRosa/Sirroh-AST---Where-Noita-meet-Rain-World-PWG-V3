# GP-040 — aktualny pakiet wykonawczy Astry (2026-12-07)

**PLANS_AND_CONTRACTS_READY / GAMEPLAY_NOT_RUN.** Aktualny punkt wejścia: [START](Astra-Reports/2026-12-07/START.md), [HANDOFF](Astra-Reports/2026-12-07/HANDOFF.md), [plan GP-040](Astra-Reports/2026-12-07/GP-040-DetailedPlan.md), [kontrakty](Astra-Reports/2026-12-07/Integration-Contracts.md), [odbiór](Astra-Reports/2026-12-07/Acceptance.md). [Plan GP-050](Astra-Reports/2026-12-07/GP-050-DetailedPlan.md) jest dostępny jako przyszła zależność, nie automatyczny przydział implementacji GP-050.

Baza GP-030: [techniczne zamknięcie CP28](../GP-030/Tasks/GP-031-A/Closure/FINAL.md), commit 6aa159b0e6e3a15441d4dc5d75a5357eef518f9e. Użytkownik potwierdził zamknięcie 030. Preferowane 128/10 cm, zachować 256/5 cm, estetyka przeniesiona do GP-060. Astra raportuje nowy pełny build Box2D3.2 exit0 (21 actions, 218.06s), DLL 1fc787f49ba3284403daff7814b31cd32fd7367cd515588b1df70717444baf6c; 35 kontroli adaptera GP-040 PASS. To nie test gameplay 040/050 ani nowa implementacja. [Dowody i pochodzenie publikacji](Astra-Reports/2026-12-07/PUBLICATION.md).

Pierwszy zalecany wycinek: W40-1/2/3 (rzeczywisty wybór AST, historia NP, pojedynczy fizyczny drive, prezentacja air grab/hang/release host-client). Dyrygent GP-040 weryfikuje bazę i sam ustala kolejność/przydziały oraz zasadność dalszego wykorzystania Astry. Nie wznawiać GP-020/030 bez wykazanej regresji. Nie podmieniać całego modułu starszą gałęzią.

---

## Archiwalny stan 2026-12-02 — zachowany jako historia, nie aktualne zlecenie

# GP-040 — Astra: archived progress and handoff (2026-12-02)

**PARTIAL / NOT_READY_FOR_FULL_RUNTIME.** User-requested publication of local Astra documentation by the independent supervisor. This is a documentary snapshot, not an authorization to change production code, a conductor assignment, or a full runtime acceptance.

- Local code commit: `a4e3ff0abde88d5cbe054d5e79adabb6713582f2` — **not published** as of this capture. Last published [Astra branch commit 98d7965](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/98d7965e5821a6a2711d07148cf16214d30085bb); do not use that older commit as proof of the newer tests. Code patch/bundle remain in the local worktree; they are not included here. Do not merge the entire branch into the GP020/030 integration.
- Start with [latest report](Astra-Reports/2026-12-02/GP-040-LOCAL-REPORT.md), [plan](Astra-Reports/2026-12-02/GP-040-DetailedPlan.md), [progress](Astra-Reports/2026-12-02/GP-040-Progress.md), [handoff](Astra-Reports/2026-12-02/Handoff.md), [native boundary](Astra-Reports/2026-12-02/NativeBoundary.md), [native verification (historical)](Astra-Reports/2026-12-02/NativeVerification.md).
- Evidence: [source/evidence hash manifest](Astra-Reports/2026-12-02/Evidence/gp040-evidence.json), [41 runtime](Astra-Reports/2026-12-02/Evidence/runtime-result.txt), [35 field](Astra-Reports/2026-12-02/Evidence/field-result.txt), [45 ticket](Astra-Reports/2026-12-02/Evidence/ticket-result.txt), [1/1 synthetic UE pose automation](Astra-Reports/2026-12-02/Evidence/pose-result-sanitized.json). Read from local files, not rerun or independently hash-verified; UE build/link PASS reported by Astra, not full project build. Raw logs remain local.
- T1 portable scoped verified; T2 partial (no real native AST action); T3 partial (field adapter/clearance, actual admission/profile/body/POI pending); T4 partial foundation (rollback action state, missing domain transport and actual MP); T5 open (remaining consumers, action matrix, graph/performance/regression).
- Next critical path: native selection and callsite, real profile/admission and Motion Warping compatibility, agreed GP020 domain hook by the sole integrator, pawn/AnimBP/IK and state transport, one actual host/client action before broadening. Tester-ready request only after concrete integration SHA and manifest. No autonomous login/reconnect, no second authority; latest main decisions take precedence.
- Snapshot provenance: six local GP040 Markdown documents and compact evidence files. Local account paths replaced with placeholders; known internal links adjusted for snapshot layout, other historical references retain their original context. Pose JSON contains only relevant test results; device identifiers and hardware details omitted. Evidence manifest retains original local-file hashes, not hashes of redacted snapshots. No secrets, full logs, code or binaries uploaded.

