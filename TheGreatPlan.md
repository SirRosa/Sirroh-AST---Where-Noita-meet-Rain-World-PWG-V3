# TheGreatPlan.md — PWG v3

Żywy plan projektu Sirroh AST. Źródło nadrzędnych celów i decyzji, a nie deklaracja gotowej implementacji. Każdy etap ma mierzalne kryteria ukończenia i zależności. Nie rozpoczynać kolejnych etapów bez uzgodnienia z użytkownikiem.

Szczegółowy plan wykonawczy, kolejność i bramki etapów: [TheGreaterPlan.md](TheGreaterPlan.md). Tabela PLAN-000…050 poniżej pozostaje mapą historycznych obszarów; bieżące kroki wykonawcze identyfikujemy przez GP-xxx z nowego dokumentu.

## 1. Kierunek i niezmienniki

- PWG v3: gameplay i fizyka wyłącznie 2D w płaszczyźnie X/Z, kamera boczna, oprawa Rain World od pierwszego prototypu, reaktywna materia inspirowana Noitą. Oś Y jest wyłącznie wizualna (tła, paralaksa, dekoracje); bez trzech pasm. Zachować wartościowe mechaniki AST przez adaptery 2D, a nie przez utrzymywanie gameplayu 3D. PWG v2 pozostaje bez zmian.
- Cele kierunkowe zapisane wcześniej w AGENTS.md: destrukcyjny teren, organiczna topologia jaskiń, proceduralna głębia Abyss bez arbitralnej końcowej warstwy. Ich dokładna specyfikacja i architektura pozostają do uzgodnienia; nie uznawać tych założeń za ukończone.
- Zachować spójność wizualną, interakcje, parkour, POI, deterministyczność, streaming i wydajność. Nie naruszać zapisów ani nie zmieniać głównych założeń bez zgody użytkownika.
- Nie kopiować ograniczeń PWG v2 do nowej architektury bez analizy. Korzystać z historycznych rozwiązań i błędów jako materiału referencyjnego.

- Optymalizacja i multiplayer są wymaganiami od pierwszego prototypu. Koszt aktywnej symulacji ma zależeć od obszarów aktywności wszystkich graczy, nie całkowitego rozmiaru świata; synchronizacja zmian terenu i stanu gameplayu jest częścią fundamentu, nie dodatkiem na koniec. Szczegóły: sekcja 9.

- Traversal First: przechodniość oraz kompatybilność z istniejącym AST Parkour/Vault/Climb są warunkami generacji i destrukcji, nie późniejszą dekoracją. Nie tworzyć Actorów per piksel lub krawędź naturalnego terenu. Szczegóły w sekcji 10.

- Sandbox First: PWG v3 rozwijać i uruchamiać niezależnie od produkcyjnego PWG v2, menu, wyboru postaci i zapisów. Chronić działającą grę; integracja produkcyjna tylko po akceptacji użytkownika. Szczegóły: sekcja 11.

- Gameplay Verification First: agent samodzielnie uruchamia grę i sprawdza mechaniki rzeczywistym sterowaniem postacią przed oddaniem zmian użytkownikowi. Liczba uzasadnionych iteracji testowych nie ma narzuconego przez użytkownika limitu; obowiązują faktyczne limity narzędzi i zasobów. Szczegóły: sekcja 12.

- Pełna destrukcja terenu i konstrukcji jest celem; dostęp do narzędzi destrukcji dopiero po uzyskaniu zdolności/narzędzi traversal pozwalających przemierzać zniszczony teren. Cyklicznie regenerujący się świat wyłącznie w regionach bez graczy, z możliwością wyłączenia regeneracji w ważnych lub zajętych strefach zamiast bezterminowego zapisu wszystkich zmian; decyzje i otwarte szczegóły w sekcji 13.

## 2. Stan projektu

**Stan aktualny 2026-12-11:** GP-030 zamknięty (`6aa159b0e6e3a15441d4dc5d75a5357eef518f9e`). GP-040 FINAL w zaakceptowanym zakresie: CP890 source `2509a07fb429ca93aa7acaae3872d4ef54866650`, C22 integration `50515297d0cf6481b1bd2290c8b275a4ac863a05`, C22 PASS. To odbiór integracji i wskazanych dowodów zakresowych, nie pełne PASS wszystkich akcji/klipów/profili ani nowy runtime/CI C22. [Raport zakresu](RAPORT-GP040-DO-GP050.md).

**GP-050:** plan lokalny zaktualizowany po C22, implementacja NOT_STARTED. [Plan i małe zadania](Docs/Stages/GP-040/Astra-Reports/2026-12-07/GP-050-DetailedPlan.md) rozdzielają destrukcję, synchronizację działającej sesji, reconnect, pierwsze dołączenie nowego gracza oraz restart z zachowaniem terenu. Zależności 030/040 wykorzystać ponownie, bez ponownego planowania ich implementacji. Użytkownik zatwierdził D50-AUTH-DEV: kontrolowane sesje deweloperskie z lokalnymi grantami serwera (§7 planu). Produkcyjne Steam/EOS/auth poza odbiorem GP-050; rzeczywisty reconnect i pierwszy join nadal wymagane. Dzisiejsze zlecenie dotyczy wyłącznie planowania.

**Snapshot historyczny inicjalizacji (2026-11-28), nie bieżący status:**

Repozytorium PWG v3 zawierało tylko AGENTS.md (checkpoint 2dbe276e4ec49248ff141eb306297bf070784b73). Nie ma jeszcze potwierdzonego snapshotu kodu PWG v3 ani audytu bieżącego projektu. ReMCP: potwierdzony terminal i odczyt obrazów; lokalna kompilacja Unreal i sterowanie edytorem wymagają jeszcze weryfikacji. Nie potwierdzono braku limitów ReMCP.

## 3. Proponowana kolejność do uzgodnienia

Statusy: PROPOSED, PLANNED (uzgodnione), IN_PROGRESS, BLOCKED, VERIFIED (technicznie), ACCEPTED (zaakceptowane przez użytkownika). VERIFIED nie zastępuje ACCEPTED.

| ID | Etap | Status | Zależność / kryterium przejścia |
|---|---|---|---|
| PLAN-000 | Audyt projektu i checkpoint bazowy | PROPOSED | Zweryfikowane ścieżki, aktualny kod, backup, build bazowy, mapa systemów, aktualne rendery, baseline CPU/GPU/RAM/sieci oraz audyt istniejącej replikacji AST |
| PLAN-005 | Izolowany PWG v3 Sandbox i szybki harness testowy | PROPOSED | PLAN-000; osobna mapa/tryb, opt-in, bez menu i produkcyjnych zapisów, test PIE oraz host/klient, powtarzalny test regresji PWG v2, harness rzeczywistego wejścia gracza i zbierania dowodów |
| PLAN-010 | Kontrakty architektury PWG v3 | PROPOSED | PLAN-000/005; decyzje o danych terenu, topologii, wspólnym polu biomów X/Z, renderowaniu, kolizjach, zapisie, streamingu, autorytecie serwera, protokole synchronizacji, kontrakcie traversal i integracji |
| PLAN-020 | Mały pionowy prototyp generacji organicznych jaskiń i destrukcji | PROPOSED | PLAN-010; testowalny prototyp, kilka seedów, co najmniej dwie rodziny biomów z wariantami podziemnymi, przechodniość, zgodność obrazu i kolizji, host i co najmniej jeden klient, synchronizacja destrukcji i dołączenie w trakcie, pomiary kosztu, prototyp zapytań traversal bez Actorów per krawędź i test realnych akcji AST |
| PLAN-030 | Głębia Abyss i streaming | PROPOSED | Weryfikacja poprzednich fundamentów; deterministyczne granice chunków, trwałość zmian w obrębie epoki i prototyp regeneracji, niezależna eksploracja klientów i ograniczona pamięć/kolejki |
| PLAN-040 | Integracja z gameplayem i systemami AST | PROPOSED | Uzgodnione kontrakty; testy parkouru, interakcji, POI i zapisów również na klientach multiplayer |
| PLAN-050 | Iteracje wizualne, optymalizacja i regresje | PROPOSED | Render A/B, pomiary na tym samym sprzęcie i scenariuszu, odbiór użytkownika |

Kolejność i podział są propozycją organizacyjną, nie zatwierdzonym harmonogramem. Testy, wydajność, replikację multiplayer i styl wizualny należy kontrolować od pierwszego prototypu, nie dopiero w ostatnim etapie. Nie ustalono docelowych budżetów wydajności ani szczegółowych algorytmów.

## 4. Definicja ukończenia

Dla każdego etapu przed implementacją dopisz: cel, zakres, wykluczenia, kryteria funkcjonalne i wizualne, scenariusze testowe, sposób pomiaru wydajności, zależności, wymagania kompatybilności i plan cofnięcia. Po wykonaniu dopisz dowody (SHA, wyniki testów, rendery, logi), ryzyka oraz rzeczywisty status. W razie blokady zapisz przyczynę i następny krok. Nie uznawaj samych deklaracji za dowód.

## 5. Rejestr decyzji

| ID | Data | Decyzja | Status |
|---|---|---|---|
| DEC-001 | 2026-11-28 | Osobne repozytorium PWG v3, ReMCP jako podstawowy dostęp lokalny, MCPENROUZ jako fallback. | Uzgodnione przez użytkownika |
| DEC-002 | 2026-11-28 | Prowadzenie trwałej dokumentacji planu i błędów na GitHubie; aktualizacja wiedzy między iteracjami. | Zaproponowane przez użytkownika, wdrożone organizacyjnie |
| DEC-003 | 2026-11-28 | Biomy powierzchniowe mają odzwierciedlenie pod ziemią; globalna współrzędna X określa rodzinę biomu, głębokość określa odmianę. | Kierunek uzgodniony; szczegóły techniczne proponowane w sekcji 8 |

| DEC-004 | 2026-11-28 | Optymalizacja i multiplayer muszą być uwzględnione od początku projektowania ogromnego proceduralnego świata. | Wymaganie użytkownika; szczegółowe rozwiązania i budżety do zatwierdzenia po audycie |

| DEC-005 | 2026-11-28 | Przechodniość generowanych regionów, parkour, vault i climb oraz skalowalna reprezentacja krawędzi muszą być uwzględnione od początku. | Wymaganie użytkownika; architektura zapytań i kryteria techniczne proponowane w sekcji 10 |

| DEC-006 | 2026-11-28 | PWG v3 rozwijać jako niezależny eksperyment obok PWG v2; szybkie testy bez przechodzenia menu, bez narażania działającej gry. | Wymaganie użytkownika; proponowana realizacja w sekcji 11 |

| DEC-007 | 2026-11-28 | Agent ma zgodę na dowolną uzasadnioną liczbę testów przez ReMCP; przy mechanikach musi uruchamiać grę i rzeczywiście sterować postacią jak gracz. | Wymaganie użytkownika; procedura w sekcji 12; brak gwarancji nielimitowanego dostępu ReMCP |

| DEC-008 | 2026-11-28 | Gameplay i fizyka PWG v3 wyłącznie X/Z; usunięcie trzech pasm i gameplayu w Y, Y wyłącznie wizualne. | Uzgodnione przez użytkownika; zastępuje DEC-OPEN-001 |
| DEC-009 | 2026-11-28 | Pełna destrukcja otoczenia, także konstrukcji; narzędzia destrukcji dopiero po zdobyciu odpowiednich zdolności/narzędzi traversal. | Uzgodniony kierunek; szczegóły progresji i przypadków wyjątkowych do planowania |
| DEC-010 | 2026-11-28 | Cykliczna regeneracja świata zamiast bezterminowego przechowywania wszystkich zniszczonych pikseli; lore świata leczącego rany. | Kierunek uzgodniony przez użytkownika; DEC-012 precyzuje ochronę regionów; interwał i szczegóły pozostają otwarte |
| DEC-011 | 2026-11-28 | Kompromis rozdzielczości i wydajności powierzyć agentowi na podstawie pomiarów; stylistyka Rain World od początku. | Uzgodnione przez użytkownika |

| DEC-012 | 2026-11-28 | Regeneracja tylko regionów bez graczy; przewidzieć strefy wyłączone z regeneracji (np. zajęte przez graczy, ważne lokacje). | Uzgodnione; szczegółowe zasady stref do opracowania później |

| DEC-013 | 2026-11-28 | Praca i Sandbox wyłącznie w oryginalnym projekcie synchronizowanym z Google Drive; pełny backup użytkownika tylko do awaryjnego odzyskania. | Uzgodnione przez użytkownika |
| DEC-014 | 2026-11-29 | GP-000 zaakceptowany z ograniczeniami; nowe systemy v3 zamiast osobnych napraw v2; GP-010 planowanie odblokowane. | Uzgodnione przez użytkownika |
| DEC-015 | 2026-11-29 | Celowana izolacja legacy UI w GP-010; obecne UI placeholder, przyszła kompleksowa przebudowa poza GP-010. | Uzgodnione przez użytkownika |

**DEC-013 — 2026-11-28 (decyzja użytkownika):** Jedynym roboczym projektem jest `D:\0 Sirro\Unreal Projects\AST_V1_18`, synchronizowany z Google Drive. Pełny backup użytkownik już wykonał w `D:\AST_V1_18 - BACKUP`; służy wyłącznie do awaryjnego odzyskania. Nie twórz drugiej pełnej kopii, nie pracuj na backupie, nie uruchamiaj go, nie synchronizuj z nim zmian i nie wykonuj próbnego restore całego projektu. Nie modyfikuj go ani nie przywracaj plików bez odrębnej decyzji użytkownika. Snapshot własnego kodu na GitHubie, celowane backupy plików przed przyszłymi zmianami i odizolowane testowe sloty/kopie samych zapisów pozostają obowiązkowe. Sandbox to izolacja logiczna w oryginalnym projekcie, nie klon projektu. Jeśli nie można bezpiecznie izolować zmian lub zapisów, zgłoś BLOCKED i uzgodnij rozwiązanie; nie twórz samowolnie kopii projektu.

## 6. Handoff

- Ostatni bazowy checkpoint: 2dbe276e4ec49248ff141eb306297bf070784b73 (AGENTS.md, przed utworzeniem dokumentów wiedzy).
- Aktywny etap: brak rozpoczętej implementacji w repo PWG v3.
- Blokery/niepewności: aktualny stan lokalnego projektu, baseline kompilacji i testów, zatwierdzenie szczegółowej architektury oraz kryteriów.
- Następny krok: po poleceniu użytkownika rozpocząć GP-000 z TheGreaterPlan.md (odpowiednik PLAN-000).
- Rejestr błędów i rozwiązań: [Bugs&Solutions.md](Bugs%26Solutions.md).


## 7. Koncepcja fundamentów PWG v3 — szkic do dyskusji (2026-11-28)

### 7.1. Wymagania wynikające z dotychczasowych ustaleń

- Świat ma łączyć pełną destrukcję terenu i emergentną interaktywność inspirowaną Noitą z oprawą, skalą i kompozycją przestrzeni inspirowaną Rain World. Nie chodzi jedynie o filtr pixel-art na istniejących tunelach.
- Jedna płaszczyzna X/Z dla ruchu, fizyki, destrukcji i interakcji; brak pasm Y. Zachować boczną ortograficzną kamerę oraz użyteczne animacje i mechaniki AST przez zgodne adaptery 2D. Modele 3D mogą pozostać reprezentacją wizualną, nie źródłem dodatkowej głębokości gameplayu.
- Zamiast czterech sztywnych poziomych warstw: świat rozwijający się w poziomie i w dół; Abyss1…N generowane podczas gry, coraz bardziej monumentalne, z coraz trudniejszym do znalezienia zejściem. Brak projektowej ostatniej warstwy nie oznacza nieskończonej pamięci ani precyzji współrzędnych.
- Najpierw topologia jaskiń, następnie woda. Woda nie powinna determinować układu jaskiń.
- Proceduralne tła muszą działać globalnie w rzeczywistych chunkach, nie wyłącznie w scenie demonstracyjnej. Zmiany wizualne wymagają kilku rzeczywistych renderów/screenshotów do oceny przez użytkownika.
- Zachować kompatybilność istniejących systemów i zapisów bez obietnicy automatycznej migracji starej geometrii do nowej. Testować na kopiach, nie nadpisywać światów PWG v2. Strategia migracji wymaga osobnego uzgodnienia.

### 7.2. Najważniejsza propozycja architektoniczna: teren jako dane, nie mesh

PROPOSED. Jeden autorytatywny stan materiałów i zajętości przestrzeni, dzielony na adresowalne w X/Z chunki. Początkowa topologia tworzy stan bazowy; destrukcja i reakcje aktualizują ten stan. Rendering, kolizje, interakcje i zapis korzystają z jego wersjonowanych reprezentacji pochodnych. Nie utrzymywać niezależnych masek wizualnej destrukcji i fizycznych blokad bez kontraktu synchronizacji.

DEC-008: jedna autorytatywna siatka X/Z, żadnych dyskretnych warstw Y ani voxelowej fizyki 3D. Wybór rozdzielczości, konturów i backendu kolizji pozostaje techniczny; sprawdzić w izolowanym prototypie. Ewentualna przejściowa reprezentacja w UE z technicznie ekstrudowanym koliderem, jeśli konieczna dla AST, nie może tworzyć mechaniki 3D ani zastępować docelowej fizyki 2D; wymaga jawnego uzgodnienia i testu.

Rozdzielić rozdzielczość symulacji, renderingu i geometrii kolizyjnej. Nie ustalać docelowego rozmiaru komórki/chunka ani budżetu bez pomiarów. Pierwsze porównanie może użyć kilku rozmiarów komórek/chunków na identycznej scenie.

### 7.3. Proponowane moduły

| Moduł logiczny | Odpowiedzialność |
|---|---|
| World Addressing / Streaming | Seed, współrzędne chunków X/Z, stany życia, granice i priorytety; pamięć ograniczona do aktywnych i buforowanych regionów |
| World Topology / Abyss | Deterministyczny graf połączonych komór i przejść, biomy, rezerwacje POI, makroskala oraz zejścia; generowanie niezależne od kolejności streamingu |
| Biome Field / Profiles | Wspólna deterministyczna mapa rodzin biomów w X dla powierzchni i podziemi; warianty głębokości, strefy przejściowe, profile geologii, oprawy i środowiska |
| Material Field | Typ materiału, zajętość, wymagane właściwości i wersja danych; źródło prawdy dla terenu |
| Terrain Mutation | Kopanie, erozja, zniszczenia; modyfikacja regionów także przez granice chunków; dirty regions i wersjonowane aktualizacje |
| Collision Bridge | Wyprowadzenie lokalnych konturów i kolizji 2D zgodnych z AST przez adapter; pomiar opóźnienia cookingu, zabezpieczenie przed publikacją nieaktualnych wyników |
| Network Authority / Chunk Replication | Autorytet serwera, zainteresowanie per klient, zgodność generatora, wersje chunków, snapshoty, delty, resynchronizacja i limity transmisji |
| Performance / Scheduler | Budżety CPU/GPU/pamięci/sieci, ograniczone kolejki, priorytety, anulowanie, telemetryka i testy regresji |
| Material Simulation | Stopniowe dodawanie piasku, wody, ognia i innych reakcji; aktywne obszary, jawne reguły uśpienia, bilans masy tam, gdzie obowiązuje |
| Visual World | Niezależne proceduralne plany tła, palety biomów, warstwowanie, pikselizacja, erozja, światło i atmosfera; stan fizyczny definiuje widoczny teren rozgrywki |
| Persistence / Compatibility | Seed + wersja generatora + zmiany chunków + niezbędny stan symulacji; zmiany w obrębie epoki regeneracji, osobny zapis progresji, rozłączność zapisów v2/v3 do czasu uzgodnienia migracji |
| Traversal Query / Reachability | Lokalne zapytania do konturów i kolizji, uchwyty z rewizją, testy osiągalności ruchu AST, aktualizacja po destrukcji; bez aktora per krawędź naturalnego terenu |
| AST / POI Adapter | Kontrakty ruchu, parkouru, interakcji, aktorów, obiektów POI i nawigacji; brak powiązania topologii z dawnym LayerFloor/LayerCeiling bez uzasadnienia |

### 7.4. Topologia jaskiń i głębia

PROPOSED: hierarchiczny generator makroregionów z grafem połączeń, następnie rzeźbienie nieregularnej geometrii w polu materiałów (np. kombinacja obwiedni komór, pola odległości i wieloskalowego szumu). Sam noise lub cellular automata bez nadrzędnej topologii nie gwarantuje przechodniości. Nie narzucać każdej komorze jednej podłogi i jednego sufitu dla X. Dopuszczać komory piętrowe, pionowe studnie, półki, filary, nawisy, pętle, ślepe odnogi i otwarte monumentalne przestrzenie.

Abyss ma rosnącą skalę i trudność odnalezienia zejścia, ale makrograf musi oferować osiągalną drogę przy mechanikach gracza; nie wymagać destrukcji do podstawowej przechodniości, chyba że jest to celowo uzgodniona mechanika. Parametry głębokości powinny mieć kontrolowane krzywe i ograniczenia lokalne, by uniknąć wybuchowego kosztu wielkich komór. Regiony generować na żądanie, używając stabilnych kluczy seeda i współrzędnych. Nowy system POI v3, budowany od podstaw zamiast adaptacji starego POI Kit, rezerwuje obszar i złącza w grafie, nie jest losową nakładką na skałę.

### 7.5. Pierwszy test fundamentów

Po audycie PLAN-000 oraz akceptacji wariantu architektury:
1. Mały izolowany prototyp C++ obok PWG v2; nie przełączać produkcyjnego generatora.
2. Generowanie co najmniej kilku sąsiadujących chunków X/Z i komór połączonych poziomo/pionowo, z identycznym wynikiem dla tego samego seeda przy różnej kolejności generacji.
3. Jeden rzeczywisty typ destrukcji, z kontrolą widocznego otworu i fizycznego przejścia, także na granicy chunków; odłączone fragmenty nie są jeszcze pełną symulacją Noity i wymagają osobnego etapu.
4. Odładowanie i ponowne wczytanie, zapis i restart testowego świata; weryfikacja zachowania zmian w tej samej epoce i kontrolowanej regeneracji po zmianie epoki.
5. Pomiar kosztu generacji, RAM/VRAM, czasu klatki (mediana i wysokie percentyle), aktualizacji kolizji oraz opóźnienia między zmianą pola i publikacją reprezentacji. Weryfikacja ruchu gracza, kapsuły, trace i aktorów fizycznych w dostępnym zakresie.
6. Rzeczywiste rendery kilku seedów, widok całej komory i zbliżenie destrukcji. Dopiero po potwierdzeniu podstaw rozwijać symulację materiałów, w tym wodę, oraz pełną oprawę.

Nie tworzyć jeszcze jednego wielkiego zadania implementacyjnego. Każdy etap musi dostarczać działający, mierzalny checkpoint i możliwość cofnięcia. Brak benchmarku bazowego: progi liczbowe do ustalenia po audycie.

### 7.6. Decyzje otwarte przed implementacją

- DEC-OPEN-001: zamknięta przez DEC-008 — gameplay 2D X/Z, bez pasm Y.
- DEC-OPEN-002: zakres kierunkowo uzgodniony przez DEC-009 (pełna destrukcja otoczenia); dokładne reguły POI, progresji i ratunku pozostają otwarte.
- DEC-OPEN-003: Oczekiwana granularność destrukcji oraz docelowy budżet wydajności i skala widoku; ustalić na bazie pomiarów i testów użytkownika.
- DEC-OPEN-004: Symulacja materiałów poza aktywnym obszarem, w tym zachowanie płynów po odładowaniu, odłączone bryły i wybór backendu fizyki 2D; strategia wymaga osobnych prób.
- DEC-OPEN-005: Migracja zapisów v2 i sposób integracji POI w v3; bez automatycznych zmian istniejących światów.

### 7.7. Referencje techniczne

- Nolla Games, Noita: https://www.noitagame.com/press/index.html
- GDC, Exploring the Tech and Design of Noita: https://www.gdcvault.com/play/1025695/Exploring-the-Tech-and-Design
- Epic Games, UE 5.8 UDynamicMeshComponent (kandydat do prototypowania, nie zatwierdzony wybór): https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/GeometryFramework/UDynamicMeshComponent?application_version=5.8
- Rain World modding, Official Level Editor (referencja rozdzielenia geometrii, kafli, efektów, światła i props): https://github.com/Rain-World-Modding/Rain-World-Modding.github.io/blob/main/pages/region-development/level-editor/Official-Level-Editor.md

Status: szkic do dyskusji, bez implementacji i bez zatwierdzonej architektury.


## 8. Biomy — wspólna mapa powierzchni i podziemi (2026-11-28)

### 8.1. Uzgodniony kierunek

Zgodnie z propozycją użytkownika biom powierzchniowy powinien mieć odzwierciedlenie w podziemiach. Współrzędna pozioma X określa rodzinę biomu, głębokość Z jego odmianę. Nie generować odrębnej, losowej mapy biomów podziemnych. System ma być niedrogi i wspólny dla generatora, materiałów, dekoracji i oprawy wizualnej.

### 8.2. Proponowany kontrakt techniczny

- `ResolveBiomeFamily(WorldSeed, GlobalX)`: deterministyczny podział osi X na makroregiony o parametryzowanej szerokości. Nie wybierać nowego biomu niezależnie dla każdego chunka. Działa również dla ujemnych współrzędnych i bez załadowanej powierzchni.
- `ResolveBiomeProfile(Family, Depth)`: wariant rodziny zależny od głębokości, mierzonej względem bazowej (niezmodyfikowanej destrukcją) powierzchni świata. Profile danych określają materiały, gęstość i kształty formacji, paletę, tła, wilgotność, roślinność, potencjalne płyny i dekoracje. Parametry interpolowane mogą ewoluować stopniowo; nie wymagać osobnego ręcznie wykonanego profilu dla każdego Abyss N.
- `SampleBiome(GlobalX, GlobalZ)`: zwraca rodzinę, profil głębokości oraz ewentualne wagi przejścia między sąsiednimi rodzinami. Na granicach proponuje się stopniowe przejścia palet, geologii i dekoracji zamiast nagłej zmiany na pionowej linii. Nie wymuszać deformowania topologii ani zmiany kolizji wyłącznie w celu ukrycia granicy wizualnej.
- Wyniki bazowe wyznaczane z seeda i globalnych współrzędnych; obliczać/cachować na poziomie kolumn lub makroregionów, nie przeliczać biomu dla każdego piksela co klatkę. Niewielki spodziewany koszt klasyfikacji biomu nie oznacza zerowego kosztu jego geometrii, dekoracji i symulacji. Wymaga pomiaru.
- Biomy mogą wpływać na geologię i charakter jaskiń, ale nadrzędny graf przejść pozostaje wspólny i zapewnia połączenia między regionami. Lokalne anomalie, POI, złoża i podbiomy są opcjonalnym rozszerzeniem, nie podstawą rozmieszczenia rodzin biomów.
- Destrukcja zmienia faktyczny stan materiałów, nie identyfikator biomu. Po ponownym wczytaniu regionu ten sam seed i współrzędne zwracają ten sam profil, a zmiany terenu zachowują się zgodnie z epoką regeneracji (sekcja 13).
- Przed wyborem implementacji sprawdzić istniejącą definicję biomów i ich ustawienia w AST. Nie tworzyć równoległych, sprzecznych konfiguracji bez uzasadnienia.

### 8.3. Przykładowe rodziny (propozycje ilustracyjne, nie lista zatwierdzona)

| Powierzchnia | Płytkie podziemia | Abyss | Głęboki Abyss |
|---|---|---|---|
| Las | Korzenie, wilgotna ziemia | Grzybnie i groty organiczne | Monumentalne struktury organiczne |
| Pustynia | Piaskowiec, suche szczeliny | Suche groty mineralne | Kryształowe pustkowia |
| Tundra | Zamarznięta gleba i skały | Lodowe jaskinie | Monumentalne lodowe komory |
| Bagna | Wilgotne lub zalane groty | Mokradła podziemne | Ciemne zbiorniki |
| Góry | Szczeliny skalne | Jaskinie mineralne | Wielkie formacje geologiczne |

### 8.4. Kryteria prototypu

1. Co najmniej dwie testowe rodziny z odmiennymi profilami powierzchniowymi i podziemnymi; konkretne rodziny ustalić po audycie istniejących danych.
2. Przy tej samej współrzędnej X rodzina pozostaje zgodna na powierzchni i dowolnej testowanej głębokości; odmiana zmienia się z głębokością.
3. Wynik nie zależy od kolejności streamingu, granic chunków, znaku współrzędnej X, obecności powierzchni w pamięci ani destrukcji terenu; identyczny seed i pozycja dają identyczną klasyfikację po restarcie.
4. Przejścia przez granicę rodzin są spójne wizualnie i nie przerywają przechodniości jaskiń ani synchronizacji materiałów i kolizji.
5. Udokumentować koszt klasyfikacji i generacji, render powierzchni oraz odpowiadających jej podziemi dla każdej rodziny. Nie uznawać samej zmiany palety za ukończone zróżnicowanie biomów.

Otwarte: konkretna lista biomów, szerokość makroregionów, szerokość stref przejściowych, wpływ na topologię, reguły lokalnych wyjątków i granice zmian profilu z głębokością. Warianty głębokości i miękkie przejścia są propozycją techniczną; nie zaimplementowano jeszcze systemu.


## 9. Performance & Multiplayer First — wymaganie przekrojowe (2026-11-28)

### 9.1. Optymalizacja i skalowalność

- Świat w globalnych adresach całkowitoliczbowych chunków X/Z (preferowane int64, z kontrolą przepełnienia); lokalna geometria i fizyka w ograniczonych współrzędnych. Sprawdzić LWC/origin rebasing i ich zgodność z siecią AST; nie zakładać matematycznej nieskończoności.
- Oddzielić makrograf/topologię i profile biomów, dane materiałów, zasoby renderingu, fizykę, symulację, zapis i replikację. Nie używać Actorów, komponentów ani ticków per piksel. Zwarte tablice, kafle jednorodne/puste, kompresja i pule zasobów według pomiarów.
- Stany chunków: Unloaded (seed + zmiany bieżącej epoki na dysku, bez pełnych danych RAM), Prefetch (przygotowanie), Loaded (dane i zasoby wg potrzeb), Active (symulacja/interakcje). Rendering, fizyka, symulacja, AOI sieci i zapis mają niezależne kryteria aktywności; kamera nie może wyłączać gameplayu.
- Serwer uwzględnia sumę obszarów zainteresowania wszystkich graczy wraz z marginesami dla płynów, pocisków i odłamków. Klient utrzymuje lokalny widok i potrzebne dane. Rozłączenie graczy przestrzennie zwiększa koszt; nakładające się regiony nie są obliczane podwójnie. Histereza, prefetch zgodny z ruchem, priorytety i kontrolowane przeciążenie; nie wyrzucać aktywnej fizyki w celu osiągnięcia budżetu.
- Budżetowany scheduler: ograniczone kolejki generacji, cookingu, uploadu GPU, zapisu i sieci; priorytety gameplayu; limit pracy game thread per klatkę; anulowanie zbędnych zadań, ignorowanie wyników z nieaktualną rewizją. Wątki robocze operują na bezpiecznych snapshotach danych, publikacja UObject/komponentów tylko zgodnie z kontraktem silnika. Nie blokować game thread oczekiwaniem na streaming.
- Dirty tiles/regiony, grupowanie zmian, lokalna przebudowa konturów i kolizji wraz z wymaganymi granicami sąsiednich chunków. Chronić gracza przed przejściową niespójnością kolizji. Nie przebudowywać świata po każdej zmianie piksela.
- Materia i płyny: aktywne komórki, sleep/wake, ograniczony krok symulacji i budżety. Przy przepływie przez granicę aktywnego obszaru zachować uzgodniony bilans i stan (aktywować sąsiada lub zapisać stan graniczny); nie usuwać materii w wyniku odładowania. Zasady dalekiej symulacji są otwarte.
- Wizualia: lokalne generowanie detali, instancing/batching, culling, buforowanie, LOD tła niezależny od kolizji. Dedykowany serwer bez zbędnych zasobów wizualnych. Nie obniżać jakości fizyki istotnej dla gameplayu jako ukrytego LOD.
- Zapis: seed, identyfikator/wersja generatora i konfiguracji, epoka regeneracji, zmiany chunków i stan dynamiczny potrzebne w bieżącej epoce; progresja gracza oddzielnie. Grupowanie i zapis asynchroniczny z bezpiecznym checkpointem; nie trzymać wszystkich odwiedzonych regionów w RAM. Kompaktować delty do snapshotów, odrzucać wygasłe dane zgodnie z polityką regeneracji (sekcja 13); testować długie sesje i przerwanie zapisu.

### 9.2. Multiplayer — proponowany kontrakt

- Server-authoritative od pierwszego prototypu, także w trybie single-player przez ten sam interfejs mutacji. Klient wysyła intencję działania (np. kopanie), serwer weryfikuje zasięg, uprawnienie, narzędzie, limity i stan świata; zatwierdza zmianę wraz z rewizją. Nie ufać zmianom komórek przesłanym przez klienta. Klient może przewidywać kosmetyczny efekt, autorytatywna fizyka i wynik po stronie serwera.
- Dane bazowe: seed + wersja algorytmu + hash konfiguracji i stabilne globalne klucze; klient może odtworzyć bazę lokalnie tylko po udowodnieniu zgodności hashy na wspieranych platformach i przy różnej kolejności generacji. Unikać wspólnego mutowalnego RNG, zależności od wątków i niejawnej niedeterministyczności float. Niezgodność: kompatybilny snapshot z serwera albo jawny błąd wersji. Seed sam nie gwarantuje synchronizacji.
- Zmiany: per chunk ID i monotonnie rosnąca rewizja, snapshot stanu oraz uporządkowane wersjonowane delty (regiony/komórki, materia, stan istotny dla gameplayu). Operacja wielochunkowa ma wspólny identyfikator i zasady publikacji/uzgadniania. Deduplikacja, wykrycie braków i powtórzeń, bezpieczna resynchronizacja i limity rozmiaru wiadomości. Nie wysyłać pełnego mesha lub całej mapy po każdym zniszczeniu. Snapshoty porcjowane, ograniczona kolejka i kompresja po pomiarach.
- Interest management/AOI per połączenie: klient otrzymuje dane istotnych chunków, nie wszystkich chunków serwera. Wejście do AOI pobiera bazę i aktualny stan, potem zmiany od właściwej rewizji. Late join, reconnect, wyjście i powrót do chunka muszą działać bez pełnej historii świata. Nie wysyłać starych zadań po utracie zainteresowania. Istotne fizycznie obiekty na granicy obszaru mają osobne reguły relevancy.
- Trwałe zmiany muszą być dostarczone lub odzyskane poprzez snapshot/resync; kosmetyczne zdarzenia można wysyłać nietrwale. Nie zamieniać całego ruchu w reliable RPC per piksel; kontrolować przepustowość, opóźnienie i backpressure. Priorytet stanu gameplayu nad dekoracjami.
- Piasek/woda/ogień i bryły 2D: nie zakładać deterministyczności rozproszonej symulacji. Serwer utrzymuje istotny stan, klienci otrzymują zagregowane/delta snapshoty aktywnych obszarów lub stan autorytatywnych obiektów; interpolacja i kosmetyczna symulacja lokalna wg potrzeb. Skala i częstotliwość aktualizacji do eksperymentów. Nie replikować każdej cząstki jako Actora.
- Istniejące mechanizmy UE dla replikowanych aktorów, relevancy, priorytetu i dormancy wykorzystać zgodnie z aktualną architekturą AST; Iris lub Replication Graph rozważyć po audycie i pomiarach, nie narzucać migracji. Duże bufory terenu potrzebują osobnego kontraktu danych niezależnie od wyboru mechanizmu replikacji aktorów.
- Listen server i dedicated server: sprawdzić oba warianty, jeżeli wspierane przez projekt; docelowa liczba graczy, platformy, model hostingu i dopuszczalne opóźnienie pozostają do ustalenia.

### 9.3. Testy obowiązkowe od PLAN-020

| Obszar | Kryterium weryfikacji |
|---|---|
| Determinizm | Identyczna baza i klasyfikacja biomu dla seeda, współrzędnych i wersji, niezależnie od kolejności streamingu i wątków; porównanie hashy |
| Replikacja | Host/serwer i minimum jeden klient: kopanie i równoczesne zmiany z obu stron, granice chunków, identyczny autorytatywny stan po synchronizacji i zgodność kolizji |
| Late join i reconnect | Dołączenie po destrukcji, odłączenie, ponowne wejście, powrót do odładowanego regionu i restart serwera: bez nieplanowanej utraty zmian w obrębie tej samej epoki; test poprawnego resetu po regeneracji |
| Nieidealna sieć | Symulowane opóźnienie, jitter, utrata pakietów, resync, limity kolejek; brak trwałego desyncu i duplikacji zmian |
| Rozdzielenie graczy | Minimum dwie niezależne strefy streamingu (oraz ich nakładanie); brak znikania świata drugiemu graczowi; zmierzyć wzrost kosztu |
| Stabilność i wydajność | Długie przemieszczanie się X/Z, masowa destrukcja, aktywacja granic; ograniczone RAM, VRAM, kolejki i rozmiar danych w RAM; zapis zmian ma podlegać kompaktowaniu i wygaszaniu według epok; osobno mierzyć progresję |
| Profilowanie | CPU game/render/worker/server tick, GPU, frame time p50/p95/p99, hitch, czas generacji i kolizji, czas synchronizacji, bajty/s per klient, rozmiar snapshotów/delt, liczba aktywnych chunków i actorów, czas i rozmiar zapisów |

PLAN-000: zebrać baseline na rzeczywistym sprzęcie i audyt obecnego net drivera, modelu sesji, movementu, POI, fizyki, zapisu oraz replikacji AST. Przed każdym etapem ustalić budżety liczbowe i warunki testu (seed, mapa, gracze, hardware, konfiguracja builda); nie deklarować FPS na podstawie spekulacji. Proponowane cele robocze do uzgodnienia: 60 FPS jako minimalny profil klienta (16,67 ms na klatkę), 30/60 Hz jako warianty testowe serwera, najpierw 2 graczy, później 4 i więcej wg celu produktu. Nie są to zatwierdzone limity ani uzyskane wyniki. Profilować w Unreal Insights/Networking Insights lub równoważnych narzędziach; build Development/Shipping adekwatnie do testu, nie utożsamiać PIE z docelową wydajnością. Rozszerzać testy regresji w miarę dodawania materiałów.

### 9.4. Źródła i decyzje otwarte

Epic: https://dev.epicgames.com/documentation/en-us/unreal-engine/networking-overview-for-unreal-engine ; https://dev.epicgames.com/documentation/unreal-engine/performance-and-bandwidth-tips-for-unreal-engine ; https://dev.epicgames.com/documentation/unreal-engine/introduction-to-iris-in-unreal-engine . Mechanizmy UE są punktem odniesienia, nie dowodem integracji z projektem.

Otwarte: docelowy limit graczy, listen/dedicated, hardware, FPS/tick, dopuszczalny ruch sieciowy, wielkość chunków, rozdzielczość symulacji, budżety i strategia snapshotów, model synchronizacji dynamicznych płynów i brył, zachowanie świata bez graczy. Wymóg performance/networking jest uzgodniony, szczegóły pozostają propozycją przed audytem. Bez implementacji.


## 10. Traversal First — skalowalny parkour i przechodniość (2026-11-28)

### 10.1. Audyt wstępny lokalnego AST (ReMCP, odczyt bez zmian)

Źródła: lokalny AST_V1_18, Source/Sirroh_Reimagineg_v3/Private/POI/POIKitBlock.cpp, Public/PWG/PWGTraversalProvider.h, Source/Docs/POI_V21_TRAVERSAL.md, zapisane eksporty Saved/POICheckpoints/Parkour-controller-v05/ParkourActor.json (09.11.2026) i Saved/POICheckpoints/Parkour-v22-graph.json (16.11.2026). Odczytane bieżące pliki .uasset miały daty modyfikacji starsze od eksportów, lecz nie porównano ich hashy ani nie wyeksportowano świeżych grafów. Nie wykonano testów runtime ani profilowania.

- Plugin AST_ParkourSystem zawiera ParkourActor, BPI_ParkourActor, BPC_ParkourSystem, BeamActor, NarrowPassageActor, odpowiednie struktury i animacje. ParkourActor (eksport 57 węzłów) zawiera spline, Construction Script z pętlą tworzącą Spline Mesh Component, CheckLedgeDirection (najbliższa pozycja i rotacja spline, iloczyn skalarny), Get LedgeInfo (LedgeType, ClimbStyle), Get Spline. Event Tick nie miał wychodzących połączeń w odczytanym eksporcie; nie twierdzić, że każdy aktor ma koszt aktywnego ticka.
- APOIKitBlock ma cztery sloty child actor AST; RefreshBlock włącza AST, opcjonalny ASTOpposite i ASTFront, a ASTBack wyłącza. Gdy AST jest aktywny, oznacza to 2–3 ParkourActor na blok, plus opcjonalny adapter GASP. Każdy aktywny AST adapter dostaje spline z dwoma punktami i osobny query-only UBoxComponent POIGripQuery, typ obiektu ECC_GameTraceChannel4. Kod jawnie wymaga trafienia w aktora implementującego BPI_ParkourActor; POIShaftTests.cpp sprawdza właściciela trafienia. Nie oznacza to, że każda krawędź w całej grze jest osobnym aktorem.
- Eksport BPC_ParkourSystem: 2551 węzłów, 2955 połączeń, 92 ścieżki wykonania. Find Parkour Location używa CapsuleTraceMultiForObjects, iteruje trafienia, CheckLedgeDirection, tablice punktów/kierunków/aktorów, wybiera najbliższy punkt i tworzy S_LedgeInfo; dodatkowo Check Ground Jump Surface Exist i Check Block Path. Hop Check wykorzystuje m.in. CreateGridMeshWelded, iterację wierzchołków i SphereTraceSingleForObjects — potencjalny hotspot do profilowania, nie potwierdzony koszt. Podobne zależności występują w Drop, Back Hop, Vertical Run i AirPredictPath. Check Parkour używa Get Spline i najbliższej pozycji/rotacji. SetWarpTargets używa światowych pozycji/rotacji i danych animacji. Nie wystarczy zamienić tylko jednej funkcji Find Parkour Location.
- Istnieją PerformTraversalAction_Server oraz sieciowe funkcje ClimbDirection, ReachDegree, ReachLedge, IK, ClimbPointTransform, ClimbStartPointTransform itd.; ich rzeczywiste zachowanie, payloady i autorytet wymagają audytu. Nie deklarować poprawnej replikacji na podstawie nazw.
- IPWGTraversalProvider już istnieje, lecz jego odczytany kontrakt GetPWGLedgeTransforms(FrontLedge, BackLedge) jest zbyt wąski dla dowolnego konturu. Nie mylić go z kompletnym adapterem AST.
- Historyczny POIPushTraversal używa czterech istniejących ParkourActor dla przewracanych obiektów; dokumentacja wskazuje zatrzymywanie fizyki celu na czas traversal i światowe warp targets, nie pełne śledzenie ruchomego podłoża. Oderwane bryły wymagają osobnego kontraktu.

**Aktualizacja zakresu po GP-040 (2026-12-11):** poniższe propozycje/audyt są materiałem historycznym; rzeczywisty zaakceptowany zakres określa raport CP890/C22. Continuation/abort, native podpory, historia akcji i owned IK/warp są bazą GP-050. Narrow Passage oraz docelowe BEAM/platformy jako właściwości komórek pozostają w GP-130; shimmy/corner Y-only jest NOT_APPLICABLE_XZ. Zwykła platforma ma dowody zakresowe; MovingPlatform z RagdollLevel jest pułapką (DEC053), nie usterką do naprawy. Lokalny graf zdolności z GP-040 zasila GP-060, nie zastępuje makrografu generatora.

### 10.2. Proponowana architektura (do zatwierdzenia po audycie)

Zachować BPC_ParkourSystem, animacje, IK, Choosery, Motion Warping, istniejące akcje i ręcznie przygotowane POI. Oddzielić źródło kandydatów traversal od wykonania akcji. Naturalny teren nie może tworzyć ParkourActor, spline mesh, box collider ani replikowanego obiektu dla każdego piksela lub uchwytu.

1. Material Field -> kontur fizyczny (np. sklejone odcinki/granice, uproszczenie z tolerancją poniżej istotnych wymiarów ruchu) -> lokalny indeks przestrzenny / cache segmentów. Przetwarzać tylko aktywne regiony i dirty tiles z marginesem na sąsiednie chunki. Płynny kontur może reprezentować wiele pikseli; grafika zachowuje szczegóły. Nie wygładzać kolizji tak, by powstawały niewidzialne przeszkody lub fałszywe uchwyty.
2. TraversalQuery w C++: ograniczone zapytanie w zasięgu postaci (pozycja, kierunek, typ akcji, wymiary obrysu postaci w X/Z), najbliższe segmenty i testy prześwitu/kapsuły, miejsca lądowania, podpory, kierunku i normalnej, szerokości uchwytu i stylu braced/free hang. Obliczać punkty chwytu na żądanie z ciągłego segmentu; nie przechowywać osobnego obiektu na każdy potencjalny punkt. Weryfikować możliwości fizyczne na aktualnej kolizji.
3. Kontrakt danych przykładowo FTraversalCandidate/FTraversalHandle: źródło (terrain lub legacy actor), globalny chunk ID i lokalna pozycja/segment, rewizja, transform/normalna/tangens, typ akcji, parametry prześwitu i referencja do ruchomej bryły tylko w razie potrzeby. Uchwyt ma jasno określony okres ważności i deterministyczne rozstrzyganie remisów. Nie zakładać trwałości indeksu segmentu po przebudowie.
4. Adapter istniejących POI/aktorów nadal obsługuje BPI_ParkourActor. Adapter terenu zwraca równoważne dane bez per-edge Actor. Preferowana migracja miejsc, które wymagają Get Spline/LedgeActor, do wspólnego interfejsu zapytań; tymczasowy ograniczony pool proxy wyłącznie jeżeli niezbędny do prototypu, z bezpiecznym pinningiem podczas animacji i bez replikowania proxy jako tożsamości uchwytu. Nie zatwierdzać proxy jako docelowej architektury bez benchmarku.
5. Multiplayer: serwer sprawdza kandydat, rewizję i prześwit przed akcją; synchronizuje identyfikator celu/transform/stan ruchu odpowiednio do istniejącego Mover/AST. Klient może przewidywać wybór celu, ale serwer zatwierdza. Gdy destrukcja usuwa uchwyt podczas zwisu, vaultu lub mantle, zdefiniować bezpieczną rewalidację/przerwanie i spadanie, bez wspinania w powietrzu czy teleportacji. Nie utrzymywać fikcyjnego kolidera tylko dla animacji.
6. Ruchome/odłączone bryły: oddzielne ograniczone źródło traversal oparte na lokalnym układzie bryły; śledzenie transformu, autorytet i fizyka wymagają osobnego testu. Zachować istniejące zachowanie POI dopóki nowy wariant nie przejdzie regresji.

### 10.3. Generator musi znać rzeczywiste możliwości gracza

- Najpierw zmierzyć aktualną kapsułę, wysokości i zakresy skoku, chwytu, mantle, vault, hop, drop, wall run, ograniczenia kąta, prześwitu, lądowania w X/Z; ustalić które akcje są obowiązkowe dla przechodniości. Nie zgadywać wymiarów na podstawie animacji.
- Makrograf komór i połączeń zapewnia planowaną trasę główną; po rzeźbieniu terenu wykonać lokalną walidację traversal na reprezentacji kolizji o skali postaci, nie wyłącznie flood-fill wolnych pikseli. Graf stanów ruchu może używać segmentów podłoża i punktów przejścia, z krawędziami kierunkowymi (np. bezpieczny drop nie musi być odwracalny). Weryfikować start, wymagane wyjścia, zejście do kolejnego Abyss, przejścia między biomami i chunkami, POI, możliwość powrotu tam, gdzie jest wymagana. Brak pasm; żadna trasa nie może wymagać zmiany Y.
- Gdy wygenerowana trasa jest nieosiągalna, deterministycznie poprawić tylko konieczne elementy (półki, prześwity, nachylenie, połączenie) albo ponowić ograniczoną liczbę prób i użyć uzgodnionego fallbacku. Nie zamieniać wszystkich jaskiń w regularne schody lub korytarze. Nie zakładać, że gracz musi niszczyć teren, by przejść główną trasę, bez decyzji projektowej.
- Destrukcja zmienia osiągalność lokalnie. Inwalidować cache i graf w dirty regionach, nie audytować całego świata po każdej zmianie. Rozróżnić gwarancję przechodniości świata bazowego od konsekwencji celowej destrukcji gracza; polityka ratunkowa i softlocki do uzgodnienia.

### 10.4. Kryteria prototypu i regresji

Przed dużym generatorem, po PLAN-000/010: mała scena porównawcza z naturalnym terenem i legacy POI, identycznymi akcjami, pomiarami bazowymi i wariantem data-driven. Ustalić liczbowy budżet po pomiarach. Testować:
- vault, mantle, braced/free hang, hop, drop, wall run (jeśli dostępne), oba kierunki w płaszczyźnie X/Z; nie tylko znalezienie punktu, lecz rzeczywista animacja, ruch i zakończenie;
- usunięcie/utworzenie krawędzi, uchwyt na granicy chunka, zniszczenie podpory w trakcie akcji, odładowanie/ponowne wczytanie, zgodność serwer–klient i dwie niezależne strefy graczy;
- kilka seedów i biomów, wejścia/wyjścia, obowiązkowa trasa do następnego Abyss, przeszkody nieprzechodnie mimo wolnych pikseli, brak wymuszonej jednolitej topologii;
- liczba Actorów/UObjectów/komponentów/koliderów, zapytania i trace per gracz, koszt p50/p95/p99, pamięć cache, koszt aktualizacji dirty regionu, server tick i ruch sieciowy. Porównać zwiększenie rozdzielczości terenu i długości konturów; liczba aktorów naturalnego terenu nie może rosnąć proporcjonalnie do pikseli ani potencjalnych uchwytów. Profilować rzeczywiste grafy, nie przypisywać im kosztów bez pomiaru.
- Zachować testy legacy POI i GASP, rzeczywiste rendery/recording oraz kontrolę replikacji. Nie usuwać produkcyjnych adapterów przed zaakceptowaniem prototypu.

Status: wymaganie uzgodnione; wstępny audyt statyczny wykonany, pełna analiza grafów i runtime/profilowanie jeszcze nie. Nie rozpoczęto implementacji. Otwarte: dokładne parametry ruchu, źródło konturów i indeks, zakres migracji Blueprintów, adaptacja ruchu do jednej płaszczyzny, szczegóły destrukcji i softlocków, ruchome bryły.


## 11. Sandbox First — niezależny prototyp i ochrona PWG v2 (2026-11-28)

### 11.1. Wymaganie

PWG v3 musi być rozwijany obok PWG v2, a nie przez jego stopniowe zastępowanie. Pierwsze wersje mają uruchamiać się bez ścieżki Main Menu -> Play -> Character -> World. Użytkownik może testować je bezpośrednio w edytorze, bez ryzyka nadpisania istniejących zapisów. Nie przełączać produkcyjnego generatora, nie zmieniać domyślnej mapy, trybu gry, menu, formatu zapisów ani istniejących światów bez odrębnej akceptacji.

### 11.2. Proponowana realizacja

- PLAN-000: ustalić aktualny stan lokalnego projektu, aktywny build, zależności, produkcyjne ścieżki menu/zapisów, stworzyć trwały snapshot kodu i manifest aktualnego projektu; pełny backup został już wykonany przez użytkownika (DEC-013), nie powielać go; celowane backupy plików przed zmianami pozostają obowiązkowe. Sam commit w repo nie stanowi kopii całego projektu. Nie publikować dużych/licencjonowanych assetów ani zapisów na publicznym GitHubie.
- PLAN-005: preferowany osobny plugin projektowy C++ AST_PWGv3 (nazwa robocza), własne klasy runtime i w razie potrzeby osobny moduł edytorowy. Brak automatycznej generacji, ticków, subsystemów wykonujących pracę lub rejestracji zasobów świata v3 w mapach v2. Aktywacja tylko jawnie przez testową mapę/tryb. Nie zakładać, że wszystkie zależności AST można bez zmian podłączyć z pluginu: sprawdzić kierunek zależności modułów; adapter w module gry może być konieczny, ale musi pozostać opt-in i być osobno testowany.
- Dedykowana mapa, np. L_PWGv3_Sandbox, i GameMode testowy, np. APWGv3SandboxGameMode. Własny generator, kontroler startu testu i ewentualne fixture'y. Mapę otworzyć i nacisnąć Play In Editor (PIE); pominąć menu i wybór świata dzięki jawnej konfiguracji testu. Zachować rzeczywistego Pawn, Mover, kapsułę, wejście, parkour i interakcje AST, wraz z wymaganymi stanami startowymi; nie zastępować ich uproszczonym Pawn podczas testów integracyjnych. Oddzielny prosty harness danych jest dopuszczalny tylko do testów algorytmów.
- Testowy panel/aktor konfiguracji: seed, pozycja startowa, biom, głębokość, rozmiar i liczba aktywnych chunków, wybrany scenariusz, podgląd konturu/kolizji/traversal, przełączniki symulacji i diagnostyki, regeneracja wyłącznie świata testowego. Po audycie dobrać UI i parametry. Przy regeneracji zakończyć zależne akcje, anulować stare zadania i zweryfikować zwolnienie zasobów. Nie dodawać globalnych zmian do istniejącego debug menu bez potrzeby.
- Izolacja zapisów: własny namespace/katalog (np. Saved/PWGv3Sandbox/), jawny format i wersja v3, odrębne testowe identyfikatory sesji i slotów; nie używać produkcyjnych ścieżek jako fallback. Test domyślnie tymczasowy, opcjonalne trwałe save/reload dla scenariuszy persistence; reset tylko w namespace v3. Nigdy nie kasować zapisów użytkownika. PIE i sesje multiplayer nie mogą przypadkowo współdzielić mutowalnego stanu świata.
- Szybkie testy: PIE dla codziennych iteracji, wieloklientowe PIE lub oddzielne procesy dla replikacji, bezpośrednie uruchomienie mapy testowej w standalone oraz headless Automation/commandlet dla CI, jeśli właściwe dla testu. Testy wizualne wymagają RHI. Profilowanie docelowe poza samym PIE w reprezentatywnym buildzie. Dodać skrypt uruchomieniowy i powtarzalne scenariusze z automatycznym raportem i seedem, bez przechodzenia przez menu. Nie zmieniać startowej mapy projektu globalnie.
- Zasoby wizualne, materiały, konfiguracja i klasy v3 w osobnej przestrzeni nazw/ścieżce. Współdzielone assety AST traktować jako tylko do odczytu, chyba że konieczna i jawnie uzgodniona zmiana z backupem. Zachować v2. Zmiany wspólnej infrastruktury parkouru lub replikacji muszą być kompatybilne wstecz albo mieć odseparowany adapter/flagę opt-in. Nie ryzykować zmiany działania wszystkich istniejących postaci/map w imię prototypu.
- Izolacja pluginu nie eliminuje ryzyka błędu kompilacji, crasha edytora ani regresji współdzielonych zależności. Weryfikować build z v3 włączonym i, gdy możliwe, wyłączonym; utrzymywać szybki rollback. Jeśli nie da się bezpiecznie odseparować zmian wspólnych lub ryzyko destabilizacji wzrasta, przerwać i uzgodnić rozwiązanie. Nie tworzyć roboczej kopii projektu (DEC-013). Nie zmieniać wersji silnika ani jego kodu jako warunku tego etapu.

### 11.3. Kryteria akceptacji PLAN-005

1. PWG v3 otwiera się w dedykowanej mapie i uruchamia z Play bez menu, wyboru postaci i świata. Testowa konfiguracja startowa jest powtarzalna; log podaje seed, scenariusz i wersję.
2. Rzeczywista postać AST startuje w poprawnym stanie; podstawowy ruch i wejście działają. Przy dodawaniu traversal i fizyki od początku weryfikować prawdziwe akcje AST, nie tylko atrapę.
3. Uruchomienie hosta i klienta w odrębnych instancjach oraz bezpośredni test standalone/automatyczny w zakresie dostępnej implementacji. Brak konfliktów singletonów, zapisów i danych między światami PIE.
4. Regeneracja i restart testowej sesji nie zmieniają żadnego zapisu produkcyjnego. Sprawdzić ścieżki zapisu i hashe plików testowej kopii produkcyjnych zapisów przed/po; nie testować przez zapisywanie na oryginałach.
5. Oryginalny PWG v2 nadal uruchamia się przez dotychczasowe menu, wczytuje testową kopię istniejącego świata i zachowuje bazowe funkcje; v3 nie uruchamia pracy w tle w v2. Porównać diff, logi, koszt bazowy i regresje AST.
6. Zmierzyć rzeczywisty czas od uruchomienia mapy do gotowości do testu, czas ponownej iteracji i koszt harnessu; bez arbitralnej gwarancji konkretnej liczby sekund. Udokumentować prostą ścieżkę uruchomienia oraz sposób wyłączenia/cofnięcia v3.

Przejście na produkcyjny PWG v3, migracja zapisów i włączenie do menu stanowią osobną bramkę akceptacji po potwierdzeniu stabilności, jakości wizualnej, przechodniości, multiplayera i wydajności. Użytkownik decyduje, czy i kiedy je wykonać. Status: wymaganie uzgodnione; plugin, mapa, GameMode, UI i skrypty są propozycją, nie istniejącą implementacją.


## 12. Gameplay Verification First — rzeczywiste testy gry (2026-11-28)

### 12.1. Uprawnienie i zakres

Użytkownik zezwala na dowolną liczbę uzasadnionych iteracji testowych, bez sztucznego oszczędzania wywołań ReMCP. Zgoda dotyczy testowania projektu w bezpiecznym środowisku testowym; nie jest zgodą na niszczenie danych, niekontrolowane zużycie zasobów, zamykanie cudzych procesów ani pomijanie faktycznych ograniczeń dostępu. ReMCP nie ma potwierdzonej gwarancji braku limitów. W razie ograniczenia, rozłączenia lub błędu raportować faktyczny stan, stosować fallback zgodnie z AGENTS.md. Nie powtarzać identycznych nieudanych prób bez nowej hipotezy lub zmiany warunków.

### 12.2. Obowiązkowy cykl weryfikacji mechaniki

1. Zabezpieczyć checkpoint, zbudować właściwy kod, uruchomić odpowiednią mapę Sandbox w PIE/standalone z rzeczywistą postacią AST i sprawdzić, czy gra działa.
2. Przez ReMCP odczytać zrzut ekranu, okno i stan sesji; ustalić faktyczne mapowanie sterowania. Wykonać normalne wejścia klawiatury/myszy lub równoważne odtwarzanie rzeczywistych akcji wejściowych w działającej grze. Nie zastępować ich wywołaniem funkcji docelowej, ustawieniem stanu, teleportacją do wyniku lub symulowanym raportem. Ustawienie sceny/pozycji początkowej dopuszczalne, lecz jawne; sama badana akcja musi przebiegać przez rzeczywisty input, Mover i mechanikę.
3. Dla każdej zmienionej mechaniki wykonać reprezentatywny scenariusz pozytywny, negatywny i regresyjny. Np. podejście do krawędzi, skok, złapanie, zwis, mantle, bezpieczne lądowanie; sprawdzić również nieosiągalne uchwyty i zniszczenie podpory. Replikację testować z aktywnym hostem/klientem, akcjami graczy po obu stronach i obserwacją wyniku.
4. Potwierdzić efekt rzeczywistymi zrzutami/sek­wencją klatek oraz telemetrią (pozycja, movement mode, stan traversal, trafienia, rewizje, logi, odpowiednio do zadania). Nie wystarczy screenshot po teleportacji ani wynik kompilacji. Przy mechanicznym teście potwierdzić końcowy stan i brak istotnych regresji. Przy zmianach wizualnych stosować także rzeczywiste rendery A/B, a przy wydajności powtarzalne benchmarki.
5. Przy niepowodzeniu zapisać dowód, przyczynę lub hipotezę i wynik próby w Bugs&Solutions.md, poprawić i ponowić adekwatne testy. Automatyzacja testów jednostkowych, headless i skryptów wejścia uzupełnia, a nie zastępuje testów rzeczywistego gameplayu.
Wejście może pochodzić z dozwolonego sterowania w tle; fizyczna obsługa przez użytkownika nie jest warunkiem próby ani jej odbioru technicznego.

6. Zapis wyniku: commit/wersja builda, mapa, seed, scenariusz, wejścia, oczekiwany i rzeczywisty wynik, tryb gry, host/klient, ścieżka dowodu i status PASS/FAIL/BLOCKED/NOT_RUN. Raportować tylko rzeczywiście wykonane testy. Brak możliwości uruchomienia gry/sterowania jest blokadą weryfikacji, nie PASS; nie wymagać od użytkownika wykonania testów, które agent może wykonać samodzielnie. Ocena artystyczna i akceptacja etapu nadal należą do użytkownika.

PLAN-005 ma dostarczyć powtarzalny harness testowy dla normalnego wejścia gracza, zrzutów i telemetrii. Najpierw zweryfikować możliwości ReMCP do uruchamiania i sterowania oknem gry. Nie zakładać, że udany odczyt PNG oznacza działające sterowanie PIE. Dbać o bezpieczeństwo sesji użytkownika: ograniczyć wejścia do właściwego okna, zwalniać przytrzymane klawisze, nie zamykać edytora lub gry użytkownika bez uzgodnienia, pracować na izolowanych danych.

### 12.3. Bramka właściwego planowania — rekomendowane otwarte decyzje

Przed wyborem architektury docelowej rozstrzygnąć, a przed implementacją zależnych etapów zapisać:
- Model osi Y rozstrzygnięty (DEC-008): wyłącznie wizualny; otwarty wybór backendu i adapterów fizyki 2D.
- Zakres destrukcji uzgodniony kierunkowo (DEC-009); szczegóły progresji, POI, płynów, odłączonych brył i ratunku po zniszczeniu drogi pozostają otwarte. Nie zakładać pełnej symulacji wszystkich materiałów w pierwszym prototypie.
- Niezależne wersjonowanie generatora, profili biomów i zapisów: uniknąć nieplanowanej zmiany kształtu świata w bieżącej epoce. Regeneracja jest proponowaną świadomą mechaniką (DEC-010); wybrać kontrakt kompatybilności i migracji. Rozdzielić bazowy seed, epokę, autorytatywne zmiany i progresję.
- Skala i budżety (DEC-OPEN-003, sekcja 9): zmierzyć obecny projekt, rozmiar postaci/piksela, czas klatki, sieć, liczbę graczy i aktywnych regionów. Uzgodnić wartości po audycie, nie deklarować wydajności bez pomiarów.
- Wczesny pionowy wycinek wizualny: mała scena z co najmniej dwoma profilami biomów, prawdziwą postacią, ruchem, destrukcją, kolizją i replikacją, a także rzeczywistą podstawową oprawą. Nie odkładać jakości artystycznej do końca, ale też nie uznawać efektownej sceny bez sprawnych fundamentów za ukończony system.

Powyższe są rekomendacjami i otwartymi decyzjami, nie zatwierdzonymi rozwiązaniami. Nie blokują rozpoczęcia właściwego planowania i audytu. Nie rozpoczynać implementacji poza uzgodnionym zakresem.


## 13. Uzgodnienia docelowe: fizyka 2D, pełna destrukcja i regeneracja świata (2026-11-28)

### 13.1. Gameplay 2D (DEC-008, obowiązujące)

- Jedna płaszczyzna X/Z, jedna pozycja rozgrywki w Y. Cała nawigacja, kolizje, ruch, walka, pociski, woda, materia, odłamki i interakcje działają zgodnie z regułami 2D. Oś Y służy wyłącznie kompozycji obrazu: paralaksa, plany tła, dekoracje, wizualna kolejność rysowania; nie może oferować ukrytych przejść, przeszkód ani fizycznej osłony. Wizualna głębia nie powinna mylić gracza co do tego, co jest interaktywne.
- Użyteczne modele, animacje, IK, Mover i systemy AST można zachować jako zasoby i logikę do adaptacji. Nie narzucać zachowania zależnego od trzech pasm. Prawdziwy solver 2D i ewentualny przejściowy adapter UE do istniejących mechanik muszą zostać porównane w Sandbox; nie utożsamiać ograniczenia osi w Chaos z pełną implementacją fizyki 2D. Żadna zmiana nie może destabilizować v2.
- Kryteria prototypu: brak dryfu Y podczas ruchu, kolizji i akcji; brak ominięcia przeszkody przez głębokość; zgodność wyniku server–client; parkour i walka wykorzystują X/Z; tło nie ma kolizji gameplayowych.

### 13.2. Pełna destrukcja (DEC-009, kierunek uzgodniony)

- Naturalny teren i sztuczne konstrukcje mają być niszczalne. Nie tworzyć arbitralnych niezniszczalnych platform jako sposobu na ominięcie problemu nawigacji. Zakres obiektów systemowych i zdarzeń questowych do doprecyzowania, bez samowolnego wprowadzania wyjątków.
- Najpierw gracz zdobywa zdolności i narzędzia umożliwiające poruszanie się po uszkodzonym świecie; dopiero potem otrzymuje narzędzia destrukcji. Projektować progresję traversal wspólnie z destrukcją. To nie jest matematyczna gwarancja przechodniości po dowolnych zmianach; przewidzieć sposób ratunku po utracie podłoża, np. odwrót, regeneracja, awaryjne zdolności lub inne uzgodnione mechaniki. Brak automatycznej niezniszczalności głównej ścieżki.
- Testować niszczenie podłoża, podpór, konstrukcji i punktów uchwytu podczas działania mechaniki, a także późniejszą możliwość przemieszczania się i zachowanie w multiplayerze. POI i progresja nie mogą pozostawiać trwale uszkodzonego stanu bez przewidzianej obsługi.

### 13.3. Regenerujący się świat (DEC-010/012, kierunek uzgodniony)

Pomysł użytkownika: systematyczny reset terenu, powiązany z lore świata walczącego z graczem i regenerującego rany. Nie jest to nakaz usuwania zapisów, zmiany seeda ani kasowania postępu. Proponowany model: deterministyczna baza z seeda i wersji generatora + tymczasowe zmiany danej epoki; regeneracja przywraca bazę, nie musi losować świata na nowo.

- Regenerować wyłącznie regiony, w których nie ma żadnego gracza; serwer sprawdza zajętość wszystkich graczy i odpowiedni margines bezpieczeństwa przed zatwierdzeniem. Wprowadzić możliwość wyłączenia regeneracji dla ważnych lokacji i stref zajętych przez graczy; definicja, zasięg, trwałość i zarządzanie ochroną do uzgodnienia później. Proponowana epoka ustalana przez serwer służy kwalifikowaniu regionów do regeneracji, nie wymusza globalnego natychmiastowego resetu. Częstotliwość, sygnały lore i zakres pozostają otwarte. Nie przywracać ścian wewnątrz graczy, nie usuwać podpór spod postaci ani nie wymuszać utraty rzeczy bez uzgodnienia.
- Zmiany w obrębie epoki przechowywać w zwartych dirty tiles, kompresowanych snapshotach/deltach tylko tam, gdzie potrzeba. Odładowanie samo w sobie nie powinno być niejawnie resetem; jeśli zostanie wybrana polityka regeneracji po odładowaniu, musi być jawna i zgodna z regułami multiplayera. Rozróżnić cache RAM i zapis na dysku. Wygasłe dane usuwać dopiero po potwierdzonym przejściu epoki i zabezpieczeniu checkpointu zgodnie z polityką odzyskiwania. Nie zapisywać osobno niezmienionych pikseli.
- Osobny trwały stan progresji: postacie, ekwipunek, zdobyte zdolności, questy i inne uzgodnione dane. Los przedmiotów pozostawionych w świecie, budowli gracza, zniszczonych POI i nagród wymaga osobnego uzgodnienia; nie wprowadzać duplikacji lootów ani utraty kluczowych przedmiotów. Reset nie zmienia automatycznie zapisów v2. Jeżeli wersja generatora się zmienia, stosować jawny kontrakt migracji/kompatybilności, nie przypadkową zmianę topologii.
- Identyfikator stanu: WorldID, GeneratorVersion, BiomeConfigHash, EpochID, ChunkID, Revision. Replikować decyzję o regeneracji, aktualną epokę i wymagane snapshoty/delty; odrzucać opóźnione operacje/kolizje/uchwyty poprzedniej epoki. Dla regionów odroczonych przechowywać ich faktyczną epokę i stan, nie udawać, że reset nastąpił. Synchronizować wspólne granice regionów i płyny; regeneracja to jawne źródło/ujście materii, nie niekontrolowana utrata danych.
- Testy: gracz w regionie kwalifikującym się do regeneracji (reset musi zostać odroczony), drugi gracz poza nim, ochrona ważnej lokacji i strefy zajętej, late join/reconnect, restart serwera przed/po regeneracji, zmiany przez granicę chunków, stare pakiety, zapis progresji, brak duplikacji nagród, ograniczona wielkość danych zmian podczas wielu epok. Docelowy koszt zależy od liczby zmienionych regionów bieżącej epoki, a nie całej historii gry; nie gwarantować stałego rozmiaru bez pomiarów, zwłaszcza dla stale zajętych regionów.

### 13.4. Wydajność i oprawa (DEC-011)

Agent dobiera kompromis rozdzielczości symulacji, chunków, lokalnych konturów i renderingu po pomiarach. Porównać co najmniej kilka konfiguracji na tym samym seedzie i scenariuszu, mierząc czas klatki, serwer, pamięć, kolizje, aktualizacje destrukcji, replikację i rozmiar danych. Wybrać możliwie dobrą jakość przy uzasadnionym budżecie; nie zmieniać założeń fizyki 2D ani przechodniości dla pozornego wzrostu FPS. Raportować kompromisy do oceny.

Rain World jest docelowym kierunkiem od pierwszego prototypu: ograniczona paleta, czytelna sylwetka, organiczne kształty, wieloplanowe tła/paralaksa, wyraźne oddzielenie przestrzeni interaktywnej od dekoracji. Pierwszy pionowy wycinek musi zawierać podstawową docelową stylistykę, nie tylko szare bloki. Nie mylić estetyki z wymaganiem kopiowania assetów Rain World.

Status: decyzje o 2D, progresji destrukcji i kierunku wizualnym uzgodnione. Kierunek regeneracji i ochrona zajętych regionów uzgodnione; jej szczegóły, wybór backendu 2D, progresja i liczbowe budżety wymagają planowania i testów. Nie rozpoczęto implementacji.

## 14. Akceptacja GP-000 i przejście do GP-010
**DEC-014 — 2026-11-29 (decyzja użytkownika):** GP-000 zaakceptowany jako audyt zakończony z istniejącymi usterkami i niepełnym pokryciem testów. Użytkownik świadomie akceptuje odstępstwo od pełnej bramki G (E-BASE i E-D02 FAIL); nie zamieniamy historycznych FAIL/BLOCKED/NOT_RUN na PASS. Nie poświęcamy kolejnych etapów na osobne naprawy PWG v2 tylko po to, aby zaliczyć baseline. PWG v3 ma być zaprojektowany lepiej, bez dziedziczenia wadliwej architektury v2. Wykryte defekty pozostają otwartymi referencjami i wymaganiami regresji dla nowych systemów. Ochrona v2, produkcyjnych zapisów, backupu i opt-in nadal obowiązuje. Ewentualna konieczna zmiana współdzielonego kodu AST wymaga uzasadnienia, celowanego checkpointu, uzgodnienia zakresu oraz rzeczywistej regresji v2. Użytkownik zatwierdza przejście do planowania GP-010 przez nowego Dyrygenta; bramki GP-010 i dalszych etapów nie zostają zniesione.

## 15. Izolacja legacy UI i przyszły kierunek interfejsu
**DEC-015 — 2026-11-29 (decyzja użytkownika):** Zatwierdzono minimalną zmianę współdzielonego SirrohUISubsystem.cpp w celu izolacji Sandboxu PWG v3 od legacy callbacku post-load/apply profilu. Wymagane celowany checkpoint faktycznego oryginału, brak zmian zachowania v2, rzeczywiste testy izolacji i regresji zgodnie z GP-010. Użytkownik określił całe obecne UI jako zasadniczo placeholder; w przyszłości planuje kompletnie nowe menu główne, postaci, poziomu i ustawień oraz UI ekwipunku, statystyk i combat. To kierunek przyszłych prac, nie zgoda na przebudowę UI w GP-010 ani na inne modyfikacje shared code. Nie utrwalać placeholderów jako docelowej architektury v3.

## 15. Akceptacja GP-010 i zachowanie kontraktów AST
**DEC-016 — 2026-11-30 (decyzja użytkownika):** DEC-016 — 2026-11-30: User explicitly accepts GP-010 in its present scoped/partial state (ACCEPTED_WITH_LIMITATIONS), including previously presented T01/05–10 limitations and open BUG-GP010-04/06/09. Do not recast historical FAIL/BLOCKED/NOT_RUN as PASS. All GP-010 execution allocations closed; no E3/B3/G2. FIX-001 locomotion is the only requested immediate implementation work, independent of GP-010, before new GP-020 work. GP-020 remains PROPOSED / NOT_STARTED until separate user instruction.
AST compatibility invariant (conductor clarification of existing DEC-008 and Traversal First; not a new physics/backend decision): reuse the actual AST pawn, Mover, StateManager, input actions and animation/gameplay contracts; Sandbox controller is a local isolated adapter, NOT a replacement AST gameplay implementation. Do not recreate gait, sprint, combat, parkour, vault/climb or animation state machines alongside existing AST. Preserve required lifecycle/ownership/input contracts and adapt only the world/2D boundary. APWGPlayerController in historical PWG v2 inherits APlayerController and includes legacy lane/world/interaction/combat coupling (including historical null-pawn prompt crash); APWGv3SandboxController also inherits APlayerController and intentionally avoids legacy world and Y lanes. Actual v3 pawn BP_SirrohCharacter, Mover, IMC_AST/IMC_Sandbox and animations are used. Missing RefreshASTPossession is a concrete compatibility defect candidate, not confirmed root cause. GP-020 must evaluate AST compatibility in actual vertical slice tests, reuse the existing behavior first, not defer the cost of replacing it until GP-040. Explicitly document contracts still not connected; no claim full traversal/combat works from GP-010.

## AST compatibility repair — FIX-001
Restored native AST ownership contract in isolated Sandbox controller, causal A/B 165→375 cm/s, no substitute gait or shared changes. User confirmed repair. GP-010 remains accepted under DEC-016; FIX-001 scoped closed. See GP-010-ConductorHandoff.md for new pinned build and limitations. GP-020 NOT_STARTED.

## Organizacja pracy od GP-020 — ustalenie użytkownika 2026-11-30

GP-010 zamknięty, FIX-001 rozwiązany. Kolejne etapy mają być wyraźnie szybsze dzięki proporcjonalnej weryfikacji, samodzielności wykonawców, ograniczonej eskalacji i MP First. Obowiązujące szczegóły w AGENTS §20 i CONDUCTORS §10. Nie oznacza to rezygnacji z rzeczywistych testów i ochrony istniejącej gry. Użytkownik zleca nowemu Dyrygentowi zaplanowanie i rozdzielenie GP-020; wybór backendu pozostaje otwarty.

## GP-030 — D-02 i odbiór oprawy (DEC-043, 2026-12-07)

Użytkownik wybiera 128/10 cm jako domyślny profil dalszego rozwoju świata; zachować obsługę 256/5 cm jako profil eksperymentalny. Oba mają bok chunka 12,8 m. Obecna scena V jest demonstratorem technicznym, nie zatwierdzonym stylem gry. Ocenę estetyczną i ewentualną przebudowę oprawy przenieść do GP-060, wraz z rzeczywistym organicznym krajobrazem; GP-140 pozostaje etapem rozbudowy stylistyki. Zachować techniczną zgodność renderingu, materii i kolizji oraz obie konfiguracje. Szczegóły: GP-030-Progress.md DEC-043, commit d753f8089d4dfb3917636d9ad58b31501d8baa16. Brak automatycznego formalnego odbioru GP-030, uruchomienia GP-040 lub migracji istniejących zapisów.

## GP-170 — końcowe porządki po PWG v1 i PWG v2 (decyzja użytkownika 2026-12-07)

Po pełnym ukończeniu i potwierdzeniu funkcjonalności PWG v3 należy przeprowadzić odrębny końcowy etap wycofania zbędnego legacy PWG v1/v2 oraz usunięcia martwego kodu z projektu. Szczegóły: [GP-170 w TheGreaterPlan.md](TheGreaterPlan.md#gp-170--wycofanie-legacy-pwg-v1v2-i-końcowe-porządki). Do tego czasu nie przeznaczać zasobów wykonawców na ten etap, nie usuwać starych systemów tylko ze względu na ich wiek i nie otwierać dodatkowego audytu. Zachować używane przez v3 elementy AST i zaadaptowane zasoby, niezależnie od pochodzenia. Do czasu GP-170 nadal nie usuwać legacy i chronić zasoby współdzielone oraz zapisy, ale nie ograniczać rozwoju ani jakości PWG v3 dla zachowania zgodności wyłącznie z trybem v1/v2. Problemy ograniczone do starego trybu odnotować osobno, bez blokowania odbioru v3; weryfikacja elementów AST i innych zależności używanych przez v3 pozostaje obowiązkowa. Planowanie tego etapu nie jest zgodą na bieżące usuwanie plików. Status: DEFERRED / NOT_STARTED.


## Doprecyzowanie GP-060 — R60-VISION (2026-12-11)

Na zlecenie użytkownika: pierwszy odbiór stylistyki odłożony z GP-030 następuje w GP-060 na organicznym, grywalnym krajobrazie. Kierunek Rain World × Noita w grim dark: erozyjne formy gleby, proceduralna trawa, korzenie, pnącza i grzyby, warstwowe tła; Gnijące Doliny według ośmiu referencji użytkownika. Rozmiar artystycznego piksela wspólny dla otoczenia i niezależny od profilu fizyki 128/10 lub 256/5. Domyślna implementacja bez gotowych PNG otoczenia: także rośliny i tła wynikają z algorytmów; wygenerowane cache/tekstury GPU są dozwoloną reprezentacją danych. Referencje nie są teksturami runtime.

[Plan GP-060](Docs/Stages/GP-060/GP-060-DetailedPlan.md), [17 zadań wykonawczych](Docs/Stages/GP-060/Tasks.md) i [specyfikacja oprawy](Docs/Stages/GP-060/Visual-Spec.md) precyzują algorytmy, zależności i odbiory. Zachować dwie kontrastowe rodziny, powierzchnię/podziemie, AST, destrukcję i MP. Duże grywalne korzenie są materią; dekoracyjne zwisy nie udają chwytów. Erozyjny wygląd nie wymaga symulacji erozji ani płynów. GP-140 pozostaje rozbudową stylu, GP-070/080/100–130 zachowują zakres. Status PLAN_READY; nie deklaruje implementacji ani PASS. Gnijące Doliny to wskazany kierunek; druga rodzina i dokładna skala wizualna podlegają ocenie na działającym wycinku, bez blokowania przygotowania technicznego.
