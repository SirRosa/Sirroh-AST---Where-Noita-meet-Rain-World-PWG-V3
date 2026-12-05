# OBS-01 — wynik pierwszej próby wykonawców

**Werdykt:** oba wykonania spełniły kryteria krótkiej analizy zakończonych logów. Wynik nie uzasadnia przeniesienia stałych ról ani wniosków o mocy modelu i limitach.

Wykonawca wewnętrzny i ChatGPT z widocznym ustawieniem „Wysoki” otrzymali ten sam pakiet danych z historycznej próby PWG, bez wyniku drugiego wykonawcy. Nie uruchomiono gry i nie zmieniono kodu. Punktem odniesienia był [raport dwóch śladów](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/f75e8e5668afc63ff4e90b1a4ec4b40056cada1e).

| Kryterium | Wewnętrzny | ChatGPT Wysoki |
|---|---:|---:|
| Przyczyna | 2 | 2 |
| Dowody | 2 | 2 |
| Granice wniosku | 2 | 2 |
| Następny krok | 2 | 2 |
| Razem, ocena robocza | **8/8** | **8/8** |

Oba odróżniły brak wysyłki po stronie hosta od utraty już wysłanych pakietów, rozpoznały zależność między początkowym transferem i luką w replikacji, nie ogłosiły nadpisania bufora bez dowodu i zaproponowały sprawdzenie obu śladów. Wewnętrzny wykonawca dodatkowo wyjaśnił, czemu szybki ACK nie wyklucza zatoru. Wysoki dokładniej wyizolował zmianę: dawkowanie TX1/Cutover jako jedyna zmienna testowa. Ocena robocza nie jest niezależnym lub powtarzalnym benchmarkiem.

Wewnętrzne doręczenie odbyło się bez otwierania osobnego czatu. Drugie ramię wymagało zwykłego zalogowanego interfejsu. Czas obu trybów nie jest porównywalny ze względu na dostęp do interfejsu i brak tego samego pomiaru narzędziowego; zużycie limitów: brak danych.

**Decyzja robocza:** używać wewnętrznych wykonawców do podobnych krótkich audytów i analiz logów, zachowując istniejący skład GP-020, formalny odbiór i wymaganie rzeczywistej próby w grze.
