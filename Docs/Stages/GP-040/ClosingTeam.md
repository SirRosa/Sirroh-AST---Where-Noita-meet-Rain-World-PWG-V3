> **ANULOWANE — DEC-040-021.** Użytkownik wycofał DEC-040-020 przed aktywacją zespołu. Nie uruchamiać opisanych ról ani procedury przekazania. A kontynuuje pełny dotychczasowy przydział. Poniżej archiwalny plan.

# GP-040 — zespół domknięcia (DEC-040-020)

Cel: pełne ukończenie wyłącznie GP-040 wg niezmienionego CompletionChecklist.md C01–C22 i Acceptance.md V40-1…9. Przeorganizowanie wykonawców, nie nowy zakres projektu.

## Aktywacja i handoff
- A15 zachowuje dotychczasową wyłączność do bezpiecznego końca aktualnej operacji i potwierdzonego handoffu. Snapshot 92f2d888fc2a88c114dc577ac71fd9ce4a1008b1, CP218 diff to bounded opt-in witness, nie dowód buildu. Lokalnie stwierdzono CP212_STARTUP_PASS_SCOPED i slotReleased, CP216 build Succeeded 44.86s, CP217 pomiary native lead (m.in. gait375 reach230+ clear=1, krótsze reach nie), bez deklaracji wyniku całej automatyzacji. Census brak UE/UBT/ShaderCompileWorker/MSBuild/cl/K8C wg sprawdzonych nazw; D:236.47 GiB. Nie stanowi to przekazania slotu; następny odczyt wymagany. Nie zmieniano procesów ani kodu.
- Pilotaż: zakończyć bieżącą pracę A15 bez przerywania testu/kompilacji, utrwalić aktualny head, manifest live/staged, build/DLL, nierozliczone dowody, PID/log i blokady. Nie przekazywać mu kolejnych rozszerzeń. Po rzeczywistym handoffie A15 nie pracuje równolegle. FINAL dziedziczy work/gp-040-a i rejestruje exact base do nowych branchy. Nie zakładać, że CP218 jest ostatnim headem w chwili transferu.
- Zespół: jeden Dyrygent, maks. czterech wykonawców, jeden istniejący wspólny Tester (ostatni Active.md GP030 wskazuje Tester05 inactive). Uwzględnić wszystkie aktywne chaty, w tym K8C, w obowiązującym limicie; uruchamiać falami jeżeli potrzeba. Bez automatycznego tworzenia czatów i bez uruchamiania drugiego Testera. B/C stare przydziały pozostają nieaktywne; nie dublować ich.
- Kolejność po handoff: FINAL przejmuje integrację i przypina kontrakty; GROUND/LEDGE/WORLD mogą następnie równolegle realizować niezależne delty; Tester po gotowym przypiętym kandydacie, zgodnie z kolejką i uzgodnionym slotem. Nie zatrzymywać niezależnej pracy na oczekiwaniu. W razie braku miejsca w limicie uruchomić najpierw FINAL + LEDGE + WORLD, GROUND w najbliższym wolnym slocie (dotychczasowe Vault dowody największe).
## Stałe przydziały
| Rola | C-ID | Gałąź | Kryterium końca |
|---|---|---|---|
| FINAL | C01 C15 C20 C21 C22; integracja C02–19 | work/gp-040-a | Wszystkie bramki i zgodny kandydat, odbiór użytkownika |
| GROUND | C05 C09 C10 | work/gp-040-close-ground | Zintegrowane i zweryfikowane przypisane akcje |
| LEDGE | C02 C03 C04 C06 C07 C08 C16 | work/gp-040-close-ledge | Zintegrowane i zweryfikowane przypisane akcje/IK |
| WORLD | C11 C12 C13 C14 C17 C18 C19 | work/gp-040-close-world | Realny provider, mutacje w zakresie 040, profile/graf i koszt |

## Własność i przepływ
FINAL jest jedynym integratorem, właścicielem zapisu wspólnych Runtime32/PlanarMode/World32/Session/J3/NativeAstAirSelection i lokalnego D:/PWG; każdy specjalista ma odrębną gałąź i własny zakres modularnych plików/testów. Zmiany wspólnych plików jako delty względem exact preimage, w dokumentacji przydziału lub własnym branchu, bez samodzielnego wdrażania do wspólnej gałęzi/projektu. FINAL integruje selektywnie, uzgadnia typy/ABI/callsite, nie scala w ciemno. Każdy specjalista raportuje READY_DELTA z SHA, file ownership, testami, brakami i rollback; FINAL integruje i publikuje wynik, wraca do właściwego specjalisty przy konkretnym defekcie. READY_DELTA nie jest pełnym PASS ani formalnym odbiorem. Specjalista kończy po wykonaniu własnego zakresu, nie dostaje automatycznie nowego. Dyrygent wyznacza kolejność, rozstrzyga zakres, nie powstaje drugi Dyrygent. FINAL nie staje się wykonawcą wszystkich niezależnych mechanik. Tester sprawdza realny gameplay i dowody na przypiętej wersji w wyłącznym slocie, wg TESTER.md. FINAL po akceptacji przygotowuje finalny stan main i D:/PWG, bez przejścia do 050.

## Ograniczenia
Nie rozszerzać zakresu C01–C22, nie zmieniać pierwotnych kryteriów; nie certyfikować każdej animacji w pełnej macierzy. Zakaz ponawiania/obchodzenia odmów CP78 i NeoStack obejmuje wszystkich nowych wykonawców. Nie używać przekazania roli do obejścia. Obecne ograniczenia (AGENTS, ASTRA, D:, jeden slot, brak Astry/Work/Codex, bez modyfikacji bazowego Mover/GASP/NP, normalna ścieżka wejścia gry (dozwolone sterowanie w tle, bez obowiązku udziału użytkownika), oba profile, GP-040 pierwszeństwo) pozostają. Prace organizacyjne nie uruchamiają żadnego agenta ani procesu.

## Przydziały gotowe do przekazania po handoffie
- [GP-040-FINAL](Tasks/GP-040-FINAL/Assignment.md)
- [GP-040-GROUND](Tasks/GP-040-GROUND/Assignment.md)
- [GP-040-LEDGE](Tasks/GP-040-LEDGE/Assignment.md)
- [GP-040-WORLD](Tasks/GP-040-WORLD/Assignment.md)
