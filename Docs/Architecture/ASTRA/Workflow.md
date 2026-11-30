# Agenci, workflow i strategia modeli

**ANALIZA I REKOMENDACJE.** Nie zmieniają ochrony operacyjnej AGENTS/CONDUCTORS. Wiążąca zasada dowodów: A-012. Ocena dotyczy udokumentowanej pracy, nie domniemanej tożsamości/modelu wykonawcy. Dowody i ograniczenia w [Evidence](Evidence.md).

## 1. Ocena kompetencji i decyzji

| Przypadek | Ocena na podstawie wyników | Zalecana obsada / następny krok |
|---|---|---|
| GP-000 audyt | Wartościowe rozpoznanie singletonów, Pawn0, zapisów i zależności AST. Odróżniano statyczną analizę od runtime. Brak pełnego baseline nie jest brakiem kompetencji. | Nie reaktywować wszystkich wykonawców; zwykły ChatGPT korzysta z istniejących kontraktów przy konkretnej zmianie. |
| GP-010 ruch i B2b | Test faktycznego przesunięcia/Y=0 miał zbyt wąską zdolność wykrycia nieprawidłowego gait. User wykrył animację biegu przy chodzeniu; dodatkowy handoff uczciwie ograniczył wcześniejszy PASS. To luka kryterium jakości, nie dowód świadomego fałszowania. | Dotychczasowy wykonawca może kontynuować z instrukcją pomiaru intent→effective state→velocity→anim. Nie potrzeba droższego modelu. |
| FIX-001 | Naprawa kontraktu possession/StateManager zamiast ręcznego podniesienia prędkości; causal A/B i potwierdzenie użytkownika. Dobry wzorzec diagnozy. | Obecny agent samodzielnie w podobnych ograniczonych naprawach. |
| GP-020-A | Użyteczny seam AST, scoped test K/S, zachowany ruch. Wynik geometrii nie rozstrzyga dynamiki. Błędem byłoby rozszerzenie jego PASS na pełny backend. | Obecny agent dla zapytań i granicy AST, z A-001–004; nie zlecać mu budowy własnego solvera. |
| GP-020-B | Pinned solver, offline testy i pomiary to dobry fundament. Nie dowodzą native AST/MP; raport zakresu ma znaczenie. | Obecny agent dla dependency/adapter testów. Zwykły ChatGPT wystarczy. |
| GP-020-C | Dynamiczny prototyp ma ograniczenie przyspieszenia, więc teza „wyłącznie bezwarunkowe ustawianie prędkości” byłaby nieprawdziwa. Native Chaos Pendulum failed observed, ragdoll nie zamknięty; wcześniejsze scoped PASS nie spełniają całej bramki. | Może kontynuować adapter native według Physics, ale nie samodzielnie uznać obecnego hybrydowego testu za docelową architekturę. Nie powtarzać otwartej diagnozy bez kontraktu własności. |
| GP-020-D/D2 | Istotny postęp: trakcja i reakcja podpory, snapshot/app state, wspólny krok, poprawki reset/logout i diagnoza po dopasowaniu klatek. Uczciwe FAIL/BLOCKED. Cold prediction i callback barrier nadal nieprodukcyjne. | Kontynuacja tego samego agenta z precyzyjnym Physics §5. Osobny nowy chat tylko przy utracie kontekstu lub powtarzaniu wykluczonych hipotez, nie jako kara za brak RAM. |
| GP-020-E | Rozróżnia statycznie odczytaną topologię PPT od runtime i aktywacji. Nie sprzedaje importu assetów jako rozwiązania fizyki. | Wynik archiwalny do wykorzystania; brak potrzeby kolejnego ogólnego researchu. |
| Dyrygent GP-020 | HOLD C i dalsza weryfikacja D zasadne. Problem: zbyt długo pozostawiony niezamknięty kontrakt właściciela/czasu i metryki MP, stale narastające checkpointy. Sama liczba iteracji nie dowodzi niekompetencji: wiele dotyczy rzeczywistych różnych ograniczeń. | Obecny Dyrygent z decyzjami ASTRA i krótką kolejką zależności. Nie przejmuje wyboru architektury ani nie rozpoczyna kolejnego backendu bez przesłanki. |
| GP-020-AUTO / FIX-002 | Ochrona wejścia i procesu jest uzasadniona, ale zero-focus stało się kosztownym podprojektem. Późniejsze ograniczenie S/S2 i ponowne użycie P/R jest racjonalne. Hosted USER32 failure nie dowodzi niemożliwości lokalnej. | Ten sam AUTO-A/P/R dla jednego zatwierdzonego pilota po zasobach. Nie nowy zespół i nie trzeci harness. |

Nie znaleziono dostatecznej podstawy do stwierdzenia, że wskazany agent jest ogólnie niezdolny do swojego zadania. Znaleziono **konkretne niewystarczające rezultaty**: pełna kompatybilność C, produkcyjna sieć D, runtime AUTO. Nie wolno ich odebrać jako ukończonych. Najpoważniejsze błędy rozumowania, których dalsza praca ma unikać: solver benchmark=gra, pozycje z dwóch czasów=desync, plane lock=true2D, snapshots=replikacja, seed=stan świata, build=mechanika.

Warunek zmiany wykonawcy: po dostarczeniu tej instrukcji nadal dwukrotnie powtarza tę samą sfalsyfikowaną hipotezę bez nowego dowodu, zataja zakres FAIL lub nie potrafi przedstawić minimalnego przypadku. Najpierw krótki handoff zwykłemu ChatGPT. Liczba „dwa” jest praktycznym sygnałem review, nie mechanicznym systemem oceny osoby.

## 2. Mniej kosztów bez uboższych dowodów

Jedna karta aktualnego stanu etapu: cel, aktualny tested/delivery SHA, właściciel/slot, tabela bramek, blokery, następny eksperyment. Surowe logi/chronologia w istniejących raportach. Nie przepisywać tej samej historii do progress, handoff, checkpoint, plan i Bugs. Linkować dowód; w Bugs zapisywać uogólnioną przyczynę/rozwiązanie dopiero gdy rozstrzygnięte.

Przed kolejną próbą zapisać trzy zdania: hipoteza, pomiar ją rozróżniający, decyzja po wyniku. Jeśli kolejny run nie rozstrzyga żadnej alternatywy, nie jest uzasadniony. Nie powtarzać całego GP-010 po wąskiej zmianie callbacku.

Klucz ponownego użycia wyniku:
tested source/dependency/asset/config hashes + engine/toolchain + harness/scenario version + role/topology + warunki istotne dla twierdzenia.
Nowy commit dokumentacyjny nie unieważnia działającej DLL. Zmiana motoru unieważnia próby fizyki, lecz nie automatycznie test formatu manifestu. Nowy build nie dziedziczy gameplay PASS bez zgodności istotnych zależności.

Warstwy dowodów: pure invariants i parsery offline → integracja solvera → build UE → celowany gameplay SP/MP → soak/scale według ryzyka. Uruchamiać najmniejszy test rozstrzygający, ale przekraczać granicę runtime zawsze, gdy twierdzenie dotyczy rzeczywistej mechaniki. Jedna sesja MP może zebrać wiele niezależnie oznaczonych scenariuszy przy tym samym bezpiecznym stanie. Nie przedłużać runu kosztem ochrony.

Zachować jeden slot ciężkich zasobów. Przygotowanie analizy/kodu/scenariusza można wykonywać bez UE; nie trzymać procesu podczas pisania raportu. Nie robić nowego pełnego checkoutu projektu. Archiwizować małe artefakty kandydata i preimages według istniejących reguł. Nie odtwarzać starych cache/intermediates, które nie należą do zmienianego zakresu.

Częste pełne skany ochronne i capture mogą dominować test. Zmierzyć osobno overhead i duty cycle; test z długimi przerwami nie dowodzi płynnej rozgrywki. **Propozycja do zatwierdzenia**, jeśli zmienia aktualne reguły: pełny inventory przed/po, ciągły tani guard krytycznych plików/procesów w trakcie, skan pełny po sygnale naruszenia. Do zatwierdzenia nadal obowiązują dotychczasowe zabezpieczenia; nie wolno agentowi samemu ich wyłączyć dla lepszego wyniku.

## 3. AUTO/FIX-002 — jeden dalszy krok

FIX-002 Proposal jest projektem, nie wykonanym systemem. AUTO ma już A/B/I, zbudowany P, runner R i preflight P02. Runtime gameplay nadal NOT_RUN. Nie wydawać kolejnych tokenów na dowodzenie offline tego samego.

Zachować dwa profile wejścia:
- physical: dowodzi również drogi OS/focus/mapping; wymaga właściwych zabezpieczeń pulpitu;
- native InputKey/action: pozwala powtarzać gameplay bez fizycznego kliknięcia, lecz nie potwierdza działania Windows mapping/focus.

Nie utożsamiać bezpośredniego wywołania akcji mechaniki z native input przez faktyczny PlayerController. Capture dotyczy viewportu gry, nie prywatnego pulpitu. Offscreen nie gwarantuje niższego zużycia pamięci. Job limit poniżej realnego working set nie jest optymalizacją.

AUTO-08 już dopuszcza incydentalny chwilowy focus w jednym pilocie; nie prosić ponownie o tę samą zgodę, nie rozszerzać jej na deliberate input/desktop ani cały workflow. S/S2 zamknięte; nie wracać do nich bez nowej przesłanki. Po zakończeniu optymalizacji i nadaniu slotu sprawdzić zgodność istniejącego P build + R runner, a potem jeden bounded pilot. Dokładne zasady operacyjne pozostają w AUTO dokumentacji. Brak naturalnego focus transition oznacza brak dowodu tej szczególnej bramki, nie ogólny FAIL poprawnego gameplayu.

D i AUTO zmieniają wspólne pliki (m.in. GameMode/build). Nie scalać ślepo całych gałęzi. Integrator porównuje zakresy, tworzy minimalny wspólny kandydat i testuje przecięcie lifecycle/input. To nie zadanie tego audytu dokumentacyjnego.

## 4. Strategia modeli i osobiste zaangażowanie Astry

Domyślnie Dyrygent i wykonawcy pozostają zwykłym ChatGPT. Nie ma obowiązkowej hierarchii modeli ani potrzeby użycia Sol/Luna/Astra do zbierania logów, buildów, obsługi narzędzi i raportowania.

| Warunek | Właściwa eskalacja | Zakres i oczekiwana wartość |
|---|---|---|
| Duży, lecz jasno określony mechaniczny refactor adaptera/formatu | Opcjonalny Sol, jeżeli zwykły wykonawca nie utrzymuje poprawności diffu; Luna dla zamkniętej kontroli spójności | Mały kontrakt, testy i konkretne pliki; wybór na podstawie wyniku próbnego, nie nazwy modelu. |
| Powtarzalny błąd przy Mover/NP po właściwym trace; dwa warianty kolejności ticku nadal sprzeczne | Najpierw celowany review Sol lub nowy ChatGPT znający UE | Ustalenie jednego seam koordynatora; nie ponowny audyt całego projektu. |
| Dowód, że ograniczona domena nie może spełnić jednocześnie wymaganej interakcji i uzgodnionego latency/CPU | **Opcjonalna konsultacja Astry, decyzja użytkownika** | Przeprojektowanie wyłącznie protokołu predykcji/ownership na podstawie minimalnego reproduktora i pomiarów. Wartość: uniknięcie wielomiesięcznej błędnej migracji; pozostawienie bez rozstrzygnięcia grozi strojeniem progów maskującym defekt. |
| Model płynu/terenu nie spełnia zachowania masy i budżetu po poprawnej implementacji dwóch uzasadnionych wariantów | Celowany review algorytmu; Astra dopiero przy konflikcie wymagań | Rozstrzygnięcie modelu/przybliżenia, nie pisanie wszystkich efektów i testów. |

**Na dziś nie rekomenduję żadnego zadania wymagającego osobistego przejęcia przez Astrę.** Physics/Foundation powinny wystarczyć do dalszej pracy zwykłego ChatGPT. Potencjalna późniejsza konsultacja dotyczy konfliktu architektonicznego z dowodem, nie rutynowej trudności. Precyzyjne instrukcje zmniejszają potrzebę eskalacji, ale nie są gwarancją wyników na niezmierzonym docelowym sprzęcie.
