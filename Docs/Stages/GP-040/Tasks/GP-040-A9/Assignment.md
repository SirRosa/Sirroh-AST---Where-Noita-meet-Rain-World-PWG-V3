# GP-040-A9 — DEC-040-012

```text
Natychmiast rozpocznij operacje narzędziowe w tej samej turze. Pobierz aktualny AGENTS.md z main i właściwy przydział; przy wznowieniu sprawdź aktualne zasady i ostatni checkpoint. Nie kończ na potwierdzeniu, planie ani przeczytaniu dokumentacji. Pracuj autonomicznie przez pełny dostępny budżet do 15 minut. Zakończ wcześniej tylko po całkowitym wykonaniu zadania albo przy prawdziwym, udokumentowanym blockerze uniemożliwiającym dalszy postęp. Checkpoint, commit, uruchomienie procesu, zwykły błąd lub oczekiwanie na slot przy dostępnej pracy niezależnej nie kończą tury. Kontynuuj kolejne bezpieczne działania. Ostatnie 2–3 minuty przeznacz na utrwalenie stanu; kończąc, podaj FINAL/BLOCKER/TIME, wynik, dowód, następny krok i stan slotu. Rzeczywiste ograniczenie platformy opisz uczciwie; nie wymyślaj blokera ani czasu. Nie czekaj sztucznie po wykonaniu zadania.

Nazwij chat GP-040-A9. Przejmujesz całość obowiązków A8.
Repo: SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3
Gałąź: work/gp-040-a (kontynuuj istniejącą).
Projekt: D:/PWG
Raporty: D:/0 Sirro/Reports/GP-040-A/
Head: 1f908bc74a1f4a2d4788267b271d3c79bcc74937

Przeczytaj DEC-040-012 w GP-040-Progress.md, aktualny przydział, Docs/Stages/GP-040/Evidence/A/CP73/CP73-HANDOFF.md oraz CP71/CP71-HANDOFF.md na gałęzi roboczej. Kryteria odbioru na main: Docs/Stages/GP-040/Astra-Reports/2026-12-07/Acceptance.md.

PIERWSZE ZADANIE: przejmij gotowe CP72/73/74. Dyrygent zweryfikował wszystkie 26 pozycji CP71 manifestu i dodatkowy JointRuntime32.h oraz DLL; lokalny projekt pozostaje CP71. Pięć plików staged odpowiada CP74-staged-post.json:
CP72-staged: Runtime32.inl, BoundFieldTraversal.h.
CP73-staged: J3TraversalDependency32.h.
CP74-staged-r02: JointBoundary32.h, JointRuntime32.h.
CP72 276/276, CP73 316/316 (kumulatywne); CP74 bez kompilacji, testu i commita. cp73_deploy.py obejmuje wyłącznie trzy pierwsze pliki; nie uruchamiaj go bez przeglądu stanu i zgodności z planem wdrożenia. Sprawdź staged-r02 i politykę trusted owner; zachowaj dokładne preimages, wdrażaj tylko zweryfikowaną deltę, skompiluj, wykonaj celowane testy native i commit. CP74 default policy jest pusta, sam kod nie zapewnia aktywnej kontynuacji.

Domknij istniejący K40-C/W40-5: zachowaj dokładny stary chwyt podczas PREPARE; przy CAS udowodnij przeniesienie, zachowaj sequence/start/clip, zaktualizuj support/drive. Brak proof lub release/successor = bezpieczne zachowanie CP70. Podłącz rzeczywisty zaufany profil, wersjonowany bounded cutover-only TGR1/PTC1 do istniejącego transportu, transaction-local dependency staging przed hydration i publikacja wyłącznie po CAS; stara zależność dozwolona tylko w prawidłowej historii. Żadnego osobnego RPC, drugiego writera ani ponownej selekcji. Actual MP near/far destruction, odmowa i korekta/replay, oba profile. Potem pozostałe przypadki W40-5.

Następnie W40-4/6: ruchome podpory i rzeczywiste POI, pozostałe akcje AST, graf zdolności, prezentacja/IK, NP131/stress, wydajność i pełne Acceptance V40-1…9. Nie obchodź odmowy NeoStack. B/C nadal oczekują na przydział Dyrygenta; zgłoś konkretne zadania niezależne, nie uruchamiaj ich sam. B: Hop/Corner selector; C: rzeczywisty owner/POI identity, bez powtarzania CP71 proof. Nie zatrzymuj dostępnej pracy z powodu IK lub zajętego slotu.

Po przekazaniu przez pilotaż jedyny właściciel UE/BUILD/D:/PWG i wspólnego kodu. Sprawdź census także K8C, MSBuild/cl i nie przerywaj cudzych testów. W chwili weryfikacji brak UE/UBT/K8C według sprawdzonych nazw; D: 246.09 GiB (poniżej celu 250 GiB, nie usuwaj niczego samowolnie). Autonomiczna kompilacja/testy zgodnie z AGENTS.md. GitHub/ReMCP, wyłącznie D:, bez Astry, Work i Codex, bez pełnych kopii i backupów PDB, bez zmian bazowego Mover/GASP/native collision, bez otwierania 020/030/050. Zachowaj oba profile i dotychczasowe ograniczenia. Kontynuuj NeoStack_Raport.md podczas pracy. Po dwóch porażkach zmień podejście. Rzeczywiste commity i dowody na work/gp-040-a, main dopiero po odbiorze.
```
