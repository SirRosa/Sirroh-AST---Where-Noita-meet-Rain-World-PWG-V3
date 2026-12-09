# ASTRA — autorytet architektoniczny PWG v3

Wersja 1, 2026-11-30. Ustanowiona na bezpośrednie zlecenie użytkownika. Architektura docelowa, **nie deklaracja jej implementacji ani odbioru GP-020**. Baza audytu: `8bcec8956e80c1742c31153611d8794c55e1e4ac`; uwzględniono niezintegrowane gałęzie wskazane w [Evidence](Docs/Architecture/ASTRA/Evidence.md).

## 1. Autorytet i zmiany — WIĄŻĄCE

1. Bezpośrednie decyzje i wymagania użytkownika.

**Decyzja użytkownika 2026-12-09 — GP-130:** zbudować całkowicie nowy system POI v3 od podstaw, nie przebudowywać starego POI Kit. Istniejące assety i mechaniki AST można reużyć; zachować kompatybilność legacy do GP-170.
2. **ASTRA.md oraz wskazane niżej wiążące dokumenty i sekcje** — ten sam poziom autorytetu.
3. TheGreaterPlan.md oraz TheGreatPlan.md.
4. Plany etapów i decyzje Dyrygentów.
5. Decyzje implementacyjne wykonawców.

Decyzje architektoniczne ASTRA mają pierwszeństwo przed sprzecznym starszym planem. Nie znoszą ochrony danych, zasad współdzielenia komputera, izolacji v2, kontroli zakresu ani wymaganych zgód operacyjnych. Publikacja nie uruchamia wstrzymanych prac. GP-020 pozostaje wstrzymany zgodnie z poleceniem użytkownika.

Agent czyta ten plik przed zadaniem, wybiera właściwe moduły z tabeli i stosuje wszystkie dotyczące zadania decyzje. **Nie czyta całego katalogu przy każdym zadaniu.** Nie zmienia, nie ignoruje ani nie reinterpretuje wiążących decyzji, również przez zmianę dokumentu tematycznego. Jedynie użytkownik zatwierdza odstępstwo lub zmianę.

Dowód błędu/sprzeczności: zapisz ID decyzji, przypięty kod/wersję, minimalny przypadek, skutek, możliwe rozwiązania; przekaż użytkownikowi. Wstrzymaj tylko zależną część, kontynuuj bezpieczną pracę niezależną. Nie wdrażaj obejścia łamiącego decyzję. Przy sprzeczności dwóch norm ASTRA nie wybieraj samodzielnie wygodniejszej. ID pozostaje trwałe; zatwierdzona zmiana otrzymuje rewizję, powód i odnośnik do decyzji użytkownika.

## 2. Rdzeń — WIĄŻĄCE

Pełny rejestr: [Decisions.md](Docs/Architecture/ASTRA/Decisions.md). Skrót służy nawigacji, nie zastępuje treści decyzji.

| ID | Reguła |
|---|---|
| A-001 | Jeden właściciel każdego stanu i stopnia swobody; AST zachowuje semantykę mechanik. |
| A-002 | Box2D jako docelowy solver oddziałującej fizyki 2D; K zachowuje rolę zapytań, nie drugiej dynamiki. |
| A-003 | Jeden zegar i koordynator domeny; skończony napęd i jawne przekazanie własności. |
| A-004 | Autorytet serwera; spójna predykcja domeny, wersjonowana historia i idempotentne zdarzenia. |
| A-005 | Całkowitoliczbowy adres świata; lokalne współrzędne fizyki; stabilna tożsamość. |
| A-006 | Material Field źródłem prawdy; atomowe rewizje materii, kolizji i traversal. |
| A-007 | Zadania na niemutowalnych danych, kontrola zależności i ograniczone kolejki. |
| A-008 | Wersjonowane snapshoty/delty; trwałe transakcje; brak cichej utraty i duplikacji. |
| A-009 | Topologia i możliwości AST ograniczają generację; brak aktora na uchwyt/komórkę. |
| A-010 | Regeneracja jako bezpieczna transakcja epoki, odrębna od odładowania. |
| A-011 | Jedna własność materii, zachowanie wielkości fizycznych i jawne źródła/ujścia. |
| A-012 | Budżet całej ścieżki i dowody przypięte do wersji; brak rozszerzania znaczenia PASS. |

## 3. Mapa czytania i zakres wiążący

**Wiążące są wyłącznie:** §1–3 tego pliku; wszystkie decyzje A-001–A-012 w Decisions.md; sekcje oznaczone **SPEC — WIĄŻĄCE** w Physics.md, Foundation.md, World.md i Matter.md. Ich autorytet wynika z tego pliku. Pozostałe analizy, algorytmy oznaczone jako zalecane, hipotezy, kandydackie parametry i oceny agentów są **informacyjne**, nawet gdy zawierają zdecydowane rekomendacje. Przykładowe liczby nie są zamrożonym budżetem produktu.

| Zadanie | Obowiązkowy minimalny odczyt po ASTRA.md |
|---|---|
| Każda implementacja | Decisions: dotyczące zadania ID; bieżące zasady operacyjne AGENTS/CONDUCTORS |
| GP-020, Mover, joints, ragdoll, sieć ruchu | [Physics](Docs/Architecture/ASTRA/Physics.md), A-001–004, A-012; Foundation §1 i §5 przy zmianie terenu/historii |
| GP-030–050, zapis, formaty, traversal, destrukcja | [Foundation](Docs/Architecture/ASTRA/Foundation.md), A-005–009, A-012; Physics §1–3 na granicy solvera |
| GP-060–090, generacja, streaming, Abyss, regeneracja | [World](Docs/Architecture/ASTRA/World.md), A-005–010, A-012; Foundation §1, §2, §5–6 |
| GP-100–120, piasek, bryły, płyny, reakcje | [Matter](Docs/Architecture/ASTRA/Matter.md), A-006–008, A-011–012; Foundation §2, §4–6; Physics §1–3 dla sił/brył |
| GP-130–160, planowanie etapów | właściwy wiersz [Roadmap](Docs/Architecture/ASTRA/Roadmap.md), A-008–012 i moduły dotkniętych kontraktów |
| Dyrygent, testy, AUTO/FIX-002 | [Workflow](Docs/Architecture/ASTRA/Workflow.md), A-012; właściwy wycinek [Risks](Docs/Architecture/ASTRA/Risks.md) |
| Audyt, uzasadnienie decyzji, ocena pracy | [Evidence](Docs/Architecture/ASTRA/Evidence.md), [Workflow](Docs/Architecture/ASTRA/Workflow.md); [References](Docs/Architecture/ASTRA/References.md) tylko według potrzeby |

Przydział pracy wskazuje ID decyzji i konkretne sekcje, nie kopiuje całych modułów. Zmiana przecinająca kontrakty wymaga odczytu obu stron interfejsu. Historyczny checkpoint audytu istnieje na gałęzi audytowej; nie jest źródłem norm.
