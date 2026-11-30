# Materiały referencyjne

**INFORMACYJNE.** Źródła zewnętrzne sprawdzone2026-11-30; dokumentacja online może się zmieniać. W implementacji przypiąć wersję dependency i sprawdzić deklaracje w jej źródle. Wnioski/projekty ASTRA są własną syntezą, nie obietnicą dostawcy technologii.

| Źródło | Znaczenie i granica |
|---|---|
| [Box2D3.2 Character Mover](https://box2d.org/documentation/md_character.html) | Rozróżnienie geometric/dynamic, ograniczone motory, ostrzeżenie o trudności rollback dynamic interaction. Nie gotowy kontroler AST. |
| [Box2D Snapshot](https://box2d.org/documentation/group__snapshot.html) | Pełny stan solvera w obrazie, brak app hooks/user data, format eksperymentalny i zachowanie błędu restore. Nie format aplikacyjny PWG. |
| [Box2D Simulation](https://box2d.org/documentation/md_simulation.html) | Krok, kontakty, substeps i warunki deterministyczności. Nie dowód deterministyczności całej integracji UE. |
| [Box2D3.2 release notes](https://box2d.org/documentation/md_release__notes__v320.html) | Nowe funkcje i threading; trzeba kontrolować sumę workerów UE/solvera. |
| [Epic Mover, UE5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/mover-in-unreal-engine) | Modularny ruch i backendy rollback; dokładny seam potwierdzić w zainstalowanym UE5.8.1. |
| [UMoverNetworkPredictionLiaisonComponent](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/Mover/UMoverNetworkPredictionLiaisonCo-?application_version=5.8) | Punkt startowy do przeglądu adaptera NP, nie potwierdzenie gotowego wspólnego rollbacku Box2D. |
| [PPT ResearchReport](../../Stages/GP-020/Tasks/GP-020-E/ResearchReport.md) | Istniejący wartościowy katalog topologii constraints/napędu. Statyczny research, nie zweryfikowany import gameplayu/MP. |

## Reuse zamiast własnej technologii

Box2D: solver, joints, collision, broadphase, snapshots lokalne — tak; własny rigidbody solver — nie.
UE: Tasks, Enhanced Input, AST Mover/StateManager/animacje, istniejące narzędzia capture — ponownie wykorzystać przez adapter.
Iris/ReplicationGraph: wybór dopiero na podstawie użytej konfiguracji i liczby obiektów/AOI; nie rozwiązuje automatycznie protokołu chunk revisions.
Voxel/3D terrain plugin: nie domyślny fundament siatki2D; wymagałby udowodnienia kontroli nad materią, konturem i siecią.
GPU fluids/particles: przydatne dla renderu; nie przenosić autorytetu serwera na GPU bez pomiaru readback i deployment.
Embedded storage: możliwa pomoc dla transakcji, nie zastępstwo za jawny schemat i ledger.

## Dlaczego nie więcej narzędzi i eksperymentów w tym audycie

Najważniejsze niepewności architektoniczne rozstrzygają dostępne źródła i logika kontraktów. Runtime podczas pauzy komputera nie był uzasadniony. Brakujące próby są wymienione w Risks/Physics; nie zamieniono ich na deklarację PASS. Dalszy research ma odpowiadać na konkretne otwarte pytanie, nie odtwarzać całego audytu.
