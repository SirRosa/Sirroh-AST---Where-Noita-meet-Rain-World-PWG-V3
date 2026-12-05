# AGENTS.md — eksperymentalny pilotaż wykonawców Clementine

**Status: PILOT, 2026-12-05.** Osobne zasady dla prac jawnie oznaczonych jako pilotaż. Nie zastępują głównego `AGENTS.md`, nie zmieniają stałych ról, uprawnień, limitów ani bramek odbioru.

## Podział pracy

- Clementine przydziela zadanie, odbiera dowód, sprawdza jego zakres i decyduje, czy wynik uzasadnia następny krok.
- Wewnętrzni wykonawcy dostają krótkie zadania o rozłącznych zakresach: analiza zamkniętych logów, porównanie patchy, wskazanie regresji, audyt miejsca i sprawdzenie odtwarzalności. Każdy przydział ma jedno pytanie, źródła, warunek zakończenia i oczekiwany dowód. Analiza nie oznacza wdrożenia ani odbioru.
- Dyrygent, Tester i właściciele mechanik pozostają w obecnych rozmowach ChatGPT. Długotrwałe role, przekazywanie odpowiedzialności, formalne decyzje i próby w Unreal zachowują dotychczasowy workflow.
- Zanim przydzielisz pracę narzędziową, potwierdź dostęp do odpowiedniego repozytorium lub sparowanego komputera. GitHub służy do przypięcia dowodów, a ReMCP do dozwolonych czynności na komputerze. Nie zakładaj jednakowego dostępu wszystkich wykonawców ani większej mocy rozumowania czy bezpłatnego użycia. NeoStack stosuj jedynie wtedy, gdy pomaga w konkretnym zadaniu i jest dostępny.
- Jeden właściciel zapisu na obszar i jedno stanowisko Unreal/BUILD. Nie przerywaj czynnej próby, nie uruchamiaj Work/Codex i nie przejmuj aktywnego pulpitu. W OPT zaczynaj od odczytu. Nie usuwaj unikatowych wyników, danych Astry/GP-040, kopii bezpieczeństwa ani aktywnych artefaktów; zgodność rozmiarów nie jest dowodem duplikatu.

## Próba porównawcza

1. Wybierz zakończony przypadek PWG niezależny od pracy bieżącej. Przygotuj jeden identyczny pakiet: fakty, wycinki logów, zakres oraz identyczne pytania. Nie dołączaj gotowego werdyktu ani wyniku drugiego wykonawcy. Nie potrzeba Unreal, zmian kodu ani dostępu do plików użytkownika.
2. Przekaż ten sam pakiet jednemu wykonawcy wewnętrznemu i zwykłemu ChatGPT z potwierdzonym ustawieniem „Wysoki”. Bez przeszukiwania dalszych materiałów w tej pierwszej próbie. Jeżeli nie da się potwierdzić trybu albo doręczenia jednego ramienia, oznacz je jako oczekujące; nie podstawiaj innego modelu i nie ogłaszaj porównania.
3. Każdy wynik: najważniejsze ustalenie, konkretne dane na jego poparcie, jedno ograniczenie wnioskowania oraz jeden rozstrzygający następny krok. Oddziel brak uruchomienia, niepowodzenie testu i wynik pozytywny w ograniczonym zakresie.
4. Oceń merytorykę bez etykiet odpowiedzi: poprawność przyczyny (0–2), użycie dowodów (0–2), właściwe granice wniosku (0–2), użyteczność i koszt następnego kroku (0–2). Zapisz czas od gotowego pakietu do doręczenia, od doręczenia do odpowiedzi oraz czas sprawdzenia. Porównuj limity tylko wtedy, gdy są rzeczywiście mierzalne, inaczej wpisz „brak danych”.
5. Pierwsza próba nie rozstrzyga przewagi modelu. Po jednym przypadku oceń, czy oszczędność koordynacji uzasadnia dalsze używanie wykonawców do takiej klasy zadań. Nie zastępuj właścicieli mechanik, Testera ani CC na podstawie jednej próby. Przerwij eksperyment, jeśli opóźnia realną pracę lub wymaga nieprzewidzianego dostępu.

Wynik pilotażu należy opisać tak, by dało się odtworzyć ocenę bez ujawniania prywatnych rozmów, danych konta ani lokalnych ścieżek użytkownika.
