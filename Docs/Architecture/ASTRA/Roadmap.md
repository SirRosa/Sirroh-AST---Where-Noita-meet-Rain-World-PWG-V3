# Mapa wykonania GP-000–160

**REKOMENDACJE PLANISTYCZNE, nie autoryzacja rozpoczęcia etapów.** Normy: ASTRA/Decisions i SPEC. Zachować identyfikatory GP, żeby nie utracić historii. Zmienić zależności i granice odbioru; nie tworzyć kolejnego poziomu Dyrygentów.

## 1. Ocena planu

Kierunek TheGreatPlan/TheGreaterPlan jest trafny: Sandbox, MP/Traversal First, Material Field, organiczna makrotopologia, izolacja v2, regeneracja jako epoka. Główna wada nie polega na złej wizji, lecz na zbyt dużym odstępie między deklaracją kontraktu a próbą jego najtrudniejszego sprzężenia.

Trzy zmiany o największej wartości:
1. Zamknąć odpowiedzialność fizyki i wykonalność AST/networking w GP-020, zamiast odkładać je do późniejszych systemów.
2. Dostarczyć wspólny cienki wycinek GP-030–050 z transakcją kolizji/traversal/sieci/zapisu. Szczegółowe funkcje mogą być odbierane osobno.
3. Projektować interfejsy persist/stream/regen/matter wcześnie, implementować tylko ich minimalny dowód. GP-150 nie może być pierwszym testem skali, GP-130 pierwszą rozmową o progresji, GP-090 pierwszym testem crash recovery.

## 2. Etapy i rzeczywiste zależności

| Etap | Zachować / zmienić zakres | Minimalny wynik i warunek przejścia |
|---|---|---|
| GP-000 | Zachować ACCEPTED_WITH_LIMITATIONS DEC-014. Nie naprawiać całego v2 dla zielonego baseline. | Rejestr znanych usterek jest wejściem do nowych testów, nie długiem blokującym wszystkie etapy. |
| GP-010 | Zachować DEC-016 i FIX-001. Nie odtwarzać wielkiej kampanii. | W kolejnych zmianach domykać potrzebne reset/lifecycle i izolację; istniejące FAIL nie stają się PASS. |
| GP-020 | Wybór Box2D + jeden właściciel, domain coordinator, bounded motor, native AST compatibility. | Physics §5–7; identyczne ticki w MP, realny Pendulum i planar ragdoll/recovery viability. Ograniczenia jawne; bez etapu „wszystkie możliwe liny”. |
| GP-030 | Field, adres, registry, chunk lifecycle, podstawowy render Rain World. Dodać od początku wersje i transakcję. | Foundation F-1/F-2; pomiary pamięci/contour dla kandydackiej rozdzielczości. |
| GP-040 | Adapter danych do istniejącego AST, valid handles i capability profile. | Rzeczywisty ruch/akcja oraz utrata uchwytu w F-3/F-4; bez per-edge Actor. |
| GP-050 | Destrukcja, spójna kolizja i minimalny protokół + trwałość. | F-3–F-6: seam, resync, late join, crash, brak duplikacji. Nie pełna chemia. |
| GP-060 | Macrograph, portale, biome config i lokalne rzeźbienie. | World §2: przechodniość według zdolności, różne seedy, styl; nie noise-only. |
| GP-070 | Scheduler/AOI, oddalone grupy, domeny fizyki, memory pressure. | Dwaj gracze osobno i razem, transfer body/joint, bounded backlog. Zależny od minimalnego field/protocol, nie wszystkich biomów. |
| GP-080 | Abyss i nawigacja makro. | Dalekie koordynaty bez strat precyzji, stały koszt dostępu lokalnego, portale niezależne od kolejności. |
| GP-090 | Regeneracja i claims. Schemat epok już w GP-030/050. | World §4–5, wybrana polityka produktu, próby crash/incoming player/loot. |
| GP-100 | Piasek + odłączone bryły jako dwa moduły wspólnego ledgeru. | Matter §2–3, masa/inertia/pęd, seam i UNKNOWN; bounded bodies/contacts. |
| GP-110 | Woda/płyny z konserwatywnym transportem, wypieraniem i wybranym ciśnieniem. | Matter §4: naczynia połączone, zamknięcie, body, MP. Prototyp modelu możliwy wcześniej niż pełne GP-100. |
| GP-120 | Ciepło, spalanie, dym, reakcje z budżetami. | Matter §5: energia/masa, jedna reakcja end-to-end, potem rozszerzanie tabel. |
| GP-130 | Całkowicie nowy system POI v3 od podstaw, konstrukcje, progresja. Kontrakty unikalnych nagród i zdolności powstają wcześniej. | Ledger nagród, niszczalność struktur, migracja/regen, walidacja dojścia i ratunku. |
| GP-140 | Rozbudowa zawartości i oprawy. Nie odraczać pierwszego stylu do tego etapu. | Dekoracja oddzielona od gameplayu; czytelność materiałów i zagrożeń; authoring bez source-code per biome. |
| GP-150 | Testy skali/release candidate jako rozszerzenie istniejących testów. | Długie sesje, różne AOI, pamięć/fragmentacja, utrata sieci/reconnect, save recovery, budżety ustalone wcześniej. |
| GP-160 | Opcjonalna integracja produkcyjna tylko na decyzję użytkownika. | Odtwarzalny rollback wydania, migracja kopii testowych zapisów, routing v2/v3, packaged build i rzeczywista regresja. |

## 3. Zależności, których nie należy pomylić

GP-020 minimalny runtime → GP-030/040/050 wspólny wycinek → GP-060 i GP-070 → GP-080.
Epoki/persist z GP-050 + streaming/protection rules → GP-090.
Field/transactions + fizyka → GP-100; field/flux contract → próbny GP-110; stabilne fazy/energia → GP-120.
Progresja i unikalny loot mają kontrakty przy GP-050/060/090, choć pełna zawartość jest GP-130.
GP-140 i testy kosztu rozwijają się przekrojowo. Nie ma powodu blokować wyglądu prototypu do gotowości ognia.

Każdy etap dostarcza działający pionowy fragment, nie wyłącznie uniwersalne interfejsy. Żaden wcześniejszy etap nie ma obowiązku implementować całego późniejszego systemu dla samej abstrakcji. Potrzebny stub kontraktu ma jawne ograniczenia i przynajmniej jeden test granicy.

## 4. GP-130–160 — najdroższe ryzyka

Nowy system POI v3 zastępuje docelowo stary POI Kit, z możliwością reużycia assetów i mechanik AST. POI authoring powinno składać dane i features, nie hardcode pozycji w wielkim świecie. Konstrukcja jest niszczalnym stanem/zespołem bodies z tym samym ledgerem i ochroną co teren. Ochrona przed regeneracją nie oznacza odporności na obrażenia. Quest nie może przechowywać surowego Actor pointer jako trwałego celu; EntityId/semantic target i reguła utraty celu.

Progresja odblokowuje zdolności poruszania przed destrukcją. Ratunek po softlocku wymaga decyzji projektu; nie udawać matematycznej gwarancji dowolnie zniszczonego świata. Dowolność budowania może kolidować z budżetem claims i liczby kontaktów — mierzyć wcześniej.

Rendering: ta sama sylwetka kolizji dla gameplayu, Y/paralaksa bez oszustwa głębi. LOD dekoracji, pooling efektów i batchowanie meshy są niezależne od autorytetu materii. Asset streaming nie zatrzymuje ticku fizyki. Materiał nieczytelny wizualnie jest problemem funkcjonalnym, nawet przy dobrym FPS.

Release: pin engine/dependencies, dane migracji, obsługa disconnect, budżet zapisów i ścieżka odzyskania. Aktualizacja UE nie jest „optymalizacją za darmo”. GP-160 nie jest zgodą na nadpisanie oryginalnego projektu ani użycie produkcyjnego save jako testu.
