# Bugs&Solutions.md — PWG v3

Żywy rejestr wiedzy technicznej, nie dziennik wszystkich poleceń. Celem jest niedopuszczenie do powtarzania rozpoznanych błędów i kosztownych ślepych uliczek.

## Statusy i zasady

- OPEN — odtworzony problem, bez potwierdzonego rozwiązania.
- INVESTIGATING — trwa diagnoza; przyczyny mogą być hipotezami.
- FIXED — wdrożone rozwiązanie potwierdzone odpowiednim testem, z dowodem.
- REGRESSION — powrót wcześniej naprawionego problemu; zachowaj poprzedni wpis.
- REFERENCE — historyczna wiedza spoza bieżącego PWG v3, do sprawdzenia przed użyciem.

Nie uznawaj udanej kompilacji za dowód poprawnego wyglądu lub gameplayu. Zapisuj również nieudane próby i powód ich odrzucenia. Aktualizuj istniejący wpis zamiast tworzyć duplikat. Przy powrocie błędu dopisz nową obserwację i wersję.

## Aktualne błędy PWG v3

Brak zarejestrowanych i zweryfikowanych błędów PWG v3 na moment utworzenia pliku (2026-11-28). Nie oznacza to braku błędów w grze. Kod i lokalny projekt nie zostały jeszcze zbadane w ramach tego repozytorium.

## Wiedza referencyjna z PWG v2 i narzędzi

Źródło: AGENTS.md z World & Sword, commit ccc413db2d58846c513d8045dbc4329bf3a320c4. Szczegóły historyczne zachowano w AGENTS.md w tym repozytorium. Poniższe wpisy nie są potwierdzeniem działania PWG v3.

| ID | Status | Problem i wniosek | Dowód historyczny / test zapobiegawczy |
|---|---|---|---|
| REF-001 | REFERENCE | Unreal może zakończyć proces z kodem 0 mimo nieudanego testu automatycznego. Sprawdzać faktyczne Result, liczbę testów i logi. | AGENTS.md, sekcje 5–6; kontrola Test Completed / Result |
| REF-002 | REFERENCE | Niespójne ścieżki UE powodowały mieszanie nagłówków. Sprawdzić EngineAssociation, UBT, ścieżki kompilatora i cache; nie usuwać całego projektu. | AGENTS.md, sekcja 5; kontrola logów buildu |
| REF-003 | REFERENCE | Render culling nie może wyłączać kolizji ani symulacji; ukrywanie całego komponentu może ukryć potrzebną geometrię. | World & Sword: 5d63687, 70e8598, d6276b2; test powierzchnia–podziemia–powierzchnia |
| REF-004 | REFERENCE | Zastępowanie właściwych obiektów parkour zwykłymi blokami prowadziło do softlocków. Chronić kontrakty traversal i interakcji. | World & Sword: fe1ee26; test przechodzenia pomieszczeń |
| REF-005 | REFERENCE | Test headless z -nullrhi nie potwierdza wyglądu. Wymagać rzeczywistych renderów i osobnej oceny wizualnej. | AGENTS.md, sekcje 5 i 8; render A/B z tym samym seedem i kamerą |

## Ryzyka wykryte w audycie statycznym (nie potwierdzone błędy PWG v3)

| ID | Status | Obserwacja / ryzyko | Następna weryfikacja |
|---|---|---|---|
| RISK-001 | REFERENCE | POIKitBlock tworzy 2–3 aktywne AST ParkourActor na blok AST, każdy z POIGripQuery; ParkourActor ma Construction Script z tworzeniem spline mesh. Nie skalować tego do naturalnego terenu per krawędź. | Lokalny POIKitBlock.cpp i eksport ParkourActor.json; porównanie liczby obiektów, czasu generacji i pamięci z data-driven traversal. |
| RISK-002 | REFERENCE | BPC_ParkourSystem używa trafień, LedgeActor, Get Spline i wielu ścieżek akcji; zmiana tylko Find Parkour Location może złamać pozostałe akcje. | Eksport Parkour-v22-graph.json; audyt wszystkich konsumentów, runtime i multiplayer. |
| RISK-003 | REFERENCE | Historyczne POI ruchome korzystają ze światowych warp targets i zatrzymywania fizyki; odłączona bryła wymaga osobnego kontraktu. | Source/Docs/POI_V21_TRAVERSAL.md; test uchwytu podczas ruchu i destrukcji. |

Szczegóły audytu i propozycja architektury: TheGreatPlan.md, sekcja 10. Nie są to zmierzone regresje wydajności ani naprawione błędy.

## Szablon nowego wpisu

### BUG-NNN — krótki tytuł

- Status / data / powiązany etap PLAN-NNN:
- Wersja, commit, seed, mapa i warunki odtworzenia (jeżeli dotyczą):
- Objaw i kroki reprodukcji:
- Oczekiwany rezultat:
- Dowody: log, zrzut, test, pomiar, ścieżka kodu:
- Hipotezy i sposób ich sprawdzenia:
- Potwierdzona przyczyna (lub nieustalona):
- Próby nieudane i powód odrzucenia:
- Rozwiązanie i dlaczego działa:
- Commit poprawki / checkpoint / backup:
- Test regresji, rzeczywisty wynik i pozostałe ograniczenia:
- Odbiór użytkownika (jeżeli wymagany):
