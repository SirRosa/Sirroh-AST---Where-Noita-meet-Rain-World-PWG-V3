# GP-040 i GP-050 — pakiet wykonawczy Astry

> **Aktualizacja GP-050, 2026-12-11:** obowiązuje [aktualny plan](GP-050-DetailedPlan.md), w szczególności D50-AUTH-DEV w §7 oraz karty §9–11. Użytkownik zatwierdził kontrolowane sesje Developer z lokalnymi grantami serwera. Produkcyjne auth NOT_IMPLEMENTED poza odbiorem 050; nie oczekiwać decyzji providera ani Steam/EOS. Wymagania rzeczywistego join/reconnect, jednej reservation i barrier pozostają. Historyczne instrukcje sprzeczne z tym zakresem są zastąpione. GP-040 jest już zaakceptowany w zakresie CP890/C22; poniższe stare zadania 040 nie stanowią nowego przydziału.


2026-12-07. Projekt: `D:/PWG`. Wynik lokalny, bez GitHuba/ReMCP. Użytkownik potwierdził zakończenie GP-030; nie otwieramy go ponownie. Zlecenie obejmuje architekturę, szczegółowe plany i przygotowanie kontynuacji, **nie deklarację ukończenia 040/050**.

## Czytanie minimalne

1. [HANDOFF.md](HANDOFF.md): stan dostawy, kompilacja, pierwszy krok.
2. Wykonawca 040: [GP-040-DetailedPlan.md](GP-040-DetailedPlan.md), tylko przydzielony pakiet i wskazana sekcja [Integration-Contracts.md](Integration-Contracts.md).
3. Wykonawca 050: [GP-050-DetailedPlan.md](GP-050-DetailedPlan.md), właściwy pakiet i wskazana sekcja kontraktów.
4. Tester: [Acceptance.md](Acceptance.md), wyłącznie wiersze dotknięte zmianą.
5. Źródła i ograniczenia dowodów: [Evidence/Source-Index.md](Evidence/Source-Index.md).

## Autorytet i zakres

Bezpośrednie wymagania użytkownika > ASTRA i ustanowione tutaj decyzje > stare plany. Niniejsze plany są rewizją wykonawczą poprzedniego planu 040. Decyzje **R40-01…R40-07**, **R50-01…R50-09** oraz sekcje oznaczone **KONTRAKT** są wiążącymi rozstrzygnięciami dla tych etapów. Nazwy proponowanych nowych typów oznaczają projekt interfejsu, nie istniejący kod.

Zachowane A-001…009, A-012. Stare zapisy o aktywnym GP-020/030, koniecznych zgodach Dyrygenta, ReMCP i zatrzymaniu po 15 minutach nie dotyczą tej kontynuacji. Ochrona assetów, zapisów, istniejących mechanik AST i rzeczywistych współdzielonych zasobów nadal obowiązuje. Upoważnienie do przygotowania 050 nie oznacza wdrożenia zewnętrznej usługi uwierzytelniającej.

Nie powstaje drugi solver, zegar domeny, historia terenu, framework zapisu ani drugi system parkouru. Zależności przenosi się deltam­i; nie zastępuje się aktualnego modułu GP-030 starą gałęzią 040.

## Najważniejsze rozstrzygnięcia

- 040: odzyskać prawdziwy wybór AST jako komendę, a nie odtwarzać graf z timerami/RPC w rollbacku. Stan akcji należy do istniejącej domeny; animacja jest końcową projekcją tego stanu.
- 040: jeden właściciel napędu; grip i ruch względem podpory mają skończony budżet impulsu oraz reakcję na ruchomą podporę. Kontynuacja niezmienionego fragmentu krawędzi wymaga jawnego dowodu, nie nearest-edge.
- 050: wejściem jest intencja narzędzia; klient nie dostarcza kanonicznej listy zmian. Obecny J1/J3/F5 pozostaje rdzeniem commit/transport/zapisu.
- 050: ustalona baza + uporządkowany ogon transakcji + końcowy checkpoint domeny rozwiązują dołączenie bez zatrzymywania hosta przez cały transfer. Pole, topologia, roster i czas NP muszą mieć wspólny punkt aktywacji.
- 050: reconnect starego gracza i pierwsze dołączenie nowego gracza są odrębnymi uprawnieniami. Obecny `SessionReconnectCapability` nie implementuje drugiego przypadku.
- 050: odtworzenie terenu po restarcie nie odtwarza starej osi NP. Nowa sesja używa nowego domain epoch; epoka regionu i trwałe rewizje terenu pozostają zachowane.

Dokumenty są dostatecznie szczegółowe do implementacji bez kolejnego audytu. Jeśli konkretny symbol zmienił się po tym pakiecie, sprawdzić jego obecny kontrakt i dostosować adapter, zamiast przepisywać właściciela.
