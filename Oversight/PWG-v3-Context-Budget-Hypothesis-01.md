# PWG v3: budżet kontekstu rozmów, hipoteza robocza nr 1

**Data:** 2026-12-03  
**Status:** pierwsza hipoteza teoretyczna oparta na obserwacjach. Nie jest limitem platformy ani wiążącą regułą projektu. Nie zmienia AGENTS.md, zasad 15 minut na odpowiedź ani uprawnień Testera.

## Proponowany próg dla integratora D

- **Po 6. turze:** sprawdzić, czy agent nadal poprawnie rozpoznaje aktualny checkpoint, odebrane testy, następny krok i właściciela pracy. Przygotować krótki handoff.
- **Po 7.–8. turze:** planować przekazanie na najbliższym bezpiecznym checkpoincie, zanim rozpocznie się kolejny ciężki pakiet. **8 tur to proponowana górna granica planowania**, nie gwarancja bezpiecznej pracy.
- **Po 4.–5. turze:** sprawdzić kontekst wcześniej, jeśli tury były obciążone obszernymi logami, wieloma raportami lub równoległymi pakietami. Nie przerywać aktywnego testu wyłącznie z powodu liczby tur.
- Przy myleniu ostatniego zatwierdzonego SHA, powtarzaniu odebranego testu, gubieniu aktualnego zakresu lub jawnej informacji o maksymalnej długości rozmowy rozważyć wcześniejsze przekazanie. Krótka odpowiedź, nieudany test i limit 15 minut na odpowiedź nie świadczą same o przeciążeniu.

## Obserwacje historyczne

Przegląd objął 46 odnalezionych rozmów wykonawców, testerów i dyrygentów. Główna próba obejmuje linię D. D3 oraz D6 wykluczono z wyznaczania progu, ponieważ ich wcześniejsza wymiana wynikała z problemów z prowadzeniem pracy, a nie z potwierdzonego limitu rozmowy.

| Rozmowa | Tury | Commity | Zmienione pliki Markdown | Przebiegi CI przywołane w checkpointach | Powód zakończenia lub przekazania |
|---|---:|---:|---:|---:|---|
| Pierwszy D | 12 | 34 | 20 | 1 | Przekazanie po częściowym odbiorze multiplayer |
| D2 | 15 | 24 | 15 | 8 | Przekazanie z powodu narastającego kontekstu |
| D4 | 24 | 96 | 25 | 22 | Limit rozmowy potwierdzony w przejęciu D5 |
| D5 | 15 | 157 | 15 | 20 | Zapobiegawcze przekazanie po CP30; brak dowodu twardego limitu |
| D7 | 9 | 66 | 16 | 46 | Limit rozmowy zgłoszony i odnotowany w handoffie; niezależnie odebrany zakres offline |
| D8 | 12 | 112 | 16 | 31 | Zapobiegawcze przekazanie; brak zmierzonego limitu |
| D9 | 13 | 50 | 21 | 29 | Komunikat o maksymalnej długości po dostarczeniu CP110 |

Jedna tura to wiadomość użytkownika z odpowiedzią, łącznie z pierwszym przydziałem. Commity i pliki liczono między udokumentowanymi punktami przejęcia na gałęzi; mogą obejmować historię integracji i dziedziczone zmiany. Przebiegi CI to unikalne identyfikatory przywołane w dokumentach checkpointów, nie pełna telemetria użycia GitHuba. Liczby nie są liczbą zadań, wywołań narzędzi, tokenów ani odsetkiem zajętego kontekstu. Numer checkpointu może być dziedziczony.

D7 osiągnął limit po 9 turach, mimo że sześć poleceń brzmiało wyłącznie „Kontynuuj”. D9 nadal dostarczył użyteczną poprawkę i przekazał zmienioną próbę H03 do Testera w ostatniej turze. D5 wcześniej dostarczył pakiety J2/J3 oraz przygotował odbiór ponownego dołączenia. To nie daje jednej granicy spadku jakości. Tester 02 miał zgłoszony limit po 18 turach, a pierwotni PENDULUM i RIG zostali zapobiegawczo wymienieni po 19 turach. Ich wyników nie należy stosować jako progu dla integratora D.

## Co zweryfikować w kolejnych przypadkach

Przy przekazaniu zanotować rolę, liczbę tur, rzeczywisty powód przejęcia, ostatni zweryfikowany checkpoint, istotne dostawy i sygnały utraty ciągłości. Osobno klasyfikować twardy limit rozmowy, wcześniejsze przekazanie, awarię narzędzia i problem wykonawczy. Weryfikować próg po zebraniu kolejnych porównywalnych przypadków, nie na podstawie pojedynczej krótkiej odpowiedzi. Sugerowany handoff: ostatni SHA i wynik, co już odebrano, czego nie powtarzać, stan testów i jeden konkretny następny krok.

## Źródła w repozytorium

- [D2: końcowy handoff](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/6be6e9509689503255457e8617e3198c31116d1c/Docs/Stages/GP-020/Tasks/GP-020-D/Decision04-D2-FinalHandoff.md)
- [Przejęcie po D4](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/main/Docs/Stages/GP-020/Coordination/GP022-D5-Handoff.md)
- [DEC-010: przekazanie D5](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/main/Docs/Stages/GP-020/Coordination/GP023-DEC-010-D6Handoff.md)
- [DEC-013: przyczyna wymiany D6](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/main/Docs/Stages/GP-020/Coordination/GP023-DEC-013-D7ExecutionContract.md)
- [DEC-020: limit i odbiór D7](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/main/Docs/Stages/GP-020/Coordination/GP023-DEC-020-D8Handoff.md)
- [DEC-024: zapobiegawcza sukcesja wykonawców](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/c58a320d0f46ad8862171fadc94d030b2af10fa2/Docs/Stages/GP-020/Coordination/GP024-DEC-024-ExecutorSuccession.md)
- [D9: CP110](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/b339b9e0cc23fa855f8ab8bd140daa6ebba8e9fc)
