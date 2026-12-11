# TheGreaterPlan.md
## Sirroh AST — Where Noita Meets Rain World | PWG v3

**Wersja 1.0 — 2026-11-28. Status: szczegółowy plan wykonawczy do przeglądu, nie rozpoczęto implementacji.**

Źródła projektu: [TheGreatPlan.md](TheGreatPlan.md) (decyzje DEC-001–014 i uzasadnienia), [AGENTS.md](AGENTS.md) (obowiązkowe reguły), [Bugs&Solutions.md](Bugs%26Solutions.md) (ryzyka i wiedza), [CONDUCTORS.md](CONDUCTORS.md) (koordynacja, zarządzanie kontekstem i handoff), bazowy commit dokumentacji `f62efd546f919201a1e7cbc7c1cec55c6db58366`. Starsze założenia PWG v2 nie są wymaganiami v3. Ten dokument uszczegóławia kroki, nie zastępuje rejestru decyzji. Żadna propozycja techniczna nie jest dowodem działania. W przypadku konfliktu najnowsza decyzja użytkownika ma pierwszeństwo.

## 1. Co budujemy i czego nie budujemy

Świat proceduralny w Unreal Engine: czytelna, organiczna i monumentalna przestrzeń inspirowana Rain World, połączona z niszczalną, reaktywną materią inspirowaną Noitą. Nie kopiujemy assetów, kodu ani konkretnych regionów tych gier.

### Niezmienniki

- Gameplay, ruch, walka, pociski, interakcje, kolizje i fizyka wyłącznie w X/Z. Brak trzech pasm, brak możliwości obchodzenia przeszkód przez Y. Oś Y tylko wizualna: tła, paralaksa, dekoracje i kolejność rysowania. Modele i animacje 3D mogą pozostać warstwą renderowania.
- Teren naturalny oraz konstrukcje mają być niszczalne. Narzędzia destrukcji dopiero po uzyskaniu zdolności/narzędzi traversal pozwalających przemierzać zniszczony świat. Świat bazowy ma być przechodni w ramach dostępnych zdolności. Nie obiecujemy przechodniości po dowolnej celowej destrukcji; projektujemy reguły ratunkowe.
- Rodzina biomu zależy od globalnego X, jego odmiana od głębokości względem bazowej powierzchni. Topologia jaskiń wyprzedza wodę. Świat rozwija się w poziomie i w dół (Abyss bez z góry ustalonego ostatniego poziomu), koszt zależy od aktywnych regionów, nie od całkowitej historii świata.
- Regeneracja wyłącznie niezamieszkanych w danej chwili regionów; serwer uwzględnia wszystkich graczy. Kontrakt uwzględnia strefy wyłączone z regeneracji, np. zajęte/chronione przez graczy oraz ważne lokacje; szczegóły ochrony później. Nie mylić z niezniszczalnością. Progresja jest zapisywana osobno, nie kasujemy postępu ani zapisów PWG v2.
- Rain World od pierwszego widocznego prototypu; nie szare bloki jako jedyny efekt, nie filtr na geometrii 3D, nie dekoracje udające przechodnią przestrzeń.
- Performance First, Multiplayer First, Traversal First, Sandbox First, Gameplay Verification First, Persistent Knowledge. Zero Actorów/UObjectów/koliderów per piksel lub potencjalny uchwyt naturalnego terenu. Nie przenosimy nieefektywnego modelu ParkourActor per krawędź.
- PWG v2 i jego produkcyjny przepływ pozostają sprawne. Nowy system opt-in, własna mapa, konfiguracja i zapisy. Integracja z menu i migracja wyłącznie za osobną zgodą użytkownika.

### Zakres i granice pierwszego wydania

Najpierw grywalny pionowy wycinek, następnie skalowanie i systemy materii. Docelowy system nie musi symulować każdego odległego piksela co tick. Nie budujemy własnego silnika od zera, nie zmieniamy wersji UE ani nie modyfikujemy silnika bez nowej decyzji. Rozbudowa questów, pełnego ekosystemu, kompletnego balansu oraz wszystkich biomów jest osobnym zakresem po udowodnieniu fundamentów. Nie zastępujemy istniejącej walki i parkouru przypadkowymi uproszczeniami.

## 2. Proponowana architektura i kontrakty danych

Nazwy robocze, do weryfikacji po audycie; moduły logiczne nie muszą oznaczać osobnych pluginów. Preferowana granica to izolowany plugin runtime AST_PWGv3, opcjonalny moduł edytorowy i cienki adapter do gry. Sprawdzić zależności UE/AST, nie tworzyć cykli modułów. Jeżeli nie da się bezpiecznie izolować zmian w oryginalnym projekcie, przerwać i uzgodnić rozwiązanie (DEC-013).

| Moduł | Dane wejściowe | Wynik i odpowiedzialność |
|---|---|---|
| World Addressing | WorldID, seed, globalne X/Z, wersja | Stabilne ChunkID i RegionID, lokalne współrzędne, precyzja |
| Biome Field | Seed, X, bazowa głębokość | Rodzina, profil, wagi przejść, geologia i oprawa |
| Macro Topology | RegionID, profil, progresja | Graf komór, wejścia/wyjścia, złącza POI, planowane trasy |
| Material Field | Graf, reguły geologii, mutacje | Autorytatywna siatka X/Z: materiał, zajętość, wymagany stan fizyczny |
| Terrain Mutation | Intencja, narzędzie, stan | Zweryfikowana transakcja zmian, dirty tiles, rewizje |
| Physics 2D | Pole materii, obrysy, stan brył | Ruch i kolizje X/Z, zapytania, kontakty, autorytatywne reakcje |
| Traversal | Kontury, profil zdolności, obrys postaci | Uchwyty na żądanie, akcje, graf osiągalności |
| Material Simulation | Aktywne kafle, reguły, kroki czasu | Piasek, płyny, temperatura, ogień, odłamki, stan granic |
| Visual World | Profile, pole, topologia, światło | Czytelny teren, kompozycja warstw, tła i efekty; brak autorytetu gameplayu w Y |
| Streaming/Scheduler | AOI wszystkich graczy, priorytety, budżety | Ograniczone zadania, residency, prefetch, publikacja wersji |
| Network Authority | Intencje graczy, stan serwera | Walidacja, AOI per klient, snapshot/delta/resync, late join |
| Persistence/Regeneration | Seed, wersja, epoka, ochrona, stan graczy | Zapis progresji, tymczasowe zmiany, bezpieczne przywrócenie regionów |
| AST/POI Bridge | Istniejące mechaniki i adaptery | Rzeczywista postać, wejście, animacje, IK, walka i obiekty w 2D |
| Sandbox/Telemetry | Scenariusz, seed, build, input | Uruchamianie, powtarzalne testy, dowody i benchmarki |

### 2.1. Kontrakt świata i deterministyczność

- Klucz bazowy: WorldID, WorldSeed, GeneratorVersion, BiomeConfigHash, ChunkID(X,Z); dynamiczny stan dodaje RegionEpochID i Revision. Rewizja identyfikuje konkretny stan, nie sam czas. Rozróżnić wersję protokołu, formatu zapisu i generatora.
- Współrzędne globalne całkowitoliczbowe, preferowane int64 z kontrolą zakresu. Poprawne floor-div/mod dla ujemnych współrzędnych; lokalne pozycje w fizyce i renderingu, badanie dużych odległości i origin rebasing. Nie obiecywać matematycznej nieskończoności.
- Niezależne, stabilnie kluczowane strumienie losowości dla topologii, biomów, materiałów, dekoracji i POI. Wynik nie może zależeć od kolejności streamingu, liczby workerów ani kolejności graczy. Hash kanonicznych danych, testy cross-process i wspieranych platform. Nie utożsamiać seeda z deterministyczną symulacją fizyki.
- Jedno źródło prawdy dla materii. Kontury, kolizje, dane traversal i rendering są reprezentacjami pochodnymi, oznaczonymi rewizją. Mutacja wielochunkowa otrzymuje identyfikator transakcji. Stare wyniki workerów nie mogą nadpisać nowszych danych.
- Granice: złącza grafu generowane z klucza wspólnej granicy, ghost/halo tiles dla obliczeń sąsiedztwa. Jednoznaczny właściciel zmian granicznych, brak szwów i podwójnego zastosowania mutacji. Test narożników czterech chunków.
- Oddzielić rozdzielczość materiałów, pikseli artystycznych, kolizji i próbek traversal. Rozdzielczość fizyczna musi zachować najwęższe przejścia i istotne cechy ruchu; nie może istnieć istotna niewidzialna przeszkoda. Każde uproszczenie ma tolerancję i test.

### 2.2. Strategia fizyki i parkouru

Najwyższe ryzyko: dotychczasowe AST/Mover, Blueprinty parkouru, Motion Warping i kolizje są zaprojektowane pod UE i świat 3D. Nie zakładać, że istniejący system zadziała z nowym solverem bez adaptacji. Preferowany docelowy solver/queries 2D, niezależne od osi Y. Porównać własną prostą kolizję kinematyczną 2D i dojrzały backend 2D (np. Box2D jako kandydat, po sprawdzeniu wersji, licencji, integracji i benchmarku). Ograniczony do płaszczyzny adapter kolizji UE można użyć jedynie jako wariant przejściowy po uzgodnieniu; Chaos z zablokowaną osią nie jest docelowym solverem 2D. Nie wprowadzać niepotrzebnego drugiego autorytatywnego świata fizycznego.

Parkour: lokalny indeks konturów i segmentów, zapytanie zależne od pozycji, kierunku, obrysu postaci i akcji. Uchwyt zawiera ChunkID, EpochID, Revision, pozycję/segment, normalną, typ, ewentualnie lokalną referencję bryły. Stabilność uchwytu sprawdzana po mutacji; nie replikować wskaźników. Zachować animacje, wybieranie akcji, IK i WarpTargets, lecz przeprowadzić audyt wszystkich konsumentów LedgeActor/Get Spline, nie tylko Find Parkour Location. Legacy POI przez adapter. Uchwyt usunięty podczas zwisu/vault/mantle powoduje bezpieczne przerwanie lub rewalidację, nie sztuczną kolizję.

### 2.3. Multiplayer i regeneracja

Serwer autorytatywny także w singleplayer (ta sama ścieżka mutacji). Klienci odtwarzają bazę dopiero po potwierdzeniu zgodności; mismatch wymaga snapshotu albo jawnego odrzucenia niezgodnej wersji. Zmiany pogrupowane w rewizje, delta lub snapshot zależnie od kosztu, kontrola limitów wiadomości i backpressure. Zdarzenia kosmetyczne osobno. AOI per połączenie, serwer symuluje sumę obszarów wszystkich graczy; nakładające się regiony nie są dublowane. Nie wysyłać pełnego mesha przy zniszczeniu ani Actorów per komórka. Symulacja płynów/brył jest autorytatywna, klienci interpolują lub wyświetlają kosmetykę.

Regeneracja proponowana jako zegar/epoka serwera i selektywne kwalifikowanie regionów. Region może mieć wcześniejszą epokę, jeśli pozostaje zajęty lub chroniony. Nie generować ponownie tylko dlatego, że klient opuścił AOI. Warunki: brak gracza w regionie i bezpiecznym marginesie, brak aktywnej ochrony, brak konfliktu z transakcją/streamingiem. Przygotować nową wersję poza aktywnym stanem; ponownie sprawdzić warunki tuż przed publikacją. W przypadku wejścia gracza anulować/odroczyć. Granice regionów, podpory, ruchome bryły i przepływy muszą mieć jawny kontrakt. Odrzucać stare delty, uchwyty i wyniki workerów po zmianie epoki. Nie kasować stanu progresji. Wygasłe dane terenu usuwać dopiero po bezpiecznym zapisie i potwierdzonym przejściu epoki. Regeneracja jest kontrolowanym źródłem/ujściem materii. Interwał, lore, roszczenia gracza, ważne miejsca, reguły offline i los przedmiotów do osobnych decyzji.

## 3. Mapa realizacji i zależności

Wszystkie kroki początkowo PROPOSED. Zależności oznaczają minimalne bramki, nie zgodę na automatyczną implementację. Po uzgodnieniu kroku: PLANNED -> IN_PROGRESS -> VERIFIED -> ACCEPTED, albo BLOCKED/FAILED. VERIFIED to wynik techniczny, nie akceptacja użytkownika. PLAN-000…050 w TheGreatPlan.md są obszarami nadrzędnymi, identyfikatory GP-xxx są krokami wykonawczymi.

| ID | Etap | Zależności | Rezultat |
|---|---|---|---|
| GP-000 | Audyt, baseline, odzyskiwalny backup | brak | Wiemy, co działa i jak wrócić |
| GP-010 | Sandbox i real-input harness | 000 | Test z Play, AST, host/klient |
| GP-020 | Kontrakty, prototyp fizyki 2D i decyzja backendu | 010 | Ruch i kontakty X/Z, bez dryfu |
| GP-030 | Material Field, adresowanie, kolizje i oprawa bazowa | 020 | Mała scena z materią, konturem i stylem |
| GP-040 | Data-driven traversal i model zdolności | 030 | Prawdziwy parkour bez per-edge Actorów |
| GP-050 | Mutacje terenu, replikacja i wersjonowane snapshoty | 030, 040 | Kopanie/niszczenie i poprawna replikacja |
| GP-060 | Biomy i topologia organicznych jaskiń | 040, 050 | Grywalny pionowy wycinek z dwoma rodzinami |
| GP-070 | Streaming, scheduler, trwałość epoki | 050, 060 | Wieloregionowy świat, ograniczone zasoby |
| GP-080 | Abyss i makroskalowa nawigacja | 060, 070 | Generacja w dół i poziomie na żądanie |
| GP-090 | World Regeneration | 070, 080 | Bezpieczny reset niezajętych regionów |
| GP-100 | Materia sypka i odłączone bryły 2D | 050, 070, 090 | Reaktywna materia i fizyczne odłamki |
| GP-110 | Woda i pozostałe płyny | 100, 070, 090 | Przepływ w już istniejących jaskiniach |
| GP-120 | Temperatura, ogień, dym i reakcje | 100, 110 | Reakcje materiałów i spójne efekty |
| GP-130 | Nowy system POI, konstrukcje, interakcje i progresja | 040–120 | Wartościowe mechaniki AST w 2D |
| GP-140 | Biomy, tła i kompozycja — rozwinięcie | 060, 080, 120, 130 | Rozpoznawalny, bogatszy świat |
| GP-150 | Testy skali, stabilności i gotowość | 000–140 | Udokumentowany kandydat do akceptacji |
| GP-160 | Opcjonalna integracja produkcyjna | 150 + zgoda | Osobny wybór v3, bez nadpisania v2 |
| GP-170 | Wycofanie legacy PWG v1/v2 i usunięcie martwego kodu | Pełne ukończenie v3, 150, rozstrzygnięte 160 + osobna zgoda | Uporządkowany, w pełni funkcjonalny PWG v3 |

Minimalny prototyp sieciowy, wizualny i wydajnościowy pojawia się już w GP-010/020/030. GP-050 nie jest pierwszą chwilą, w której myślimy o sieci, GP-070 nie jest pierwszym momentem definiowania granic chunków, a GP-140 nie jest pierwszym momentem projektowania grafiki. Systemy od początku posiadają kontrakty pod późniejsze etapy; rozbudowa jest stopniowa.

## 4. Szczegółowe kroki wykonawcze

### GP-000 — Audyt i punkt startowy

**DEC-013 — 2026-11-28 (decyzja użytkownika):** Jedynym roboczym projektem jest `D:\0 Sirro\Unreal Projects\AST_V1_18`, synchronizowany z Google Drive. Pełny backup użytkownik już wykonał w `D:\AST_V1_18 - BACKUP`; służy wyłącznie do awaryjnego odzyskania. Nie twórz drugiej pełnej kopii, nie pracuj na backupie, nie uruchamiaj go, nie synchronizuj z nim zmian i nie wykonuj próbnego restore całego projektu. Nie modyfikuj go ani nie przywracaj plików bez odrębnej decyzji użytkownika. Snapshot własnego kodu na GitHubie, celowane backupy plików przed przyszłymi zmianami i odizolowane testowe sloty/kopie samych zapisów pozostają obowiązkowe. Sandbox to izolacja logiczna w oryginalnym projekcie, nie klon projektu. Jeśli nie można bezpiecznie izolować zmian lub zapisów, zgłoś BLOCKED i uzgodnij rozwiązanie; nie twórz samowolnie kopii projektu.
**Cel:** chronić aktualny projekt i ustalić bazę pomiarową. Nie zmieniać mechanik.
1. ReMCP: potwierdzić urządzenie, ścieżki projektu i silnika, dostępne miejsce, stan edytora, narzędzia build i faktyczne repozytorium. Sprawdzić zgodność lokalnego kodu z referencyjnym repo, bez nadpisywania zmian użytkownika.
2. Inwentaryzacja modułów, pluginów, map, assetów wspólnych, config, zapisów, net drivera, modelu sesji, Mover/Enhanced Input, postaci, parkouru, walki, interakcji, POI, generatora i stylu. Odczytać aktualne grafy Blueprintów lub ponownie je wyeksportować; wcześniejsze eksporty są wskazówką, nie pełnym audytem.
3. Zabezpieczyć snapshot kodu i manifest aktualnego projektu. Pełny backup użytkownika już istnieje; nie tworzyć kopii roboczej, nie wykonywać próbnego restore całego projektu. Przed przyszłymi zmianami nadal zabezpieczać konkretne pliki. Nie publikować pełnych assetów, zapisów i sekretów na publicznym repo.
4. Bazowa kompilacja, test uruchomienia produkcyjnej gry na testowej kopii zapisu, podstawowe akcje AST. Zebrać CPU/GPU, RAM/VRAM, czas klatki p50/p95/p99, server tick, liczbę Actorów, sieć, koszty parkouru i generacji. Ustalić rzeczywiste parametry kapsuły, skoku, chwytu, vaultu, lądowania, sterowania.
5. Udokumentować ograniczenia i kompatybilność zależności; sprawdzić licencje ewentualnych zewnętrznych bibliotek. Zweryfikować możliwości uruchamiania/sterowania ReMCP bez ingerencji w sesję użytkownika.
**Dostarczamy:** manifest, mapę zależności, baseline, checkpoint, logi i rzeczywiste zrzuty, listę problemów. **Bramka:** zweryfikowany snapshot kodu i baseline oryginalnego projektu; jeśli build już nie działa, jawnie BLOCKED i diagnoza, bez ukrywania problemu. **Rollback:** przed zmianami zachować dane, nic nie kasować.

### GP-010 — Izolowany Sandbox i testowanie gry
**Cel:** uruchamianie v3 w edytorze bez produkcyjnego menu.
1. Wydzielić opt-in plugin/moduł zgodnie z zależnościami; mapa L_PWGv3_Sandbox, własny GameMode i konfiguracja, osobny namespace zapisów. Brak pracy v3 w światach v2.
2. Uruchomienie rzeczywistej postaci AST, sterowania i istniejących mechanik na małej kontrolnej scenie. Test host/klient, osobne stany PIE i sesji. Zachować możliwość testu v2 bez zmian.
3. Panel debug: seed, pozycja startowa, głębokość, biom, scenariusz, restart/regeneracja tylko Sandboxu, kontury, traversal, stan sieci, budżety i kolejki. Nie wprowadzać globalnego debug menu.
4. Harness: w rzeczywistym oknie gry wykonać normalny input; zbierać klatki i telemetrię ruchu, logować seed/scenariusz/build. Testy automatyczne przez wejścia, nie bezpośrednio przez funkcję testowanej mechaniki. Skrypty odtwarzania i bezpiecznego zatrzymania własnych sesji.
**Bramka:** otwarcie mapy i Play, postać reaguje, host i klient poruszają się, dowody wejść/stanów; produkcyjne zapisy nienaruszone, v2 smoke test, czas uruchomienia i iteracji zmierzony. **Rollback:** wyłączyć/odłączyć Sandbox i przywrócić wyłącznie zmienione pliki.

### GP-020 — Fizyka i ruch 2D: decyzja technologiczna

**Decyzja Pawła 2026-12-06:** wybrano Pendulum-H jako jedyny docelowy wariant PWG v3; poprzedni Pendulum porzucono (zachować archiwum i oryginalne AST/v2). Late Join przeniesiono do GP-050, zachowując odmowę niezweryfikowanego dołączenia i zwykły MP w GP-020. Pozostałe kryteria bez rozszerzeń. Szczegóły: [AGENTS.md §40](AGENTS.md).
**Cel:** usunąć największe ryzyko przed inwestowaniem w generator.
1. Opisać kontrakt ciała, obrysu, sweeps/raycast, kontaktu, tarcia, skoku, grawitacji, ruchu i replikacji w X/Z. Ustalić konwersję cm/jednostek, czas kroku, lokalny origin, transform animacji.
2. Na tej samej scenie porównać kandydatów 2D: własny prosty kinematyczny backend i dojrzały solver 2D po audycie; osobno sprawdzić możliwość adaptera Mover i AST. Gdy pełna adaptacja wymaga więcej pracy, odizolować wąskie interfejsy, nie zmieniać v2 i nie wybierać po samym wyglądzie dema.
3. Testy: bieganie, skok, lądowanie, styk pod kątem, wąski przesmyk, szybki ruch, kontakt z ruchomym testowym obiektem, wejście gracza po stronie klienta; brak dryfu Y. Zmierzyć jitter, koszt kroków, korekty sieciowe, zgodność z animacjami. Test wydajności i stabilności, również przy różnym FPS.
4. ADR (Architecture Decision Record) z wyborem backendu, licencją, ryzykami, granicą adapterów, odrzuconymi podejściami i pomiarami. Jeżeli nie ma działającego kandydata, zawiesić skalowanie i opracować poprawki.
**Bramka:** realny ruch AST w jednej płaszczyźnie, autorytet serwera, fizyczne zapytania 2D, brak omijania przeszkód przez Y. Docelowy backend wybrany na podstawie dowodów, a nie deklaracji. **Nie obejmuje:** pełnej symulacji płynów i wszystkich akcji parkour.

### GP-030 — Pole materii, kontrakt chunków i pierwsza oprawa
**Cel:** dane terenu są wspólne dla kolizji, wyglądu i przyszłej destrukcji.
1. Zaimplementować globalne adresowanie i testy granic, stabilne identyfikatory materiałów, zwarte tablice, kafle jednorodne/puste, wersje i dirty regiony; brak obiektów per komórka.
2. Kilka sąsiadujących chunków na prostym kontrolnym seedzie. Kontur z granic pola, scalanie segmentów, uproszczenie z tolerancją, poprawne narożniki i otwory, kolizja 2D. Wersjonowane publikowanie danych, kolizji i renderingu; nie blokować gry na całej przebudowie.
3. Render pikselowy terenu z danych, ograniczona paleta, organiczne formacje, tekstura/erozja w skali świata, proste plany tła z paralaksą i czytelna sylwetka postaci. Dekoracje Y nie mają gameplayowych kolizji. Zaplanować materiałowe kanały oprawy zamiast generowania tekstury każdego obiektu w pętli.
4. Benchmark co najmniej kilku konfiguracji siatki/chunków (np. 128/256/512 komórek na bok jako kandydaci, nie docelowe wartości), koszt pamięci, kolizji, aktualizacji i uploadu. Dla kontroli: chunk 256x256 z 4 B/komórkę to 256 KiB samego pola, bez narzutów; faktyczne formaty i koszty zmierzyć. Dobrać skalę względem postaci, a nie względem dowolnej liczby pikseli.
**Bramka:** identyczne hashe bazy przy różnych kolejnościach generacji, poprawne przejścia między chunkami, realny ruch, zgodność widocznego terenu i kolizji, rzeczywiste rendery stylistyczne, wstępna tabela kompromisów. **Rollback:** poprzedni działający Sandbox i backend.

### GP-040 — Data-driven traversal i przechodniość
**Aktualny stan 2026-12-11:** GP-040 FINAL w zaakceptowanym zakresie CP890/C22; source `2509a07fb429ca93aa7acaae3872d4ef54866650`, integration `50515297d0cf6481b1bd2290c8b275a4ac863a05`. [Raport](RAPORT-GP040-DO-GP050.md) rozstrzyga zakres względem historycznych punktów poniżej. C22 PASS nie oznacza pełnej macierzy V40 ani nowego runtime/CI. Narrow Passage i docelowe BEAM/platformy jako właściwości komórek: GP-130; shimmy/corner Y-only: NOT_APPLICABLE_XZ. Nie planować ponownie producerów AST, fizycznego chwytu, historii akcji ani continuation/abort dla GP-050.

**Cel:** bezpośredni parkour na konturach świata, bez miliona aktorów.
1. Sprawdzić bieżące Blueprinty AST, wszystkie ścieżki Find Parkour Location, Hop/Drop/BackHop, Vertical Run, AirPredictPath, Get Spline/LedgeActor, WarpTargets, IK, animacje i RPC. Zweryfikować historyczne ustalenia RISK-001–003.
2. Wprowadzić indeks przestrzenny segmentów w aktywnych chunkach, zapytania C++ w zasięgu postaci, ciągłe punkty chwytu obliczane na żądanie, testy prześwitu i miejsca lądowania. Uchwyt z rewizją i lokalnym transformem dla brył ruchomych. Legacy adapter POI nie jest docelową reprezentacją terenu.
3. Adaptować konsumentów AST do wspólnego kontraktu, zachować animacje, IK, wybór akcji, Mover/kompatybilne wejście. Ograniczony pool proxy dopuszczalny jedynie jako przejściowa próba z pomiarem, nie per-edge rozwiązanie.
4. Zmierzyć rzeczywisty profil ruchu: zakresy skoku, vault, mantle, braced/free hang, hop/drop, wall run, nachylenie, szerokość chwytu i bezpieczne lądowanie. Stworzyć graf osiągalności z kierunkowymi przejściami, zależny od poziomu zdolności.
5. Testy normalnej ścieżki wejścia działającej gry, również dozwolonym sterowaniem w tle bez udziału użytkownika, dla każdej dostępnej akcji w obu kierunkach, nieosiągalnych uchwytów, granic chunków, fałszywych podpór, legacy POI, host/klient. Porównać liczbę Actorów/komponentów, trace, koszt zapytań i pamięć z obecnym modelem.
**Bramka:** rzeczywista postać wykonuje akcje, brak rosnącej liczby Actorów wraz z rozdzielczością terenu/krawędziami, klient i serwer uzgadniają cel, pomiary i regressions PASS. **Nie przechodzi**, jeżeli jedynie wygenerowano punkty chwytu bez wykonania animacji i ruchu.

### GP-050 — Destrukcja i minimalny kompletny protokół sieci
**Planowanie 2026-12-11:** zależności GP-030 i zaakceptowany zakres GP-040 są zamknięte; implementacja GP-050 nadal NOT_STARTED. [Aktualny plan wykonawczy](Docs/Stages/GP-040/Astra-Reports/2026-12-07/GP-050-DetailedPlan.md) osobno odbiera destrukcję, MP już przyjętych graczy, reconnect, pierwsze dołączenie nowego principal w aktywnej sesji oraz restart z zachowaniem terenu. Użyć bieżącej integracji C22 (w tym GP040 compact/cutover i F5), nie starego overlay GP030. Poniższe wymagania pozostają celem, a nie deklaracją wykonania.


**Przeniesione z GP-020 decyzją Pawła 2026-12-06:** dokończyć Late Join na podstawie zachowanego [handoff H4 CP37](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/2292fb43a203ce646d7a81a8d3770b4b2e6409c7). Brakuje rzeczywistego zaufanego producenta dowodu przed Login, integracji pojedynczej rezerwacji z possession i testów dołączenia/odmowy w działającej sesji. Zachować dotychczasowe źródła oraz fail-closed do rzeczywistego odbioru. Nie rozpoczynać GP-050 przed osobną autoryzacją.

**Nowsza decyzja użytkownika 2026-12-11 — D50-AUTH-DEV:** wymagany adapter przed spawn realizować przez lokalny serwerowy grant w kontrolowanym profilu Developer, według §7 [planu GP-050](Docs/Stages/GP-040/Astra-Reports/2026-12-07/GP-050-DetailedPlan.md). Produkcyjne auth nie jest warunkiem odbioru 050. Pojedyncza rezerwacja, odmowy, rzeczywisty reconnect i pierwszy join pozostają obowiązkowe. Historyczny brak providera powyżej nie wymaga teraz integracji Steam/EOS.

**Cel:** pierwszy prawdziwy destrukcyjny teren z synchronizacją, nie efekt kosmetyczny.
1. Autorytatywna intencja narzędzia, walidacja odległości, progresji i warunków, deterministyczny kształt mutacji, transakcja przez granice chunków. Narzędzie testowe tylko w Sandbox, docelowe odblokowanie progresji później.
2. Dirty tiles i lokalne kontury/kolizje/traversal. Rewalidacja uchwytu w trakcie akcji i bezpieczne spadanie, gdy podpora znika. Tworzenie nowych chwytów po destrukcji. Wersja renderingu i fizyki nie może prowadzić do trwałego niewidzialnego muru.
3. Replikacja podstawowa: handshake wersji, hash bazy, snapshot/revision, delta, deduplikacja, wykrycie braków, resync, limity transferu. Mutacje serwerowe z hosta i klienta, jednoczesne akcje, late join, reconnect, utrata pakietów, jitter i opóźnienie. Nie przesyłać całej mapy ani mesha po każdej akcji.
4. Minimalny zapis tymczasowych mutacji dla regionu, restart serwera i identyczny stan epoki, wersjonowanie formatu. Nie implementować jeszcze pełnego systemu regeneracji, ale od początku przewidzieć RegionEpochID i ochronę przed starymi wynikami.
**Bramka:** gracz faktycznie niszczy ścianę i przechodzi przez otwór, drugi gracz widzi i przechodzi przez to samo, zniszczenie uchwytu działa, mutacja graniczna i resync PASS; pomiar kosztu i rozmiaru delt. **Nie obejmuje:** automatycznej fizyki odłączonych brył i całej gamy materiałów.

### GP-060 — Biomy i organiczna topologia jaskiń
**Cel:** pierwszy pełny, mały grywalny świat w kierunku Rain World.
1. Deterministyczne rodziny biomów jako makroregiony X, odmiana według bazowej głębokości Z; profile materiałów, geologii, palet, tła i środowiska. Wykorzystać istniejące definicje po audycie. Minimum dwie kontrastowe rodziny z powierzchnią i podziemiem, nie tylko podmiana kolorów.
2. Makrograf komór, wspólne złącza graniczne, wejścia/wyjścia, główna droga i odnogi. Generowanie kształtów przez kombinację obwiedni, pól odległości, warstwowania i szumu; unikać schematu jednej podłogi/sufitu dla X. Filary, nawisy, studnie, pętle i komory różnych rozmiarów.
3. Walidator osiągalności korzysta z profilu GP-040; test głównej drogi i powrotu tam, gdzie wymagany. Deterministyczna lokalna naprawa niedostępnych przejść, ograniczona liczba prób i jawny fallback. Nie sprowadzać wszystkich jaskiń do schodków, nie opierać przechodniości na samym flood-fill.
4. Przejścia biomów i palet, odrębne plany tła, lokalna czytelna atmosfera i kompozycja, oświetlenie postaci. Wyraźne odróżnienie materii fizycznej od tła. Nie dodawać jeszcze wody jako warunku generowania topologii.
5. Test suite wielu seedów (startowo np. 20 stałych seedów automatycznych, większa próbka po pomiarach) oraz minimum kilka scenariuszy przejścia prawdziwym inputem. Weryfikacja zmian terenu, sieci, granic i renderów powierzchnia/podziemie.
**Bramka A — pierwszy grywalny pionowy wycinek:** dwa biomy, autentyczny parkour i destrukcja, host/klient, organiczne komory, rzeczywista stylistyka, brak krytycznych softlocków bazowego świata w zestawie testowym. Wymaga oceny użytkownika przed dużą rozbudową. Nie deklarować dowodu przechodniości każdego możliwego seeda.

### GP-070 — Streaming i wydajność wieloregionowa
**Cel:** koszt skalowany obszarami aktywności, nie całą mapą.
1. Stany Unloaded/Prefetch/Loaded/Active; oddzielne reguły dla renderingu, kolizji, symulacji, AOI i zapisu. Histereza, przewidywanie ruchu, aktywacja sąsiadów; zarezerwować obszary podpór/lotu/płynów.
2. Scheduler z limitami kolejek i publikacji per klatka, anulowaniem, odrzucaniem starych rewizji, priorytetami gameplayu. Zmierzyć koszt wątków, game thread, GPU upload, fizyki, zapisu; brak oczekiwania na zadania robocze w krytycznej ścieżce.
3. AOI per klient, suma aktywnych regionów wszystkich graczy, dedykowany serwer bez wizualiów. Wspólne regiony nie są liczone dwukrotnie. Prefetch i ograniczona transmisja snapshotów, resync po zmianie zainteresowania.
4. Persistence bieżącej epoki: kompaktowanie, atomowe checkpointy/odzyskiwanie, ograniczenie pamięci, odtwarzanie po odładowaniu, brak niejawnego resetu. Osobny zapis progresji, mechanizm ochrony stref w kontrakcie (szczegóły później).
5. Długa eksploracja X/Z, dwóch graczy blisko i bardzo daleko, wielokrotne wejścia/wyjścia, zniszczenia na granicach, nagłe przemieszczenie jako fixture, crash/restart na kopii danych. Testy sieci i p95/p99 oraz stabilności RAM.
**Bramka:** powtarzalna eksploracja bez rosnącej bez ograniczeń pamięci/kolejek; brak odładowania świata innemu graczowi; weryfikacja rzeczywistego zachowania i zapisów. Konkretne budżety z GP-000/030, nie arbitralne obietnice.

### GP-080 — Abyss i nawigacja w makroskali
**Cel:** świat bez zaprojektowanego ostatniego poziomu, z coraz większą skalą.
1. Hierarchiczna topologia regionów i stabilne przejścia w dół; określać głębokość względem bazowej powierzchni, nie zniszczonego terenu. Krzywe skali, trudności znalezienia zejścia, światła i odmian biomów; ograniczenia kosztu lokalnego.
2. Generowanie następnych regionów na żądanie, niezależnie od kolejności i od obecności powierzchni. Długie współrzędne i spójność złączy; brak konieczności trzymania całej historii grafu w pamięci. Główna droga zależna od poziomu zdolności, opcjonalne odnogi trudniejsze.
3. Monumentalne komory o różnej charakterystyce, pionowe studnie i wielopoziomowość, bez sztywnych poziomych korytarzy. Tła i paralaksa odzwierciedlają skalę. Nie generować ręcznego profilu dla każdego Abyss N.
4. Test kilku reprezentatywnych głębokości, także odległych regionów testowych, prawdziwego zejścia, powrotu tam, gdzie wymagany, dwóch graczy na różnych poziomach, granic i precyzji. Benchmark stałego obszaru aktywnego przy różnej głębokości.
**Bramka:** wiele poziomów/regionów generowanych i osiągalnych, brak arbitralnego ostatniego poziomu w logice, ograniczona pamięć i koszty, visual review. Nie utożsamiać testu kilku głębokości z dowodem nieskończonego działania.

### GP-090 — World Regeneration
**Cel:** świat leczy rany bez zapisu całej historii zniszczeń.
1. Serwerowy zegar/epoka, tabela RegionEpochID, Revision, statusu ochrony i kwalifikacji. Kontrakt pozwala chronić ważne/zajęte strefy, polityka roszczeń i częstotliwość później do uzgodnienia. Brak graczy w regionie i marginesie jest warunkiem bezwzględnym, nie wystarczy brak hosta.
2. Zaplanować reset deterministycznej bazy, prepare -> validate -> commit z ponowną kontrolą zajętości i ochrony; wejście gracza odracza. Synchronizować granice i zależne kolizje/traversal, odrzucać wyniki poprzedniej epoki. Jeśli sąsiedni region jest zajęty i reset mógłby go uszkodzić, odroczyć odpowiednią operację.
3. Osobno progresja/ekwipunek/questy i uzgodnione trwałe obiekty; kompaktowanie zmian epoki i wygaszanie danych wyłącznie po poprawnym checkpointcie. Nie resetować seeda ani danych v2. Los przedmiotów/nagród i budowli to otwarte reguły, zabezpieczyć przed duplikacją.
4. Testy dwóch graczy w różnych regionach, jednego wchodzącego w trakcie przygotowania resetu, stale zajętego regionu, testowej ważnej strefy, przejść granicznych, late join/reconnect, starych pakietów, restartu przed/po commit, długich cykli i rozmiaru zapisów. Zapisać rzeczywiste epoki regionów odroczonych.
**Bramka B — skalowalny żywy świat:** zniszczony region wraca do bazy wyłącznie bez graczy i bez ochrony; zajęte i chronione strefy pozostają niezmienione; progresja nie znika; stan serwera i klientów zgodny. Żadnych przywróconych ścian wewnątrz gracza ani podpór usuniętych przez reset. Szczegóły lore/claimów nie blokują prototypu kontraktu.

### GP-100 — Materia sypka i odłączone bryły 2D
**Cel:** pierwsza emergentna fizyka zamiast wyłącznie usuwania komórek.
1. Rejestr właściwości materiałów (gęstość, stan, wytrzymałość, tarcie, stabilność), lokalne reguły ruchu materii sypkiej, deterministyczne rozstrzyganie konfliktów i aktywne kafle/sleep/wake. Zdefiniować krok czasu, kolejność reguł i wymianę granic.
2. Wykrywanie odłączonych fragmentów przez lokalną analizę spójności z ograniczonym obszarem, bez globalnego flood-fill po każdej zmianie. Rozróżnić fragment wsparty poza analizowanym obszarem; nie powodować fałszywego masowego zawalania. Tworzenie ograniczonej liczby brył 2D albo materii sypkiej według pomiarów; stan, masa, kontakty i osiadanie/reintegracja.
3. Uchwyt na ruchomej bryle w lokalnym układzie, walidacja server–client, bezpieczne przerwanie. Nie przepisywać na siłę historycznego zatrzymania fizyki pushable; osobno zachować v2. Autorytatywne snapshoty/delty dla stanu gameplayowego.
4. Testy usunięcia podpory, brył przechodzących granice, uśpienia/wybudzenia, kolizji z postacią, wielu reakcji naraz, bilansu masy (gdzie obowiązuje), resetu i sieci. Mierzyć najgorsze przypadki, ograniczać kolejki bez arbitralnego znikania materii.
**Bramka:** rzeczywiste osypywanie/odłączanie, fizyczna reakcja w X/Z, brak permanentnego desyncu, budżet zmierzony. Nie twierdzić, że każda skała od razu symuluje pełną mechanikę strukturalną.

### GP-110 — Woda i płyny
**Cel:** przepływ reagujący na już istniejący teren i destrukcję.
1. Porównać model komórkowy objętości/ciśnienia i ewentualne inne metody 2D na tych samych scenach. Zdefiniować jednostki masy, przepływ grawitacyjny, zachowanie w spoczynku, granice aktywnych chunków i efekty odładowania.
2. Generować zbiorniki dopiero po topologii; profile biomów określają możliwość występowania wody. Płyn dostosowuje się do jaskini, nie projektuje jej układu.
3. Gameplay: wejście gracza, wyporność/opór i pływanie jeśli przewidziane przez AST, zniszczenie grobli, nowe połączenia, zalanie. Autorytet serwera, snapshoty/delty obszarów, lokalny rendering w stylu Rain World. Weryfikacja zgodności powierzchni fizycznej z wizualną.
4. Testy: zbiornik, połączone naczynia w zakresie wybranego modelu, przelew, przebicie ściany, granica chunka, uśpienie, gracz w wodzie, sieć, regeneracja niezajętego obszaru i przepływ przez jego granicę. Bilans masy z jawnie zdefiniowanymi źródłami/ujściami.
**Bramka:** płyn nie znika przy zwykłym streamingu, reakcja na zniszczenie działa, gra jest płynna w uzgodnionych warunkach, sieć i realny input PASS. Pozostałe płyny dopiero po stabilnej wodzie.

### GP-120 — Ogień, temperatura, dym i reakcje
**Cel:** stopniowo zbliżać się do emergentnych interakcji Noity, przy zachowaniu oprawy AST.
1. Ujednolicić reguły materiałowe i wymianę stanu (palność, temperatura, wilgotność, przemiany). Zacząć od kilku sprawdzalnych reakcji, bez kosztownej pełnej symulacji wszystkich komórek co klatkę.
2. Audyt istniejącego systemu ognia AST, zachować zaakceptowane wizualia i mechaniki tam, gdzie zgodne z 2D; adapter do pola materii i autorytetu serwera. Oddzielić ogień fizyczny od kosmetycznego dymu/iskier, nie replikować każdej cząstki.
3. Ogień i woda, mokry materiał, spalanie/zwęglenie, dym i światło według uzgodnionych reguł; aktualizacje aktywnych regionów, brak przepływu gameplayu przez Y. Reakcje z odłączonymi bryłami, granice i reset.
4. Testy rzeczywistych działań gracza, reakcje łańcuchowe, różne materiały, stress i replikacja; porównać z bazowym ogniem AST, nie nadpisywać jego produkcyjnej wersji.
**Bramka:** konkretne reakcje mają przewidywalne wyniki, wizualia są czytelne i spójne, budżety dotrzymane w testach. Rozszerzenia reakcji po akceptacji.

### GP-130 — POI, konstrukcje i progresja
**Cel:** proceduralny świat staje się częścią gry, zachowując mechaniki AST.
1. Rezerwacje POI na poziomie makrografu; złącza i wymagania traversal, budowa całkowicie nowego systemu POI v3 od podstaw w X/Z, bez przebudowy starego POI Kit; zachować możliwość reużycia assetów i mechanik AST. Naturalne i sztuczne formacje niszczalne, strefa chroniona przed regeneracją nie oznacza niezniszczalności. Własne role dla dekoracji i interaktywnych obiektów.
2. Adaptacja walki, pocisków, interakcji, podnoszenia, rzucania, pushables, ruchomych platform i potrzebnych systemów postaci do 2D; audyt wszystkich zależności Y. Zachować funkcje, nie kopiować 3D zachowania. Testy poszczególnych rzeczywistych akcji, animacji i sieci.
3. Progresja: matryca zdolności traversal i warunków odblokowania destrukcji, weryfikacja serwerowa; generator planuje główne trasy dla rzeczywiście dostępnych zdolności. Zaproponować użytkownikowi reguły ratunku po celowym zniszczeniu trasy (bez narzucania niezniszczalnych platform). Tryb debug nie jest docelową progresją.
4. Zapis trwałej progresji i stanów POI, reguły nagród/lootów, stref chronionych i zajętych przez gracza, odnowienia ważnych miejsc; decyzje użytkownika przed trwałym włączeniem. Test duplikacji przez reset, reconnect, wspólną eksplorację i różne poziomy zdolności.
**Bramka:** działające reprezentatywne POI, zgodne akcje AST, kontrolowana destrukcja konstrukcji, brak regresji w v2, uzgodnione reguły progresji i ochrony. Nie obiecywać automatycznej migracji POI/zapisów v2.

### GP-140 — Rozbudowa świata i oprawy Rain World
**Cel:** pogłębić już istniejącą podstawową stylistykę, nie ratować nią błędnej architektury.
1. Rozbudować zatwierdzone rodziny biomów i podziemne odmiany, kontrast geologii, warstwowanie, erozja, detale, ruiny, roślinność, wilgotność i lokalne warunki. Konkretna lista biomów i organizmów do akceptacji; nie narzucać pełnego ekosystemu.
2. Kompozycja skalowana głębokością: niezależne tła wieloplanowe, paralaksa, silne sylwetki i czytelne płaszczyzny; dekoracje nie blokują gameplayu. Kontrola palet, światła i ekspozycji, unikać wcześniejszego problemu z niemal całkowitą ciemnością. Rozpoznawalność powierzchni i podziemi tej samej rodziny.
3. Proceduralne dekoracje instancjonowane/batchowane, culling tylko wizualny, budżety efektów i światła, brak generowania nadmiarowych zasobów na serwerze. Nie poprawiać FPS przez ukrywanie niezbędnej kolizji lub fizyki.
4. Porównania realnych renderów dla tych samych seedów i kamer, powierzchnia, płytkie jaskinie, Abyss, przejścia biomów i destrukcja w ruchu. Ocena użytkownika, iteracje aż do akceptacji w granicach faktycznych możliwości.
**Bramka:** użytkownik akceptuje stylistykę i czytelność; pomiary i testy regresji nie wykazują niezaakceptowanych pogorszeń.

### GP-150 — Testy skali i kandydat do wydania
**Cel:** wykazać gotowość, a nie jedynie ukończone checklisty.
1. Automatyczny zestaw deterministycznych seedów, testy jednostkowe, integracyjne, właściwe uruchomienia gry z inputem, multiplayer, zapisy, crash recovery i migracja wersji testowych. Wzmacniać zestaw przez każdy wykryty błąd.
2. Scenariusze stresowe: jednoczesna destrukcja, płyny, bryły, ogień, streaming, 2/4 graczy rozdzielonych i razem, test większej liczby według celu produktu, długie sesje, duże odległości, regeneracja, late join, awaria sieci. Testy listen/dedicated zgodnie z docelowym hostingiem.
3. Profilowanie w reprezentatywnym buildzie (Development/Shipping odpowiednio), nie tylko PIE. Porównanie CPU, GPU, frame time, tick, RAM/VRAM, liczby obiektów, sieci, czasu i rozmiaru zapisu. Porównywać wyniki dla identycznych seedów, wejść, konfiguracji i sprzętu. Odrzucone kompromisy zapisać.
4. Test produkcyjnego v2 na kopii zapisu, build z v3 włączonym i wyłączonym, procedura rollbacku, brak wpływu zasobów v3 w v2. Raport wszystkich PASS/FAIL/BLOCKED/NOT_RUN z dowodami.
**Bramka C:** żadnego otwartego krytycznego problemu w uzgodnionym zakresie, wszystkie wymagane testy wykonane, znane ograniczenia jawne i zaakceptowane, użytkownik zatwierdza kandydata. Nie deklarować gotowości na podstawie samego kompilowania lub pojedynczego dema.

### GP-160 — Opcjonalna integracja produkcyjna
**Cel:** bezpieczne udostępnienie v3 bez utraty v2.
1. Tylko po odrębnej zgodzie: jawny wybór generatora/nowego świata, osobny format i wersja, bez nadpisania starych zapisów. Migracja jeżeli wymagana — osobny projekt z próbami na kopiach i polityką niezgodności.
2. Zabezpieczyć menu, hostowanie, progresję, assety i zależności. Testy całego przepływu nowego i starego świata, install/cook/package według celu produktu, reconnect i rollback.
3. Użytkownik decyduje, czy v3 jest domyślny, opcjonalny lub pozostaje eksperymentem. Zachować działający v2 i odzyskiwalny checkpoint.
**Bramka:** jawna akceptacja integracji i wyników, nie automatyczna konsekwencja GP-150.

### GP-170 — Wycofanie legacy PWG v1/v2 i końcowe porządki

**Decyzja użytkownika (2026-12-07):** porządki po PWG v1 i PWG v2 są osobnym, końcowym etapem, dopiero po pełnym ukończeniu i potwierdzeniu funkcjonalności PWG v3. Status: DEFERRED / NOT_STARTED. Nie jest to zadanie GP-040 ani któregokolwiek wcześniejszego etapu.

**Cel:** pozostawić spójny projekt PWG v3 bez zbędnych pozostałości poprzednich generatorów i martwego kodu.

1. Warunek rozpoczęcia: ukończenie i akceptacja wszystkich wymaganych funkcji PWG v3, pozytywny odbiór GP-150, rozstrzygnięcie i wykonanie GP-160, jeżeli jest wymagany do docelowego uruchamiania gry, oraz osobna decyzja użytkownika o rozpoczęciu wycofywania legacy. Sam działający prototyp, kompilacja albo zakończenie jednego etapu nie spełniają tego warunku.
2. Dopiero wtedy zidentyfikować nieużywane systemy v1/v2, martwy kod C++/Blueprint, stare generatory, niepotrzebne assety, mapy, konfiguracje, zależności i ścieżki uruchamiania. Sprawdzić również referencje pośrednie (soft references, Asset Registry, konfiguracja, dynamiczne ładowanie i cook/package). Brak bezpośredniego wywołania nie dowodzi, że element jest zbędny.
3. Zachować wszystkie komponenty używane przez v3, niezależnie od ich pochodzenia: współdzielone mechaniki AST, zaadaptowane systemy proceduralne, materiały, animacje, efekty, roślinność i inne wartościowe zasoby. Nie usuwać danych użytkownika ani historycznych zapisów bez odrębnej decyzji.
4. Ustalić odzyskiwalny checkpoint i listę zatwierdzonych elementów do wycofania; usuwać wyłącznie potwierdzone zbędne elementy w odwracalnych pakietach. Zachować potrzebne archiwum kodu i zasobów bez powielania całego projektu bez potrzeby. Uporządkować pozostałe referencje, zależności, konfigurację i dokumentację.
5. Zweryfikować pełny build i cook/package właściwego celu oraz regresję rzeczywistego PWG v3: start gry, SP/MP, zapis/odczyt, generacja i streaming, traversal, destrukcja i pozostałe zatwierdzone mechaniki. Porównać rozmiar projektu i liczbę wycofanych elementów, nie deklarować z góry konkretnych oszczędności.

**Bramka:** PWG v3 nadal w pełni funkcjonalne po usunięciu potwierdzonego legacy, brak uszkodzonych referencji i regresji, udokumentowany rollback oraz akceptacja użytkownika. Przed osobną aktywacją GP-170 nie usuwać starego trybu i chronić zasoby współdzielone oraz zapisy. Zgodność wyłącznie ze starym trybem nie ma pierwszeństwa nad rozwojem lub jakością PWG v3 i nie jest bramką odbioru v3. Kontrakty używane przez PWG v3 nadal wymagają weryfikacji. Nie rozpoczynać teraz audytu ani porządków GP-170.

## 5. Wydajność — plan pomiarów i decyzji

Nie ustalać docelowego rozmiaru komórki z góry. Kandydaci testowi porównywani z identycznym seedem, rozmiarami postaci, scenariuszem, liczbą graczy i sprzętem. 60 FPS (16,67 ms na klatkę) to proponowany punkt odniesienia, nie gwarancja. Tick 30/60 Hz jako warianty do badania, początkowo 2 i 4 graczy. Ustalić docelowy sprzęt i hosting po GP-000. Dla każdej konfiguracji podać p50/p95/p99, nie tylko średnią.

| Budżet | Co mierzyć | Kiedy |
|---|---|---|
| CPU klienta i serwera | Game/render/worker threads, physics, tick, hitches | od GP-010 |
| GPU | Frame time, fill/upload, VRAM, światła i tła | od GP-030 |
| Pamięć | Aktywne chunki, bytes/cell, cache, kolejki, bryły, Actor/UObject count | od GP-030 |
| Traversal | Czas zapytania, trace per gracz, koszt dirty region, false grips | od GP-040 |
| Mutacja | Czas od inputu do autorytatywnej zmiany i poprawnej kolizji | od GP-050 |
| Sieć | Bajty/s per klient, rozmiary snapshotów/delt, resync, RTT i backlog | od GP-010/050 |
| Streaming | Czas przygotowania, publikacji, anulowane zadania, pamięć po długiej eksploracji | od GP-030/070 |
| Persistence | Czas save/load, rozmiar danych epoki i chronionych regionów, recovery | od GP-050/090 |
| Symulacja | Aktywne komórki, kroki/s, bilans materii, zachowanie w stresie | od GP-100 |

Procedura: baseline -> pomiar wariantów -> wąskie gardło -> zmiana -> powtórzenie scenariusza -> zapis decyzji. Ustalić limity kolejki i pracy game thread przed skalowaniem. Gdy przekroczone, najpierw profilować, ograniczać pracę zbędną, batching, dirty regions, sleep, kompresję i LOD wizualny. Nie ukrywać błędów gameplayu w imię FPS. Nie zakładać, że GPU zawsze wygrywa z CPU; uwzględnić readback i autorytatywny stan serwera. Dla chronionych regionów i stale zajętych obszarów regeneracja nie gwarantuje stałego rozmiaru zapisu — mierzyć i kompaktować.

## 6. Weryfikacja, bezpieczeństwo i zasady wykonania

### 6.1. Definicja ukończenia każdego kroku

- Przed pracą: sprawdzić aktualność dokumentów nadrzędnych, w tym CONDUCTORS.md, najnowsze SHA i decyzje; przy pierwszym wejściu zapoznać się z pełnymi wymaganiami, potem odczytywać zmienione i potrzebne sekcje; określić konkretny zakres, testy, budżet i rollback. Stworzyć backup zgodnie z AGENTS.md i pracować na wyodrębnionej gałęzi/checkpointcie. Nie zmieniać rzeczy poza zakresem.
- Kod i pliki lokalne muszą odpowiadać rzeczywistemu commitowi GitHub; sprawdzić diff, hashe, build log i test results. Build exit 0 nie zastępuje wyników testów.
- Test mechaniki: uruchomić rzeczywistą grę przez ReMCP, normalne sterowanie klawiaturą/myszą lub równoważne odtwarzanie inputu, zobaczyć przebieg i końcowy stan. Teleportacja i bezpośrednie wywołanie funkcji mogą przygotować scenę lub uzupełnić test, nie mogą zastąpić badanej akcji. Testy pozytywne, negatywne i regresyjne; dla sieci rzeczywisty host/klient. Dla grafiki rzeczywiste rendery/klatki. Dla wydajności powtarzalne pomiary.
- Testy mogą być wykonywane wielokrotnie, bez narzuconego przez użytkownika limitu iteracji; faktyczne limity ReMCP/ChatGPT i zasoby pozostają. ReMCP podstawowy, MCPENROUZ fallback tylko gdy konieczne. Nie sterować innym oknem ani zamykać procesów użytkownika. Nie uruchamiać podwójnych buildów; monitorować sesję.
- Każde FAIL: reprodukcja, dowód, diagnoza/hipoteza, poprawka, ponowienie, wpis w Bugs&Solutions.md. BLOCKED/NOT_RUN nie jest PASS. Użytkownik nie jest testerem podstawowych błędów, lecz ocenia efekt i akceptuje decyzje.
- Po kroku: dokumentacja dowodów i commit, aktualizacja TheGreatPlan.md (decyzje), TheGreaterPlan.md (statusy/kolejność), Bugs&Solutions.md (wiedza), AGENTS.md tylko przy zmianie zasad. Nie nadpisywać historii nieudanych prób. Nie rozpocząć kolejnego kroku samowolnie. Dyrygent utrzymuje GP-xxx-DetailedPlan.md i GP-xxx-Progress.md; wykonawcy zapisują odrębne raporty i handoff przed utratą kontekstu zgodnie z CONDUCTORS.md.

### 6.2. Minimalny raport etapu

```text
GP-xxx / status / data
Zakres oraz zmiany względem poprzedniego checkpointu
Commit kodu i weryfikacja zgodności lokalnej
Backup + procedura cofnięcia
Build / testy: PASS, FAIL, BLOCKED, NOT_RUN
Seed / mapa / build / sprzęt / liczba graczy / wejścia
Oczekiwany wynik vs obserwacja / log / screenshot / telemetria
Pomiary oraz porównanie baseline
Regresje PWG v2 i AST
Otwarte ryzyka, decyzje użytkownika, następny krok
```

Dane dowodowe lokalnie np. Saved/ChatGPT/PWGv3/GP-xxx/<run-id>/; w repo raporty tekstowe i bezpieczne referencje, nie sekrety, licencjonowane assety ani dane użytkownika. Rzeczywiste pliki, SHA i statusy dopiero po wykonaniu testów.

## 7. Otwarte decyzje i rejestr ryzyk

| ID | Ryzyko / decyzja | Moment rozstrzygnięcia |
|---|---|---|
| D-01 | Backend 2D, adaptacja Mover/AST, licencje i fizyka dynamiczna | GP-020 |
| D-02 | Rozmiar komórki/chunka, tolerancje konturu, skalowanie pikseli | GP-030/040/050 |
| D-03 | Ruch, profil zdolności, bezpieczne przejścia, granice adaptacji Blueprint | GP-040 |
| D-04 | Protokół snapshot/delta, UE networking, listen/dedicated, platformy i liczba graczy | GP-000/050/070 |
| D-05 | Konkretne rodziny biomów, zakres i szerokość przejść | GP-060, rozwój GP-140 |
| D-06 | Krzywe skali/trudności Abyss i wymagania powrotu | GP-080 |
| D-07 | Interwał regeneracji, ochrony ważnych i zajętych stref, stan offline, granice i loot | GP-090/130; szczegóły uzgodnić później |
| D-08 | Symulacja daleka, uśpienie, bilans masy, bryły i płyny | GP-100/110 |
| D-09 | Progresja mobilności przed destrukcją, polityka ratunku i questów | GP-040/130 |
| D-10 | Docelowe budżety i jakość na sprzęcie użytkownika | GP-000/030, cyklicznie |
| D-11 | Migracja v2, integracja menu, ostateczna zgoda | GP-160 |
| D-12 | Czy ReMCP stabilnie umożliwia build i rzeczywiste sterowanie oraz jakie ma limity | GP-000/010 |

Największe ryzyka: niekompatybilność AST z fizyką 2D, niemożliwe do przejścia organiczne jaskinie, rozbieżność kolizji/obrazu po destrukcji, koszt aktualizacji i replikacji, odłożona regeneracja regionów chronionych, wizualna nieczytelność. Odpowiedź: wcześniejsze bramki GP-020/040/050/060/090, małe działające prototypy, testy i rollback, nie wielka jednorazowa implementacja. Historyczne RISK-001–003 z Bugs&Solutions.md pozostają referencjami do sprawdzenia.

## 8. Kolejny krok i stan

GP-000: ACCEPTED_WITH_LIMITATIONS, bramka G zaakceptowana przez użytkownika (DEC-014, 29.11.2026), A–D VERIFIED scoped, E2 rzeczywiste testy z FAIL persistence i multiplayer, SP baseline i fizyczna izolacja PASS scoped. [Raport G](GP-000-FinalReport.md), [Progress](GP-000-Progress.md), [handoff](GP-000-ConductorHandoff.md). GP-010: PLANNING_AUTHORIZED, bez implementacji; GP-020 i dalsze: PROPOSED. Nie zlecać osobnych napraw v2; stabilny host/client, real input, osobne zapisy i v2 smoke pozostają obowiązkową bramką GP-010. Zabezpieczenie obecnej gry ma pierwszeństwo przed eksperymentem. Nie obiecywać terminów ani wyników bez danych.

**To pierwsza wersja pełnego planu PWG v3. Wszystko może się zmienić w toku audytów, pomiarów, testów i decyzji użytkownika. Nie zwalnia to agenta z maksymalnego skupienia, staranności, krytycznej analizy zależności i realnej weryfikacji przy planowaniu każdego kolejnego kroku. Plan ma być rozwijany na podstawie dowodów, a nie traktowany jako niezmienna obietnica ani pretekst do wykonywania nieprzemyślanych działań.**
 

## Stan wykonawczy po GP-010 (2026-11-30)
DEC-016 — 2026-11-30: User explicitly accepts GP-010 in its present scoped/partial state (ACCEPTED_WITH_LIMITATIONS), including previously presented T01/05–10 limitations and open BUG-GP010-04/06/09. Do not recast historical FAIL/BLOCKED/NOT_RUN as PASS. All GP-010 execution allocations closed; no E3/B3/G2. FIX-001 locomotion is the only requested immediate implementation work, independent of GP-010, before new GP-020 work. GP-020 remains PROPOSED / NOT_STARTED until separate user instruction.
AST compatibility invariant (conductor clarification of existing DEC-008 and Traversal First; not a new physics/backend decision): reuse the actual AST pawn, Mover, StateManager, input actions and animation/gameplay contracts; Sandbox controller is a local isolated adapter, NOT a replacement AST gameplay implementation. Do not recreate gait, sprint, combat, parkour, vault/climb or animation state machines alongside existing AST. Preserve required lifecycle/ownership/input contracts and adapt only the world/2D boundary. APWGPlayerController in historical PWG v2 inherits APlayerController and includes legacy lane/world/interaction/combat coupling (including historical null-pawn prompt crash); APWGv3SandboxController also inherits APlayerController and intentionally avoids legacy world and Y lanes. Actual v3 pawn BP_SirrohCharacter, Mover, IMC_AST/IMC_Sandbox and animations are used. Missing RefreshASTPossession is a concrete compatibility defect candidate, not confirmed root cause. GP-020 must evaluate AST compatibility in actual vertical slice tests, reuse the existing behavior first, not defer the cost of replacing it until GP-040. Explicitly document contracts still not connected; no claim full traversal/combat works from GP-010.
See GP-010-FinalReport.md, GP-010-ConductorHandoff.md, Docs/Fixes/FIX-001-Locomotion/Execution.md. The prior PLAN-010/GP-020 backend selection remains a future decision, not an accepted implementation.

## FIX-001 follow-up complete
FIX-001 — RESOLVED / VERIFIED_SCOPED, 2026-11-30. User independently tested and confirmed movement problem repaired. Delivery f51cd6da4e946034ecbb30f2afb496294f2f3aac, actual native build source 63ba6bfc352f276eb41d0c89d4750b2797f5045d, DLL SHA256 716b926b135e87be5efe41a45d1e5b94bc5abae95d2069bc0a8bc8006ced9f65, UE5.8.1 CL56057345. Exact one source file PWGv3SandboxGameMode.cpp +84 lines (blob 58992c4756b48012412ab35ee0f161da0f0aa2ef, source SHA256 80ab77b98e0b7767534edbef6be2cd07cb7001584583ee8ae362e12f8f80a0d8), no removed lines, no native asset/shared/v2/config/engine edits. Restored AST StateManager ownership refresh on possession, acknowledgment and relevant unpossess, checked zero-parameter reflection signature, isolated nonlegacy controller scope; diagnostic read-only opt-in flag retained, no F10 mutation or gait/speed forcing. Causal same-pawn A/B archived samples hashes4/4 independently verified, 165 to ~375 cm/s as reported, actual cache/gait/animation consistency. Conductor independently read actual three regression summaries and verified their hashes, candidate manifest and all 50/50 current protected path hashes, 3/3 original production saves, build.log hash and raw UBT success17.11s, private candidate/production-before/runner hash; no UE/build process observed. Actual 17/18 strict final directional checks (SP6/6, host5/6, client6/6); host sprint D correct gait/override585, median573.43 peak582.98, 2 rather than required3 settled samples; retain false strict verdict, no demonstrated sprint defect, no rerun. Original SP sprint input injection failure retained, scan-code retry PASS. SP reset/respawn, jump/land, wall, W/S Y0 and MP reconnect passed scoped; all five final regression native exits0, no held keys/stale ready/test saves/persistence per summaries. No independent full raw rehash or runtime replay, no full traversal/combat/v2 regression, no repeat GP-010. Historical GP-010 E1/E2/B2b evidence stays tied to original DLL 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, not claimed on new candidate. Current local candidate is FIX-001 build. Private evidence Saved/ChatGPT/PWGv3/GP-010/20261130-FIX001-FINAL/GP-010-F and 20261130-FIX001-DIAG/GP-010-F/sp-ephemeral-2; final candidate.json SHA256 594881fd73fca57dcbc96e70b3fd4cfab28df2a911875f8121695baaae6390c5. All slots released. GP-010 ACCEPTED_WITH_LIMITATIONS DEC-016 remains closed; BUG04/06/09 and previous test limitations unchanged. No further FIX-001 phases. GP-020 ready for successor planning only upon separate user instruction; no GP-020 started.

## GP-020 — zasada wykonania od 2026-11-30

Użytkownik zatwierdził rozpoczęcie szczegółowego planowania i delegowania GP-020 przez nowego Dyrygenta. GP-010 pozostaje zamknięty z ograniczeniami, FIX-001 zintegrowany. Obowiązują AGENTS §20 i CONDUCTORS §10: mniej spójnych pakietów, samodzielna implementacja z celowanymi regresjami, MP First (jedna sesja host/client dla kompatybilnych prób, oddzielny standalone tylko z uzasadnienia), krótki niezależny review bez powtarzania pełnej macierzy. Nie osłabiać bramki realnego AST, autorytetu serwera, fizycznych zapytań X/Z i uzasadnionego wyboru backendu. Zachować ograniczenia bezpieczeństwa i jawne decyzje o odstępstwach. GP-030 poza zakresem. Status: GP-020 PLANNING / DELEGATION AUTHORIZED, brak jeszcze wyboru backendu lub wyniku implementacji.

## Aktualizacja zakresu GP-030 / GP-060 — DEC-043 (2026-12-07)

Nowsza decyzja użytkownika względem pierwotnych bramek: GP-030 kończy techniczny renderer chunków, spójność materii, widocznego terenu i kolizji oraz dowody działania podstawowej oprawy w rzeczywistych klatkach. Nie wymaga zatwierdzenia docelowej estetyki sztucznej sceny testowej. Obecną oprawę V zachować jako wymienialny demonstrator, bez dalszego polerowania. Pierwszą reprezentatywną ocenę stylistyki i ewentualny remake wykonać w GP-060 na organicznym, grywalnym krajobrazie z rzeczywistą topologią powierzchni i podziemi. GP-140 nadal odpowiada za rozbudowę i dopracowanie artystyczne. D-02: preferowany profil dalszego rozwoju 128 komórek na bok / 10 cm; zachować działający wariant eksperymentalny 256 / 5 cm, bez niejawnej zmiany legacy czy migracji danych. Szczegóły i dowody: GP-030-Progress.md DEC-043, commit d753f8089d4dfb3917636d9ad58b31501d8baa16. Historyczny stan tej decyzji: GP-030 TECHNICAL_CANDIDATE_READY, przed odbiorem i uruchomieniem GP-040. Zastąpiony aktualnym raportem 2026-12-11: GP-030 zamknięty, GP-040 FINAL w zaakceptowanym zakresie CP890/C22; nie zmienia to ustaleń D-02/oprawy powyżej.


## Doprecyzowanie GP-060 — R60-VISION (2026-12-11)

Na zlecenie użytkownika: pierwszy odbiór stylistyki odłożony z GP-030 następuje w GP-060 na organicznym, grywalnym krajobrazie. Kierunek Rain World × Noita w grim dark: erozyjne formy gleby, proceduralna trawa, korzenie, pnącza i grzyby, warstwowe tła; Gnijące Doliny według ośmiu referencji użytkownika. Rozmiar artystycznego piksela wspólny dla otoczenia i niezależny od profilu fizyki 128/10 lub 256/5. Domyślna implementacja bez gotowych PNG otoczenia: także rośliny i tła wynikają z algorytmów; wygenerowane cache/tekstury GPU są dozwoloną reprezentacją danych. Referencje nie są teksturami runtime.

[Plan GP-060](Docs/Stages/GP-060/GP-060-DetailedPlan.md), [17 zadań wykonawczych](Docs/Stages/GP-060/Tasks.md) i [specyfikacja oprawy](Docs/Stages/GP-060/Visual-Spec.md) precyzują algorytmy, zależności i odbiory. Zachować dwie kontrastowe rodziny, powierzchnię/podziemie, AST, destrukcję i MP. Duże grywalne korzenie są materią; dekoracyjne zwisy nie udają chwytów. Erozyjny wygląd nie wymaga symulacji erozji ani płynów. GP-140 pozostaje rozbudową stylu, GP-070/080/100–130 zachowują zakres. Status PLAN_READY; nie deklaruje implementacji ani PASS. Gnijące Doliny to wskazany kierunek; druga rodzina i dokładna skala wizualna podlegają ocenie na działającym wycinku, bez blokowania przygotowania technicznego.
