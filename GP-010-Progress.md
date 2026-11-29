# GP-010 — Progress
2026-11-29 | PLANNED / pierwsze delegacje READY. GP-000 ACCEPTED_WITH_LIMITATIONS DEC-014. Baseline 20261128-GP000A-01 / ca14293490b0e331a1e52a6b321c9ac983123d85 / UE 5.8.1 CL 56057345. Plan: GP-010-DetailedPlan.md. Wejściowy main 227adc68df224614899944ea7890519044008c44.
| ID | Status | Własność / następny krok |
|---|---|---|
| A | READY | fundament opt-in, mapa/GM, fixture, izolacja; pierwszy slot UE |
| B1 | READY | harness offline, repo-only; bez slotu |
| C | WAITING | A verified, B1 contract |
| D | WAITING | A verified, C identity contract; slot po C |
| F | WAITING | A verified, C/D contracts; slot po D |
| E/B2 | WAITING | integracja wszystkich zakresów; real harness + macierz |
| G | WAITING | niezależna kontrola po E |
Slot lokalnego UE: zarezerwowany A po preflight; obecnie brak potwierdzenia aktualnej sesji/procesów. B1 nie uruchamia UE ani nie steruje lokalnym pulpitem. Następny właściciel wyłącznie po raporcie zwolnienia i decyzji Dyrygenta.
## Decyzje i ryzyka
DEC-013 backup nietykalny; DEC-014 nie naprawiamy osobno v2. BUG-GP000-01 P0: crash po join, hipoteza null PromptPawn :1062 -> C; BUG-E1-02 P0: 16 błędów save, cave position reload FAIL -> D. RISK-004/005 izolacja i singletony -> A/C/D/E; RISK-001/002/003 traversal -> C scoped i przyszłe GP-020/040. E2 fizyczna izolacja PASS scoped, nie logiczna. Known path drift U+2014 identyczny SHA, nie naprawiać samowolnie. Licencje przed redystrybucją.
Propozycje organizacyjne Dyrygenta: A+B1 równolegle; odrębne C, D, F, E, G; 3x60 s pomiary, 60 FPS jako orientacja, nie budżet D-10; tymczasowy adapter X/Z bez wyboru solvera; granice i ownership w planie. Shared code wymaga uzgodnienia; nie ma takiej zgody ani wniosku na starcie.
## Weryfikacja i raporty
Sprawdzono rzeczywisty ref main, dokumenty nadrzędne i DEC-013/014. GP-000 nie powtarzano. Nie wykonano lokalnego preflight, build, gameplay ani zmian projektu w ramach planowania. Bramka T01–T10: NOT_RUN. Testy użytkownika: brak. Wyniki, decyzje i linki do dowodów dopisywać po raportach. Nie rozpoczęto GP-020.
