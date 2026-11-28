# TheGreatPlan.md — PWG v3

Żywy plan projektu Sirroh AST. Źródło nadrzędnych celów i decyzji, a nie deklaracja gotowej implementacji. Każdy etap ma mierzalne kryteria ukończenia i zależności. Nie rozpoczynać kolejnych etapów bez uzgodnienia z użytkownikiem.

## 1. Kierunek i niezmienniki

- Projekt 2.5D na Unreal Engine, z wizualnym kierunkiem Rain World i reaktywną fizyką inspirowaną Noitą; integracja z istniejącymi systemami AST.
- Cele kierunkowe zapisane wcześniej w AGENTS.md: destrukcyjny teren, organiczna topologia jaskiń, proceduralna głębia Abyss bez arbitralnej końcowej warstwy. Ich dokładna specyfikacja i architektura pozostają do uzgodnienia; nie uznawać tych założeń za ukończone.
- Zachować spójność wizualną, interakcje, parkour, POI, deterministyczność, streaming i wydajność. Nie naruszać zapisów ani nie zmieniać głównych założeń bez zgody użytkownika.
- Nie kopiować ograniczeń PWG v2 do nowej architektury bez analizy. Korzystać z historycznych rozwiązań i błędów jako materiału referencyjnego.

## 2. Stan projektu

Data inicjalizacji dokumentu: 2026-11-28.

Repozytorium PWG v3 zawierało tylko AGENTS.md (checkpoint 2dbe276e4ec49248ff141eb306297bf070784b73). Nie ma jeszcze potwierdzonego snapshotu kodu PWG v3 ani audytu bieżącego projektu. ReMCP: potwierdzony terminal i odczyt obrazów; lokalna kompilacja Unreal i sterowanie edytorem wymagają jeszcze weryfikacji. Nie potwierdzono braku limitów ReMCP.

## 3. Proponowana kolejność do uzgodnienia

Statusy: PROPOSED, PLANNED (uzgodnione), IN_PROGRESS, BLOCKED, VERIFIED (technicznie), ACCEPTED (zaakceptowane przez użytkownika). VERIFIED nie zastępuje ACCEPTED.

| ID | Etap | Status | Zależność / kryterium przejścia |
|---|---|---|---|
| PLAN-000 | Audyt projektu i checkpoint bazowy | PROPOSED | Zweryfikowane ścieżki, aktualny kod, backup, build bazowy, mapa systemów i aktualne rendery |
| PLAN-010 | Kontrakty architektury PWG v3 | PROPOSED | PLAN-000; decyzje o danych terenu, topologii, renderowaniu, kolizjach, zapisie, streamingu i integracji |
| PLAN-020 | Mały pionowy prototyp generacji organicznych jaskiń i destrukcji | PROPOSED | PLAN-010; testowalny prototyp, kilka seedów, przechodniość, zgodność obrazu i kolizji, brak oczywistych regresji |
| PLAN-030 | Głębia Abyss i streaming | PROPOSED | Weryfikacja poprzednich fundamentów; deterministyczne granice chunków, trwałość zmian i pomiar zasobów |
| PLAN-040 | Integracja z gameplayem i systemami AST | PROPOSED | Uzgodnione kontrakty; testy parkouru, interakcji, POI i zapisów |
| PLAN-050 | Iteracje wizualne, optymalizacja i regresje | PROPOSED | Render A/B, pomiary na tym samym sprzęcie i scenariuszu, odbiór użytkownika |

Kolejność i podział są propozycją organizacyjną, nie zatwierdzonym harmonogramem. Testy, wydajność i styl wizualny należy kontrolować od pierwszego prototypu, nie dopiero w ostatnim etapie. Nie ustalono docelowych budżetów wydajności ani szczegółowych algorytmów.

## 4. Definicja ukończenia

Dla każdego etapu przed implementacją dopisz: cel, zakres, wykluczenia, kryteria funkcjonalne i wizualne, scenariusze testowe, sposób pomiaru wydajności, zależności, wymagania kompatybilności i plan cofnięcia. Po wykonaniu dopisz dowody (SHA, wyniki testów, rendery, logi), ryzyka oraz rzeczywisty status. W razie blokady zapisz przyczynę i następny krok. Nie uznawaj samych deklaracji za dowód.

## 5. Rejestr decyzji

| ID | Data | Decyzja | Status |
|---|---|---|---|
| DEC-001 | 2026-11-28 | Osobne repozytorium PWG v3, ReMCP jako podstawowy dostęp lokalny, MCPENROUZ jako fallback. | Uzgodnione przez użytkownika |
| DEC-002 | 2026-11-28 | Prowadzenie trwałej dokumentacji planu i błędów na GitHubie; aktualizacja wiedzy między iteracjami. | Zaproponowane przez użytkownika, wdrożone organizacyjnie |

## 6. Handoff

- Ostatni bazowy checkpoint: 2dbe276e4ec49248ff141eb306297bf070784b73 (AGENTS.md, przed utworzeniem dokumentów wiedzy).
- Aktywny etap: brak rozpoczętej implementacji w repo PWG v3.
- Blokery/niepewności: aktualny stan lokalnego projektu, baseline kompilacji i testów, zatwierdzenie szczegółowej architektury oraz kryteriów.
- Następny krok: po poleceniu użytkownika przeprowadzić PLAN-000 i zaktualizować plan na podstawie rzeczywistych wyników.
- Rejestr błędów i rozwiązań: [Bugs&Solutions.md](Bugs%26Solutions.md).


## 7. Koncepcja fundamentów PWG v3 — szkic do dyskusji (2026-11-28)

### 7.1. Wymagania wynikające z dotychczasowych ustaleń

- Świat ma łączyć pełną destrukcję terenu i emergentną interaktywność inspirowaną Noitą z oprawą, skalą i kompozycją przestrzeni inspirowaną Rain World. Nie chodzi jedynie o filtr pixel-art na istniejących tunelach.
- Zachować ortograficzny charakter gry 2.5D, istniejące postacie i systemy AST; trzy pasma rozgrywki nie mogą wymagać od gracza ręcznego dopasowywania do interakcji. Dokładna fizyczna reprezentacja pasm w nowym terenie wymaga decyzji po audycie.
- Zamiast czterech sztywnych poziomych warstw: świat rozwijający się w poziomie i w dół; Abyss1…N generowane podczas gry, coraz bardziej monumentalne, z coraz trudniejszym do znalezienia zejściem. Brak projektowej ostatniej warstwy nie oznacza nieskończonej pamięci ani precyzji współrzędnych.
- Najpierw topologia jaskiń, następnie woda. Woda nie powinna determinować układu jaskiń.
- Proceduralne tła muszą działać globalnie w rzeczywistych chunkach, nie wyłącznie w scenie demonstracyjnej. Zmiany wizualne wymagają kilku rzeczywistych renderów/screenshotów do oceny przez użytkownika.
- Zachować kompatybilność istniejących systemów i zapisów bez obietnicy automatycznej migracji starej geometrii do nowej. Testować na kopiach, nie nadpisywać światów PWG v2. Strategia migracji wymaga osobnego uzgodnienia.

### 7.2. Najważniejsza propozycja architektoniczna: teren jako dane, nie mesh

PROPOSED. Jeden autorytatywny stan materiałów i zajętości przestrzeni, dzielony na adresowalne w X/Z chunki. Początkowa topologia tworzy stan bazowy; destrukcja i reakcje aktualizują ten stan. Rendering, kolizje, interakcje i zapis korzystają z jego wersjonowanych reprezentacji pochodnych. Nie utrzymywać niezależnych masek wizualnej destrukcji i fizycznych blokad bez kontraktu synchronizacji.

Rozważyć trzy warianty i zmierzyć ich działanie z AST:
- Jedna siatka X/Z współdzielona przez pasma, z fizyczną ekstruzją w Y: rekomendowany najprostszy prototyp, jeśli teren ma być wspólny dla trzech pasm.
- Kilka skoordynowanych siatek X/Z lub dyskretne warstwy Y: dla rzeczywistych różnic przejść i destrukcji między pasmami. Większy koszt danych, połączeń i kolizji.
- Pełna objętość 3D z voxelami: tylko jeśli wymagana fizyka głębokości nie daje się wyrazić powyższymi wariantami; koszt i złożoność istotnie większe.

Rozdzielić rozdzielczość symulacji, renderingu i geometrii kolizyjnej. Nie ustalać docelowego rozmiaru komórki/chunka ani budżetu bez pomiarów. Pierwsze porównanie może użyć kilku rozmiarów komórek/chunków na identycznej scenie.

### 7.3. Proponowane moduły

| Moduł logiczny | Odpowiedzialność |
|---|---|
| World Addressing / Streaming | Seed, współrzędne chunków X/Z, stany życia, granice i priorytety; pamięć ograniczona do aktywnych i buforowanych regionów |
| World Topology / Abyss | Deterministyczny graf połączonych komór i przejść, biomy, rezerwacje POI, makroskala oraz zejścia; generowanie niezależne od kolejności streamingu |
| Material Field | Typ materiału, zajętość, wymagane właściwości i wersja danych; źródło prawdy dla terenu |
| Terrain Mutation | Kopanie, erozja, zniszczenia; modyfikacja regionów także przez granice chunków; dirty regions i wersjonowane aktualizacje |
| Collision Bridge | Wyprowadzenie lokalnych konturów i kolizji 3D zgodnych z AST; pomiar opóźnienia cookingu, zabezpieczenie przed publikacją nieaktualnych wyników |
| Material Simulation | Stopniowe dodawanie piasku, wody, ognia i innych reakcji; aktywne obszary, jawne reguły uśpienia, bilans masy tam, gdzie obowiązuje |
| Visual World | Niezależne proceduralne plany tła, palety biomów, warstwowanie, pikselizacja, erozja, światło i atmosfera; stan fizyczny definiuje widoczny teren rozgrywki |
| Persistence / Compatibility | Seed + wersja generatora + zmiany chunków + niezbędny stan symulacji; trwałe zmiany po wyjściu i powrocie, rozłączność zapisów v2/v3 do czasu uzgodnienia migracji |
| AST / POI Adapter | Kontrakty ruchu, parkouru, interakcji, aktorów, obiektów POI i nawigacji; brak powiązania topologii z dawnym LayerFloor/LayerCeiling bez uzasadnienia |

### 7.4. Topologia jaskiń i głębia

PROPOSED: hierarchiczny generator makroregionów z grafem połączeń, następnie rzeźbienie nieregularnej geometrii w polu materiałów (np. kombinacja obwiedni komór, pola odległości i wieloskalowego szumu). Sam noise lub cellular automata bez nadrzędnej topologii nie gwarantuje przechodniości. Nie narzucać każdej komorze jednej podłogi i jednego sufitu dla X. Dopuszczać komory piętrowe, pionowe studnie, półki, filary, nawisy, pętle, ślepe odnogi i otwarte monumentalne przestrzenie.

Abyss ma rosnącą skalę i trudność odnalezienia zejścia, ale makrograf musi oferować osiągalną drogę przy mechanikach gracza; nie wymagać destrukcji do podstawowej przechodniości, chyba że jest to celowo uzgodniona mechanika. Parametry głębokości powinny mieć kontrolowane krzywe i ograniczenia lokalne, by uniknąć wybuchowego kosztu wielkich komór. Regiony generować na żądanie, używając stabilnych kluczy seeda i współrzędnych. POI Kit rezerwuje obszar i złącza w grafie, nie jest losową nakładką na skałę.

### 7.5. Pierwszy test fundamentów

Po audycie PLAN-000 oraz akceptacji wariantu architektury:
1. Mały izolowany prototyp C++ obok PWG v2; nie przełączać produkcyjnego generatora.
2. Generowanie co najmniej kilku sąsiadujących chunków X/Z i komór połączonych poziomo/pionowo, z identycznym wynikiem dla tego samego seeda przy różnej kolejności generacji.
3. Jeden rzeczywisty typ destrukcji, z kontrolą widocznego otworu i fizycznego przejścia, także na granicy chunków; odłączone fragmenty nie są jeszcze pełną symulacją Noity i wymagają osobnego etapu.
4. Odładowanie i ponowne wczytanie, zapis i restart testowego świata; weryfikacja braku zniknięcia zmian.
5. Pomiar kosztu generacji, RAM/VRAM, czasu klatki (mediana i wysokie percentyle), aktualizacji kolizji oraz opóźnienia między zmianą pola i publikacją reprezentacji. Weryfikacja ruchu gracza, kapsuły, trace i aktorów fizycznych w dostępnym zakresie.
6. Rzeczywiste rendery kilku seedów, widok całej komory i zbliżenie destrukcji. Dopiero po potwierdzeniu podstaw rozwijać symulację materiałów, w tym wodę, oraz pełną oprawę.

Nie tworzyć jeszcze jednego wielkiego zadania implementacyjnego. Każdy etap musi dostarczać działający, mierzalny checkpoint i możliwość cofnięcia. Brak benchmarku bazowego: progi liczbowe do ustalenia po audycie.

### 7.6. Decyzje otwarte przed implementacją

- DEC-OPEN-001: Czy kopanie w danym X/Z tworzy przejście dla wszystkich trzech pasm, czy można niezależnie niszczyć teren w głębi Y? To definiuje model danych.
- DEC-OPEN-002: Co dokładnie obejmuje pełna destrukcja: naturalny teren, sztuczne konstrukcje, POI, elementy parkouru? Czy istnieją celowo niezniszczalne obiekty i jak zapobiegać softlockom?
- DEC-OPEN-003: Oczekiwana granularność destrukcji oraz docelowy budżet wydajności i skala widoku; ustalić na bazie pomiarów i testów użytkownika.
- DEC-OPEN-004: Symulacja materiałów poza aktywnym obszarem, w tym zachowanie płynów po odładowaniu, odłączone bryły i połączenie z Chaos; strategia wymaga osobnych prób.
- DEC-OPEN-005: Migracja zapisów v2 i sposób integracji POI w v3; bez automatycznych zmian istniejących światów.

### 7.7. Referencje techniczne

- Nolla Games, Noita: https://www.noitagame.com/press/index.html
- GDC, Exploring the Tech and Design of Noita: https://www.gdcvault.com/play/1025695/Exploring-the-Tech-and-Design
- Epic Games, UE 5.8 UDynamicMeshComponent (kandydat do prototypowania, nie zatwierdzony wybór): https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/GeometryFramework/UDynamicMeshComponent?application_version=5.8
- Rain World modding, Official Level Editor (referencja rozdzielenia geometrii, kafli, efektów, światła i props): https://github.com/Rain-World-Modding/Rain-World-Modding.github.io/blob/main/pages/region-development/level-editor/Official-Level-Editor.md

Status: szkic do dyskusji, bez implementacji i bez zatwierdzonej architektury.
