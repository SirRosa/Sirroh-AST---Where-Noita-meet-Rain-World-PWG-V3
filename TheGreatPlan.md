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
