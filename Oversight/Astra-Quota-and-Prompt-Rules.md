# Astra — korekta błędów Nadzorcy (2026-12-01)

## Błędy przy przydziale GP-040
- Narzuciłem 15-minutowy limit zakończenia odpowiedzi, mimo że Astra pracuje w Codexie. Przerwało to pracę zamiast jedynie utrwalić checkpoint.
- Nie rozróżniłem niezależnego środowiska Astry od wspólnych zasobów ReMCP. Astra czekała na zgody Dyrygentów GP-020/030 mimo braku rzeczywistej kolizji zasobów (zgodnie z informacją użytkownika).
- Nie zabezpieczyłem dostatecznie priorytetu najtrudniejszych problemów: T1 portable wykonano, lecz T2 native AST pozostało nierozwiązane na checkpoint 1e60162657a7a87b456c2076af5741c9ac2cf593. Nie znam dokładnego kosztu poszczególnych operacji. Użytkownik zgłosił wyczerpanie bieżącego okna 5h, odnowienie za 5h i 50% limitu tygodniowego.
- Odpowiedzialność za wadliwy prompt ponosi Nadzorca. Nie uznawać tej sytuacji za dowód niekompetencji Astry.

## Obowiązkowa checklista Nadzorcy przed kolejnym promptem Astry
1. Astra podlega użytkownikowi i jest nadrzędna względem Dyrygentów i wykonawców; może zmieniać wcześniejsze ustalenia Astry w zakresie autoryzowanym przez użytkownika. Nie potrzebuje ich zezwoleń na niezależną pracę.
2. Nie przenosić ograniczenia 15 minut z czatów ChatGPT do Codexu. Checkpoint/commit nie oznacza przerwania pracy, oczekiwania na "Kontynuuj" ani akceptacji pośredniej. Zabezpieczaj postęp po istotnej zmianie i przed ryzykiem utraty sesji. Zakończenie tylko przy ukończeniu, rzeczywistym blockerze wymagającym użytkownika lub limicie środowiska.
3. Nie wymagać zgód na UE/BUILD/HOST_MUTATION innych agentów w niezależnym środowisku Astry. Wyłącznie rzeczywista kolizja wspólnego zasobu wymaga bezpiecznej koordynacji; nadrzędność nie oznacza prawa do niszczenia cudzej pracy ani obchodzenia ochrony danych.
4. Najpierw najbardziej ryzykowny nierozstrzygnięty problem na ścieżce krytycznej; wykonalność native i istotne decyzje przed szerokim refaktorem, prostymi testami, raportami i mechanicznym rozszerzaniem. Plan wystarczający do handoffu, bez powtarzania audytów. Rutynowe prace dla zwykłych wykonawców. Jeśli zależność blokuje najtrudniejszą część, rozwiąż niezależne ryzyko, a nie czekaj bezczynnie.
5. Prompt minimalny: cel, konkretna granica, niezbędne odnośniki, wyjątkowe zasady Astry i kryterium wyniku. Nie kopiować znanej dokumentacji; selektywnie czytać kod i dowody. Przed wysłaniem sprawdzić sprzeczności z AGENTS/CONDUCTORS/planem i wyraźnie wskazać wyjątki dla Astry.
6. Limit traktować jako krytyczny zasób. Nie wydawać go na rutynową koordynację, ponowne czytanie, rozbudowane raporty lub zbędne powtórki. Nie zgadywać pozostałego limitu; korzystać z rzeczywistego odczytu, gdy dostępny, lub informacji użytkownika. Utrwalić zweryfikowany kod, decyzje i krótki handoff odpowiednio wcześnie.

Następny wartościowy cel GP-040 po wznowieniu: rozstrzygnąć rzeczywistą granicę AST/parkouru (T2) i wykonalność native hang/release lub mantle, z zachowaniem istniejących mechanik. Wykorzystać T1 i dotychczasowy plan; nie powtarzać zaakceptowanej pracy. To notatka Nadzorcy, nie przydział ani zmiana main.