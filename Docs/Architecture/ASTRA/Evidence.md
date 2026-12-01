# Audyt — ustalenia i granice dowodów

**ANALIZA, nie nowy rejestr norm.** Wnioski architektoniczne są w Decisions i modułach SPEC. Audyt wykonany samodzielnie, 2026-11-30. Nie wykonano nowych buildów, gameplayu ani operacji na oryginalnych zapisach/aktywnych gałęziach. To celowe: GP-020 wstrzymano na czas optymalizacji komputera, a dostępne dowody wystarczają do wielu rozstrzygnięć architektonicznych.

## 1. Pochodzenie i zakres

Rzeczywisty dostęp GitHub potwierdzono odczytem listy gałęzi, drzewa i plików. Main przy rozpoczęciu: `8bcec8956e80c1742c31153611d8794c55e1e4ac`. Lokalny katalog Source nie jest checkoutem Git; nie wykonano klonu całego projektu.

Przeczytano obowiązkowe AGENTS, CONDUCTORS, TheGreatPlan, TheGreaterPlan, Bugs&Solutions, DetailedPlan i Progress GP-000/010/020. Uzupełniająco: raporty A/B/C/D/E, D2 build/network diagnosis, FIX-001/002, AUTO integration/P02/S2 oraz istotne audyty AST/network i niezintegrowany B2b AdditionalDiagnosticHandoff. Analiza ma największą szczegółowość w fizyce i kontraktach GP-030–050. Nie deklarujemy przeczytania każdego logu, każdego binarnego assetu ani całego prywatnego kodu Unreal/AST.

Klasy dowodów:
- **KOD** — bezpośredni odczyt przypiętej wersji implementacji; potwierdza strukturę, nie runtime.
- **API** — niezależny odczyt metadanych GitHub/CI; nie zastępuje odczytu wszystkich logów.
- **RAPORT** — wynik opisany przez wykonawcę/Dyrygenta; brak ponownego uruchomienia przez audytora.
- **WNIOSEK** — rozumowanie na powyższych danych; przyczyna niepotwierdzona eksperymentem pozostaje hipotezą.

Porównano ancestry/metadane i zakresy plików wszystkich istniejących gałęzi work/audit względem przypiętego main. Dokładne heady i ahead/behind: [Branches.json](Branches.json). Historyczne audit/gp-000-* są diverged, lecz zawierają raporty z odpowiednikami w main; nie są nowymi aktywnymi implementacjami. B2b dodatkowy handoff nie jest przodkiem main i został osobno przeczytany. Samo diverged nie dowodzi, że treść nie została przeniesiona inną metodą; nie utożsamiamy ancestry z równoważnością zawartości.

Najważniejsze niezintegrowane linie:
- C `5bb9e29cd2536147b6c60fb45d2f609ce5fb6ea6`: 11 ahead / 24 behind.
- D `0badcfab8282918dc90cfd6f0447ea83cafc8b7f`: 52 ahead / 24 behind; obejmuje rozwój po C.
- AUTO integration `a939928dcf0e844e32c2168556bb353f65119492`: 32 ahead / 19 behind.
- AUTO P02 `4e2641f5d02639f08075f603671a39618e5d4360` oraz S2 `7cace388a5b72e6f3c72d879b05d19910cbadf8e`: po 35 ahead / 19 behind.
Nie scalono ich kodu w tym audycie. Dokumenty mogą się do nich odwoływać po SHA, nawet gdy nie ma ich w main.

## 2. Ustalenia weryfikowane w kodzie

### E-01 — K/S nie jest wyborem pełnej dynamiki

[PWGv3MoverPhysics2D.h](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3MoverPhysics2D.h) Resolve/Commit używa proposed move AST, zapytań do rewizjonowanej geometrii i pojedynczego commit bez UE sweep. To wartościowa granica integracji. S jest geometrią Box2D, a nie niezależnym pełnym b2World dla każdego Pawna. Raport [ResearchReport.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Docs/Stages/GP-020/Tasks/GP-020-E/ResearchReport.md) dodatkowo rozróżnia K/A, B i C. **Wniosek:** tańszy K nie uzasadnia wyboru jako docelowego solvera postaci↔dynamiczne obiekty. Nie ma podstaw do skasowania zapytań K.

### E-02 — FIX-001 naprawia własność

[PWGv3SandboxGameMode.cpp](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp) zawiera RefreshASTPossession, wywołania OnPossess/AcknowledgePossession oraz cleanup poprzedniego Pawna przy OnUnPossess. To rzeczywista zmiana kontraktu StateManager, a nie mnożnik prędkości. [FinalDelivery.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Docs/Fixes/FIX-001-Locomotion/FinalDelivery.md) opisuje A/B 165→około375 cm/s i sprint585, z potwierdzeniem użytkownika w planach. Dane prędkości są **RAPORTEM**, nie nowym pomiarem. **Wniosek:** skuteczny wzorzec naprawy i dowód, że sama obecność właściwego Pawn/animacji nie zapewnia pełnej kompatybilności.

### E-03 — D ma ograniczony motor i wzajemność

[World32.h](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h): traction, support sampling, step, capture/restore. Źródło oblicza relative velocity, effective mass oraz skończony impuls; stosuje reakcję na podporę. Obciążenie kontaktowe bierze z impulsów z ograniczeniem; próg support normal i separation jest jawny. Capsule friction=0 ogranicza podwójne naliczanie trakcji w tym fixture. **Wniosek:** twierdzenie „D zawsze narzuca prędkość i ma nieskończoną siłę” jest nieprawdziwe. Pozostają testy pierwszego kontaktu, zmian podpory, szerokich mas i pracy napędu.

W tym samym kodzie body templates wyłączają sleep/contact recycling (około linii188–205). To zrozumiałe ustawienie diagnostyczne, lecz nie dowód docelowej wydajności. Snapshot zapisuje obraz solvera i stan aplikacji; restore ponownie wiąże user data. Ograniczenia liczby rekordów/graczy/historii są ograniczeniami prototypu, nie specyfikacją świata.

### E-04 — architektura predykcji D jest przejściowa

[Runtime32.inl](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Runtime32.inl):
- Resolve wymaga StepMs=16 i kolejnego native frame; zwraca ostatni ukończony stan, zbiera intencje. Ostatni Pawn uruchamia StepCommon. Rzeczywisty wspólny krok istnieje, ale zależy od callbacków i kompletnego zestawu Pawnów.
- PlayerArray/Pawns i watchdog wykrywają niezgodność; to fail-fast, nie kompletny protokół dynamicznego członkostwa.
- MakeSeed (około linii124) odmawia native fixture; sam patch native hooks nie wystarczy do obecnej ścieżki seed/prediction.
- PredictCold32 (około linii307) tworzy świeży świat i odtwarza fixture/seed przy predykcji. Nie jest persistent wspólną symulacją klienta. Remote input bazuje na znanym stanie; nie jest pełną historią innych graczy.
- Seed ma mały stały limit bodies i parametry fixture; nie obejmuje dowolnego terenu/więzów docelowego świata.

[Session32.h](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Session32.h) zawiera journal, confirm, retire i seal/reset. Poprawki lifecycle mają wartość; nie należy ich przepisywać bez powodu. **Wniosek:** lokalny replay nie wystarcza do deklaracji produkcyjnej predykcji wieloobiektowej. Wymiana koordynacji i klienta jest konieczna, rdzeń solvera nie musi być wymieniony.

### E-05 — granica AST ma znany koszt migracji

[AST-Contracts.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Docs/Stages/GP-000/Tasks/GP-000-B/AST-Contracts.md) wskazuje wielu konsumentów Actor/Spline, motion warping, based movement i liczne odwołania w grafach. Raport koryguje wcześniejsze twierdzenie o zamrażaniu ruchomych podpór: istnieją relative targets i point velocity. [Network-Authority.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Docs/Stages/GP-000/Tasks/GP-000-D/Network-Authority.md) wskazuje singleton CharacterId/Pawn0 w legacy oraz rozróżnia BP replication metadata od pełnej walidacji serwerowej. To audyt źródłowy wykonawców, nie kompletne nowe odczytanie prywatnych grafów przez Astrę. **Wniosek:** nie dziedziczyć tych założeń do field/streaming; nie przepisywać działających moving-support mechanizmów na podstawie nieaktualnej diagnozy.

## 3. Wyniki prób — zachowany zakres

### E-06 — B i C

[TestResults.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Docs/Stages/GP-020/Tasks/GP-020-B/TestResults.md) raportuje 31/31 dla przypiętego Box2D3.1.1 na Windows/Linux. Podawane p95 około47.2µs/39.919µs dla zestawu10k segmentów/64 moverów i około10.56MB solvera nie zawierają pełnego UE/bridge/render/network. To dowód przydatności biblioteki, nie obietnica budżetu gry.

[FinalDelivery.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/5bb9e29cd2536147b6c60fb45d2f609ce5fb6ea6/Docs/Stages/GP-020/Tasks/GP-020-C/FinalDelivery.md) zachowuje native Pendulum FAILED_OBSERVED, problemy pin/ejection/desync i niedomknięty ragdoll. Prototyp C ma już bounded acceleration impulse. Native Chaos reference jest inną ścieżką niż Box2D dynamic fixture; nie przypisywać jej awarii automatycznie solverowi Box2D. C1/C2 scoped PASS i udany exit późniejszego harnessu nie zamykają C3 ani 2D ragdoll. HOLD Dyrygenta jest zasadny.

### E-07 — D kontakt i replay

[Decision01-Results.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Docs/Stages/GP-020/Tasks/GP-020-D/Decision01-Results.md) / [Decision02-Results.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Docs/Stages/GP-020/Tasks/GP-020-D/Decision02-Results.md) / [Decision03-Results.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Docs/Stages/GP-020/Tasks/GP-020-D/Decision03-Results.md) dokumentują kolejne próby. Pierwotne 15PASS/4FAIL z penetracjami około−4.40/−5/−2.74cm nie zostało „naprawione” samym CCD. Cztery pełne world steps odświeżające kontakty poprawiły zestaw do19/19; dalsze adapter/replay gates rozszerzono. **Wniosek:** rozróżnić refresh kontaktów i substeps solvera. To rozwiązanie scoped, nie gwarancja przy dowolnym stosie/terenie.

### E-08 — MP04 i D2: stan kontra prezentacja

[Decision04-D2-NetworkDiagnosis.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Docs/Stages/GP-020/Tasks/GP-020-D/Decision04-D2-NetworkDiagnosis.md) analizuje wcześniejsze logi zamiast nowego runtime. Raport MP04: wspólne frame1543/1543, authority replay30/30, settle12/12; jednoczesne porównanie sprint hosta na proxy dawało p95 około203.669cm/max223.023cm, inny kierunek p95 około33.343cm — FAIL pozostają.

D2 dopasował autorytatywne i autonomiczne rekordy **tej samej klatki**: dla ostatniej próbki AP/frame1540 par, median około0.040cm, p95 około1.163cm, max około1.457cm; inne warianty próbkowania mają inne maksima. To mocny argument przeciw utożsamieniu całego wcześniejszego dystansu z błędem solvera, lecz nadal **RAPORT**, nie niezależnie przeliczony przez ten audyt komplet raw logów.

Przy585cm/s samo100ms opóźnienia daje58.5cm różnicy położenia. Próg25cm odpowiada około42.7ms; nie można jednocześnie wymagać go od porównania z proxy celowo opóźnionym100ms i traktować przekroczenia jako dowodu wadliwego stanu. Nie oznacza to akceptacji widocznych200cm. Trzeba zmierzyć efektywny wiek stanu, input delay i wygładzanie. Startup ensure/ring warning jest obserwacją, jego przyczyna nie została rozstrzygnięta. Engine patch na tej podstawie byłby przedwczesny.

### E-09 — najnowszy D2 build i brak zasobów

[Decision04-D2-RuntimeBuild01.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Docs/Stages/GP-020/Tasks/GP-020-D/Decision04-D2-RuntimeBuild01.md) i [Decision04-D2-Checkpoint02.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/0badcfab8282918dc90cfd6f0447ea83cafc8b7f/Docs/Stages/GP-020/Tasks/GP-020-D/Decision04-D2-Checkpoint02.md) opisują build z testowanym source10b9576c4c36b97a9f2b70377316f53ae18c5730,26/26 na obu OS oraz reset/logout. Niezależny odczyt [GitHub Actions46387976637](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46387976637) potwierdził **completed/success i dokładny head SHA**. Liczby przypadków i runtime build/restoration pozostają raportem wykonawcy, nie niezależnym re-run.

Runtime MP dla najnowszego kandydata nie wykonano z powodu resource admission. Historyczne wymagania dwóch procesów nie są bieżącym pomiarem dostępnej pamięci. Slot zwolniony w najnowszym handoff; główny progress nadal zawiera wcześniejszy SLOT_GRANTED. Polecenie użytkownika o pauzie ma pierwszeństwo. To ograniczenie zasobów/koordynacji, nie dowód niekompetencji D.

### E-10 — AUTO i FIX-002

[Proposal.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/8bcec8956e80c1742c31153611d8794c55e1e4ac/Docs/Fixes/FIX-002-BackgroundGameplayTesting/Proposal.md) to propozycja NOT_AUTHORIZED w swoim historycznym kontekście. Późniejszy [GP-020-AUTO-Progress.md](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/a939928dcf0e844e32c2168556bb353f65119492/Docs/Stages/GP-020-AUTO/GP-020-AUTO-Progress.md) dokumentuje właściwe decyzje AUTO-08–11, R i P02: istniejący build, runner10/10, blokadę zasobów i brak nowego gameplayu. USER32 error1114/ograniczenia job w S/S2 są wynikami danego środowiska, nie dowodem ogólnej niemożliwości testów w tle.

P02 nie wdrożył kandydata ani nie uruchomił gry. Incydentalny focus już zaakceptowano dla jednego pilota, deliberate desktop/input nadal zabronione. Powtarzanie researchu/odbudowy tego samego systemu byłoby stratą. Nie ogłaszamy AUTO gotowym do produkcyjnego odbioru mechanik.

## 4. Klasyfikacja przyczyn GP-020

| Kategoria | Co wynika z dowodów |
|---|---|
| Błędna implementacja | Potwierdzony wcześniej FIX-001 ownership; w D konkretne niepełne native seed i ograniczenia lifecycle. Nie wszystko jest awarią samego Box2D. |
| Błędna/niedokończona integracja | Największe obecne ryzyko: per-Pawn callback barrier, cold reconstruction, wielość timeline, nieprzeniesione native constraints/ragdoll. |
| Ograniczenia technologii | Solver nie daje za darmo Mover integracji, trwałego formatu i pełnej sieci. Snapshot API eksperymentalne; dynamic character rollback trudniejszy od geometric. |
| Wiedza wykonawców | Są luki i przejściowe uproszczenia, ale również poprawne testy, ograniczenia sił, replay i korekta diagnozy. Brak dowodu ogólnej niekompetencji. |
| Decyzje Dyrygenta | HOLD i ochrona zasobów właściwe. Za późne usztywnienie kontraktów czasu/authority oraz nadmierne rozdrobnienie dokumentacji zwiększają koszt. |
| Fundamentalna architektura | Fizyczna 2D gra MP jest wykonalnym kierunkiem do walidacji. Produkcyjne utrwalenie niezależnych światów predykcji dla kontaktujących Pawnów i dwóch solverów jest niewłaściwe. Rozwiązanie: Physics, nie porzucenie wizji. |

## 5. Najważniejsze luki całego planu

P0: jeden właściciel fizyki i spójny czas; transakcja rewizji/epoki na granicy materii, kolizji, traversal, sieci i zapisu.
P1: dalekie koordynaty/lokalne domeny; connectivity po usunięciu; ochrona zależności regen; ograniczenie aktywności i historii.
P1: kryteria modelu wody/energii i zachowanie masy przed efektami; product SLA i reguły ratunku.
P2: powielanie chronologii i zbyt szerokie regresje; authoring/progresja odsunięte zbyt późno.
To są luki konkretyzacji i kolejności, nie negacja wartości całego dotychczasowego planu.
