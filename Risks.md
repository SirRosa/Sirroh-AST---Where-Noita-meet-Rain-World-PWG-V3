# Risks — PWG v3

## RISK-001 — Powrót NP:131 wraz z rozbudową gry

**Status:** OPEN — do rozpatrzenia po zakończeniu GP-020. **Ryzyko:** wysokie bez systemowych zabezpieczeń (ocena jakościowa, nie wynik pomiarów przyszłych systemów).

NP:131 (NetworkPredictionService_Interpolate.inl:131) jest objawem naruszenia ciągłości synchronizacji sieciowej, a nie pojedynczą przyczyną. W GP-020 wykazano dwa mechanizmy: początkowy transfer J3 wyczerpał budżet sieciowy, powodując przerwę aktualizacji ruchu o 84 klatki; synchroniczne ładowanie zasobów postaci zatrzymywało przetwarzanie klienta na ok. 1,8 s. Poprawka SP ograniczyła jej zatrzymanie, ale ujawniła podobny problem w AP. Lokalna naprawa nie gwarantuje odporności na obciążenie przyszłych systemów.

Generowanie świata, destrukcja terenu, materiały i ciecze, AI, ekwipunek, animacje oraz inne mechaniki mogą ponownie wywołać podobne problemy, jeśli będą niezależnie zużywać współdzielone zasoby gry.

### Do rozpatrzenia po GP-020

- Wspólny budżet czasu klatki: dzielenie kosztownych operacji na części, bez blokowania aktywnej symulacji.
- Wspólny budżet sieciowy: priorytet i rezerwa dla krytycznej replikacji ruchu i fizyki; porcjowanie dużych transferów według rzeczywistego kosztu.
- Wspólna polityka ładowania zasobów: wcześniejsze przygotowanie lub ładowanie asynchroniczne, bez synchronicznych fallbacków blokujących aktywną symulację.
- Powtarzalny test obciążeniowy MP po integracji większych systemów: pomiar czasu klatek, przerw replikacji, długu sieciowego i poprawności ruchu; kontrolowane zachowanie przy przeciążeniu. Progi i budżety ustalić na podstawie pomiarów.
- Nie maskować problemu przez wyciszanie ensure, arbitralne powiększanie historii ani wymuszanie synchronizacji bez ustalenia przyczyny.

**Decyzja odroczona:** wpis informacyjny, nie nowa obowiązująca reguła AGENTS.md ani dodatkowy warunek odbioru GP-020. Po zakończeniu etapu ocenić rozwiązanie systemowe i ewentualnie wprowadzić standard dla kolejnych etapów.

**Dowody (stan raportów 2026-12-05):** [diagnoza transferu J3](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/f75e8e5668afc63ff4e90b1a4ec4b40056cada1e), [poprawka transferu](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/2155d6b7300ec82ac344b778e846e06b99012879), [kompilacja bez testu MP](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/04f4173f219d8693ab9c943497f682bacd62eeeb), [zatrzymanie SP](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/94d610f6cb696a94f9b9eecf2c646145e340d69c), [poprawka SP i zatrzymanie AP](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/2019c12ae35239b07249d13a8faa614d9e7bac31).
