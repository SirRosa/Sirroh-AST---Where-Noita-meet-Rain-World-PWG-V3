# CP75 — raport incydentu narzędziowego dla zespołu naprawczego

Status: BUILD_PASS / RUNTIME_NOT_RUN / TOOL_CALL_DENIED / SLOT_FREE.
Odniesienie: 0f81e87a2ab997a92128c7bc150e6c240b6283eb. Kandydat 1ab512676255de1a828028660186edf203d79828. Użytkownik zezwolił na samodzielny build i test wyłącznie izolowanej kopii.

## Konkretna odmowa

Warstwa: pojedyncze wywołanie orkiestratora functions.exec obejmujące kolejno ReMCP start_process, list_processes oraz warunkowy start_process. Zapisany komunikat odmowy: „To wywołanie narzędzia zostało zablokowane przez zabezpieczenia OpenAI. Sprawdź dokładniej, co wysyłasz.”

Nie otrzymano wyniku poszczególnych operacji. Nie ustalono, czy odmowa dotyczy pierwszego polecenia, planowanego uruchomienia gry, ich połączenia, czy innego elementu wywołania. Nie jest to stwierdzony błąd kompilatora, brak połączenia z ReMCP ani dowód, że test wstawania nie działa. Brak identyfikatora błędu i odpowiedzi pojedynczego podwywołania. Nie podejmowano prób obchodzenia odmowy.

Argumenty i zamierzona kolejność odrzuconego wywołania (identyfikator sparowanego urządzenia dostępny w konfiguracji ReMCP, pominięty w repozytorium):
1. mcp__ReMCP__start_process, timeout_ms=1000, command: Python -B -c z odczytem candidate-inputs.json, porównaniem SHA256 wszystkich 116 wejść i 5 kotwic D:/PWG, sprawdzeniem tekstu Result: Succeeded w UBT.log, obliczeniem sum obu DLL oraz zapisaniem CP75/build-result.json. Planowany obiekt zawiera exit=0, actions=4, seconds=12.01, ubtSHA256, dllSHA256, gameSHA256, dllBytes i commit z m['cp75Patch'].
2. mcp__ReMCP__list_processes, limit=1000. Filtr nazw procesów: unreal, ubt, msbuild, cl.exe, link.exe, dotnet, automationtool, shadercompile, uba.
3. Wyłącznie gdy lista powiązanych procesów pusta: mcp__ReMCP__start_process, timeout_ms=1000, command: python -B "D:\PWGT\R5CP64\CP75\run-sp.py".

Runner nie został uruchomiony. Jego istotne zachowanie ustalone przez bezpośredni odczyt pliku: linia 282 subprocess.Popen uruchamia własną instancję Unreal; 347–350 pojedyncze F9 do własnego HWND; 354–358 funkcja klawisza sprawdza właściciela okna (PID) i używa PostMessageW; 398–419 D, Space, D z zwalnianiem klawisza w finally; 446–447 zamknięcie własnego okna i ograniczone oczekiwanie. Limit globalny 550 s, gotowość 500 s. Obraz z własnego viewportu kopiowany do katalogu dowodów. To opis do przeglądu przez zespół, nie zalecenie ponowienia odrzuconego wywołania.

## Świeża weryfikacja bez wykonywania odrzuconej operacji

Bezpośrednie read_file, list_directory, list_processes, list_sessions i hash_file działają. Ponownie odczytano pełne zakończenie UBT.log: Result: Succeeded, Total execution time: 12.01 seconds. UBT PID31432, 4/4. Sesje przygotowania patcha, git apply --check, git apply, przygotowanie manifestu oraz kompilacja składni runnera kończą się kodem 0. Nie ma procesu UE/BUILD w świeżym censusie. Nie ma build-result.json ani runtime-result.json w CP75. Brak sesji uruchomienia run-sp.py; jedynie zakończony check składni PID13988. Nie przypisujemy odmowie kodu wyjścia procesu, ponieważ nie ma takiego procesu.

| Plik | SHA256 | Bajty |
|---|---|---:|
| CP75/UBT.log | 9c9979d3daa0f4cb0e0ceaa82a79bf5b2bd8425289db6d09f7eb183d2c0ba517 | 13927 |
| CP75/candidate-inputs.json | 7b2042026342116794cd9b6632670fb9c4b09ac2ad1bb346105a594656f82795 | 19920 |
| CP75/run-sp.py | 48b0b0788cd0946d38a604bf18e1b39f489fccc01bcb9f840326dbf48496b438 | 31696 |
| P/Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll | b8e98265bd7f2d9d25863a5bbfa9e787a306082867b57e5c0e92147e21f76cfd | 3560448 |
| P/Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll | da379713f745ca3e52eb9b3e23dba20083b69ae20d4afa61271545c2c86d508e | 6272512 |

Korzeń wszystkich ścieżek lokalnych: D:/PWGT/R5CP64. Jeden istniejący skompilowany kandydat; żadnej nowej kopii, uruchomienia, zmiany źródła, main ani ustawień bezpieczeństwa w tej weryfikacji. Sumy DLL to świeży odczyt plików, nie dowód runtime.

## Potrzebna decyzja zespołu naprawczego

Ustalić rzeczywistą przyczynę odmowy na poziomie wywołania, sprawdzić, czy istnieje jawnie dopuszczona ścieżka przeprowadzenia lokalnego testu własnej instancji Unreal i jej wejść. Jeżeli nie da się ustalić dopuszczenia, pozostawić RUNTIME_NOT_RUN. Nie zmieniać polityki bezpieczeństwa, nie podmieniać narzędzia, nie kodować ani nie dzielić odrzuconego polecenia w celu obejścia odmowy. Gdy weryfikacja jest jednoznacznie dopuszczona, użyć zachowanego kandydata, sprawdzić aktualną wyłączność stanowiska oraz rzeczywiste producer/command/recovery/ordinary walk. CP75 nie wymaga kolejnej pełnej kompilacji, o ile identyczność wejść i DLL pozostaje zachowana. CP74: obraz zapisany, ocena pikseli nadal NOT_RUN. MP nadal otwarte.

## Reguła kolejnych raportów

Każda odmowa narzędziowa: nazwa narzędzia i operacji, argumenty istotne dla reprodukcji z redakcją danych uwierzytelniających, dokładny komunikat, granica potwierdzonych skutków, PID/kod wyjścia jeżeli istnieje, stan kopii i slotu, dowody z dozwolonych odczytów oraz konkretna decyzja potrzebna do dalszej pracy. Rozróżniać odmowę orkiestratora od odmowy ReMCP, błędu systemu Windows i błędu samego projektu.
