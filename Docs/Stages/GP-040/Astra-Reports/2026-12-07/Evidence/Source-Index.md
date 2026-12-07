# Źródła — czytać selektywnie

Odczyt lokalny 2026-12-07. Bez zapytań GitHub/ReMCP. Manifest źródeł i dostawy obok tego pliku. Zakończenie GP-030 przyjęte zgodnie z bezpośrednią decyzją użytkownika, nie na podstawie historycznego CP25.

| Cel | Lokalizacja / ograniczenie |
|---|---|
| bieżące zasady | `D:/PWG/AGENTS.md` |
| nadrzędna architektura | `D:/0 Sirro/Reports/GP-030-Analysis/Sources/GitHub/main/ASTRA.md`, `Docs/Architecture/ASTRA/Foundation.md` w tym samym katalogu; kopia historyczna, statusy etapów zastąpione instrukcjami użytkownika |
| zakres 040/050 i przeniesienie late join | `D:/0 Sirro/Reports/GP-030-Analysis/Sources/Continuation/GitHub/TheGreaterPlan.md`, sekcje 040/050 |
| istniejące adaptery 040 | `%USERPROFILE%/.codex/worktrees/gp040-technical/Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Traversal` oraz `Private/Traversal`; nie są jeszcze częścią aktywnego D:/PWG |
| poprzednie testy i braki 040 | `D:/0 Sirro/Reports/GP-030-Analysis/Sources/Continuation/GP040/GP-040-LOCAL-REPORT.md`; wcześniejszy plan/progress w tym samym katalogu |
| dokładne AST grafy i granica skutków | `D:/0 Sirro/Reports/GP-030-Analysis/Sources/Continuation/GitHub/GP040-NativeBoundary.md`; GUID/hash historyczne — przed asset mutation sprawdzić aktualny używany asset |
| późny join / trusted producer | `D:/0 Sirro/Reports/GP-030-Analysis/Sources/Continuation/GitHub/GP050-H4-CP37.md`; nie wykonywać starych wrapperów/overlay ponownie |
| obecna wspólna aktywacja | `D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Integration/GP020GP030J1.h`, `Private/Physics2D/GP020Terrain/JointRuntime32.h`, `JointBoundary32.h` |
| renderer/field/transport | `Public/WorldField/J1FieldOwner.h`, `J1RenderOwner.h`, `J3FieldWireA.h`, `ActiveSetA.h`, `J3TransportLimits.h` w aktualnym module |
| support GP-030 | `Private/WorldField/Traversal/NativeStandingSupport32.h` — exact read-only standing support, nie grip/motor |
| trwałość | `Public/WorldField/Persistence/F5CommitContract.h`, `F5AsyncCommitGate.h`, `F5DurableOwner.h`, `F5Journal.h` |
| używane native callsites | `Private/Physics2D/GP020D32/Runtime32.inl`, `Private/PWGv3SandboxGameMode.cpp` (PreLogin/Login/AcceptJ3VerifiedConnection), `Private/Physics2D/GP020Terrain/J3SessionCapability32.h` |
| historyczne scoped proof cold terrain | `D:/0 Sirro/Reports/GP-031-A-20261206/CP24-Checkpoint.md`, `CP25-Checkpoint.md`; nie traktować ich jako dowodu nowego GP-050 |
| opcjonalne narzędzia assetów | `D:/0 Sirro/Reports/NeoStack/NEOSTACK.md`; właściwe kategorie 01/03/04, nie całe API |

Nie przeczytano ponownie wszystkich raportów wykonawców, nie audytowano GP-020/030. Źródła wystarczyły do określenia granic integracji. Istotny nowy odczyt: rootHash obejmuje tick/transaction, co wyklucza ciche przepięcie archiwalnego snapshotu do nowej osi NP. PreLogin/Login w aktywnym J3 nadal odmawiają nowej zdalnej sesji.

`Reference/GP040-existing-source.zip` zachowuje istniejące źródła Traversal oraz Tools/GP-040 bez dotykania checkoutu. To archiwum kodu zastanego, nie nowa implementacja z tego zadania. Manifest aktualnego modułu służy powiązaniu compile proof, nie jest poleceniem nadpisania nowszej pracy.
