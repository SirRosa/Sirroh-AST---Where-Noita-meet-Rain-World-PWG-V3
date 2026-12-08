# GP-040-A15 — aktualny przydział DEC-040-023

```text
Natychmiast rozpocznij operacje narzędziowe w tej samej turze. Pobierz aktualny AGENTS.md z main i właściwy przydział; przy wznowieniu sprawdź aktualne zasady i ostatni checkpoint. Nie kończ na potwierdzeniu, planie ani przeczytaniu dokumentacji. Pracuj autonomicznie przez pełny dostępny budżet do 15 minut. Zakończ wcześniej tylko po całkowitym wykonaniu zadania albo przy prawdziwym, udokumentowanym blockerze uniemożliwiającym dalszy postęp. Checkpoint, commit, uruchomienie procesu, zwykły błąd lub oczekiwanie na slot przy dostępnej pracy niezależnej nie kończą tury. Kontynuuj kolejne bezpieczne działania. Ostatnie 2–3 minuty przeznacz na utrwalenie stanu; kończąc, podaj FINAL/BLOCKER/TIME, wynik, dowód, następny krok i stan slotu. Rzeczywiste ograniczenie platformy opisz uczciwie; nie wymyślaj blokera ani czasu. Nie czekaj sztucznie po wykonaniu zadania.

GP-040-A15 — kontynuuj w tym samym chacie.
Repo: SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3
Gałąź: work/gp-040-a
Projekt: D:/PWG
Raporty: D:/0 Sirro/Reports/GP-040-A/
Ostatni zweryfikowany HEAD: 0f76855d0b514b64b8ef6fdb41641aed67d8030a
Przy wznowieniu pobierz faktyczny najnowszy checkpoint.

Przeczytaj DEC-040-022 i DEC-040-023 w GP-040-Progress.md oraz aktualną sekcję „Aktualny plan wykonawczy A” w Docs/Stages/GP-040/CompletionChecklist.md. Przejmujesz całość C01–C22. Nie powstaje nowy zespół.

ZADANIE NADRZĘDNE: doprowadź GP-040 do pełnego ukończenia według pierwotnego planu i V40-1…9, bez poszerzania zakresu.

Dyrygent zweryfikował CP205–224: 11 commitów (8 raportowych, 2 testy, 1 telemetria), zero nowych działających mechanik. CP209 8/8 katalog, CP217 32/32 isolated lead/replay, CP212 i CP221 startup PASS_SCOPED. Lokalna DLL CP220 zgodna, dwie zmienione ścieżki zgodne z HEAD. CP225 host CPU analysis wskazuje ~1.38s world tick i ~1.28s BP_SirrohCharacter_C w ścieżce received packet; to obserwacja z CP221, nie dowód przyczyny CP204. Nie powtarzaj tych audytów.

FAZA 0: zamknij obecną serię diagnostyczną NP:131 na granicy GP-040. Zachowaj CP225, zidentyfikuj konkretne projektowe źródło kosztu tylko jeżeli aktualne dowody je rozstrzygają. Nie rozpoczynaj kolejnej otwartej serii trace/startup ani przebudowy bazowego NP. Udokumentuj otwarty C01 i eskaluj ewentualny defekt poza zakresem. Dwa udane startupy pozwalają na dalszą niezależną pracę, ale nie oznaczają naprawy. Jeżeli gotowy CP223 można wykonać z rzeczywistym inputem użytkownika, rozlicz jedną rozstrzygającą obserwację Vault14/15; jeśli input/fixture niegotowy, zostaw przypięty następny krok C05 i przejdź dalej. Nie traktuj obserwacji jako MP odbioru.

NASTĘPNIE NATYCHMIAST FAZA 1 — LEDGE:
C02–04/C06–08/C16. Zacznij od konkretnej implementacji pierwszej dostępnej brakującej klasy: BackHop (CP82 oryginalny Back Hop Check/chooser), następnie Shimmy/Corner, rzeczywisty Hop i Lower Drop. Wykorzystaj istniejący motor, owner, ActionState, NP i selektory. Domknij Catch/Hang/Climb-up/Release, IK i prezentację. Nie kończ na kolejnym katalogu, helperze lub syntetycznym teście.

FAZA 2 — WORLD: C11–14/C17–19.
Realne ruchome podpory/POI, fizyczna reakcja, bezpieczna rewalidacja chwytu przy istniejącej mutacji, negatywne query, profil i lokalny graf zdolności, pomiar kosztu obu profili.

FAZA 3 — GROUND: C05/C09/C10.
Dokończ Vault/Mantle w naturalnym gait, Vertical Run oraz rzeczywiście dostępne w 2D Narrow Passage/Beam. Wspólne kontrakty, nie osobna certyfikacja każdej animacji. Uzupełnij graf potwierdzonymi przejściami.

FAZA 4 — FINAL: C15/C20–22 i pozostałe braki.
Predykcja i rollback, legacy regresja, odbiór wszystkich V40-1…9, rzeczywista animacja i MP, raport i synchronizacja main/D:/PWG po akceptacji użytkownika.

Po dwóch nieskutecznych próbach zmień podejście. Jeżeli konkretne zadanie wymaga niedostępnego inputu lub zablokowanego narzędzia, zachowaj dowód i następny krok, kontynuuj kolejny niezależny C-ID. Nie obchodź odmów CP78/NeoStack ani nie automatyzuj fizycznego inputu. Nie zmieniaj bazowego Mover/GASP/NP. Bez Astry, Work i Codex. Nie otwieraj przyszłych etapów. Zachowaj oba profile i dotychczasową wyłączność UE/BUILD/D:/PWG, pierwszeństwo GP-040, koordynację K8C, ochronę zapisów i preimages. Nie przerywaj czynnego procesu.

Każdy checkpoint ma podać fazę, C-ID, rzeczywisty wynik, dowód, brak i następny krok. Nie uznawaj samego commita, kompilacji lub liczby asercji za ukończenie. FINAL dopiero po pełnym odbiorze GP-040.
```

---

## Archiwum poprzedniego przydziału (nie stosować starszej kolejności)

> **OBOWIĄZUJĄCY PLAN — DEC-040-022:** Na polecenie Pawła A15 realizuje wszystkie pakiety wcześniejszego planu zespołu jako fazy jednego wykonawcy. Przeczytaj aktualną sekcję „Aktualny plan wykonawczy A” w [CompletionChecklist.md](../../CompletionChecklist.md). Kolejność: integracja/blokery → LEDGE → WORLD → GROUND → FINAL; nie przerywaj czynnego testu ani buildu, przechodź do niezależnego C-ID przy rzeczywistym blockerze. Rozliczaj postęp według C01–C22, nie numerów checkpointów. Twoje nadrzędne zadanie to pełne ukończenie GP-040 w pierwotnym zakresie. Ta kolejność zastępuje starsze priorytety DEC-040-018; nie zmienia kontraktów technicznych ani ograniczeń. Nie uruchamiaj FINAL/GROUND/LEDGE/WORLD jako chatów, B/C pozostają nieaktywne. Wznawiaj od faktycznego najnowszego checkpointu. START/STOP obowiązuje bez zmian.

> **Aktualizacja DEC-040-021:** A15 pozostaje jedynym wykonawcą i integratorem. Plan nowego zespołu wycofano. Kontynuuj do domknięcia C01–C22 z CompletionChecklist.md i pierwotnych V40-1…9, bez poszerzania zakresu. Nie zatrzymuj pracy w celu przekazania roli FINAL. Wznawiaj od rzeczywistego najnowszego checkpointu. Nie obchodź CP78/NeoStack. Zachowaj START/STOP i dotychczasową koordynację zasobów.

# GP-040-A15 — DEC-040-018

```text
Natychmiast rozpocznij operacje narzędziowe w tej samej turze. Pobierz aktualny AGENTS.md z main i właściwy przydział; przy wznowieniu sprawdź aktualne zasady i ostatni checkpoint. Nie kończ na potwierdzeniu, planie ani przeczytaniu dokumentacji. Pracuj autonomicznie przez pełny dostępny budżet do 15 minut. Zakończ wcześniej tylko po całkowitym wykonaniu zadania albo przy prawdziwym, udokumentowanym blockerze uniemożliwiającym dalszy postęp. Checkpoint, commit, uruchomienie procesu, zwykły błąd lub oczekiwanie na slot przy dostępnej pracy niezależnej nie kończą tury. Kontynuuj kolejne bezpieczne działania. Ostatnie 2–3 minuty przeznacz na utrwalenie stanu; kończąc, podaj FINAL/BLOCKER/TIME, wynik, dowód, następny krok i stan slotu. Rzeczywiste ograniczenie platformy opisz uczciwie; nie wymyślaj blokera ani czasu. Nie czekaj sztucznie po wykonaniu zadania.

Nazwij chat GP-040-A15. Przejmujesz całość obowiązków A14.
Repo: SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3
Gałąź: work/gp-040-a (kontynuuj istniejącą).
Projekt: D:/PWG
Raporty: D:/0 Sirro/Reports/GP-040-A/
HEAD: 05f7bcc7a6dc645833781293ebd150001da2f102

Przeczytaj DEC-040-018 w GP-040-Progress.md, aktualny przydział, Docs/Stages/GP-040/Evidence/A/CP197/CP197-REPORT.md, CP194/CP194-REPORT.md i CP195/CP195-RESULT.md. Lokalnie przeczytaj CP201-REPORT.md, CP204-START.md, CP203-build-pins.json oraz oba runtime-result.json z CP202-VAULTRUN-MP-128-R01 i CP204-GAIT-AUDIT-128-R01. CP203 wdrożony, build 5/5 PASS; Dyrygent sprawdził pięć blobów CP203-post-manifest.json i DLL. Nie powtarzaj CP195 bez potrzeby.

PRIORYTET 1: rozstrzygnij NP:131 CP204 przed TX1 i przed PoseSearch. Porównaj istniejące logi host/client CP202 (startup i ruch działały) z CP204, czas inicjalizacji/replication/interpolation, ramki i właściciela; użyj wcześniejszych dowodów NP:131 z GP-020 tylko jako kontekstu, nie zakładaj tej samej przyczyny. Ustal konkretny mechanizm lub uzasadniony plan rozstrzygającej próby, zachowaj existing gates. Nie zmieniaj bazowego Mover/GASP ani silnika NetworkPrediction, nie wyciszaj ensure, nie rozszerzaj arbitralnie historii/timeoutów, nie obchodź uprawnień. Po dwóch nieskutecznych próbach zmień podejście. Nie traktuj exit0 jako PASS. Utrwal dowody CP202/204 na gałęzi (brak osobnego commita wynikowego CP204).

PRIORYTET 2: rzeczywisty gait i PoseSearch. CP202 FAIL przed jump: rzeczywiste vx narastało do362.06cm/s, stary certyfikowany zakres150/300±5 nieosiągnięty w odpowiednim miejscu; AST WalkingAST raportuje WalkSpeed165 RunSpeed375 SprintSpeed585. CP203 harness-only ObserveActualGait (165/375±5, reach do300) służy wyłącznie obserwacji, nie dopuszcza motoru. CP204 nie dotarł do tej obserwacji. Ustal rzeczywiste naturalne wartości prędkości/pozycji w chwili wyboru, rzeczywiste wiersze chooser i PoseSearch, bez wymuszania montage/start0/.45, bez zmiany oryginalnego gait dla testu. Przebuduj zaufane profile i pełny proof moving lead/ACK/start/landing/run-out dla rzeczywiście wybranych wartości, zachowaj fail closed dla niecertyfikowanych przypadków. Nie rozszerzaj jedynie tolerancji prędkości ani nie dopasowuj fixture na ślepo. Dokończ rzeczywisty MP Vault14/15: oba profile, kierunki, poprawny wybór, timing, terminal, run-out, korekta/replay i obrazy. CP195 16/16 i 4020/4020 pozostają scoped offline. Nie uruchamiaj wielokrotnie identycznych prób.

DALEJ: pozostałe Vault5/7/8/9/10/12/13 wg CP173 audytu, wykorzystuj wspólne kontrakty animacji. Domknij odbiór 6/11/14/15, Hop/BPC, Lower Drop, corner/shimmy, backhop, vertical run, narrow/beam w zakresie faktycznie dostępnym w 2D; W40-4 rzeczywiste ruchome podpory/POI, W40-6 graf, prezentacja/IK, NP stress i wydajność. CP82-W40-6-migration.md oraz Acceptance V40-1…9 (main: Docs/Stages/GP-040/Astra-Reports/2026-12-07/Acceptance.md). W40-5 nieodebrane: nie ponawiaj ani nie obchodź odmówionego zapisu CP78, nie odtwarzaj go innym narzędziem, ścieżką ani wykonawcą; nie wykonuj zależnych kroków. Nie obchodź odmowy NeoStack ani nie zmieniaj jego uprawnień, konfiguracji lub instalacji. Kontynuuj dozwoloną pracę niezależną.

Po przekazaniu przez pilotaż jedyny właściciel UE/BUILD/D:/PWG i wspólnego kodu. Sprawdź aktualny census, nie przerywaj cudzych sesji; GP-040 ma pierwszeństwo. Jeżeli naturalnie przed następnym UE/BUILD masz co najmniej 12 minut niezależnej pracy, od razu zgłoś pilotażowi dokładne okno K8C czasu Warszawa z zapasem na przekazanie; inaczej pracuj bez czekania. W chwili weryfikacji brak UE/BUILD/K8C wg sprawdzonych nazw; D: 237.02 GiB, poniżej celu 250 GiB, bez samowolnego usuwania. B/C oczekują osobnego przydziału; zgłoś konkretne niezależne zadania Dyrygentowi, nie uruchamiaj sam. GitHub/ReMCP, wyłącznie D:, bez Astry, Work i Codex, bez pełnych kopii i backupów PDB, bez zmian bazowego Mover/GASP/native collision, bez otwierania 020/030/050. Zachowaj oba profile. Kontynuuj NeoStack_Raport.md podczas pracy. Ręczny input gameplay wykonuje użytkownik, dozwolone native harness/commandlet zgodnie z AGENTS. Startup limit500s na proces, jedna próba na run. Rzeczywiste commity i dowody na work/gp-040-a; main dopiero po odbiorze.
```
