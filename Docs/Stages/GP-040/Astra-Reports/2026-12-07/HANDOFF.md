# Handoff — Astra / GP-040 i GP-050

> **Aktualizacja GP-050, 2026-12-11:** obowiązuje [aktualny plan](GP-050-DetailedPlan.md), w szczególności D50-AUTH-DEV w §7 oraz karty §9–11. Użytkownik zatwierdził kontrolowane sesje Developer z lokalnymi grantami serwera. Produkcyjne auth NOT_IMPLEMENTED poza odbiorem 050; nie oczekiwać decyzji providera ani Steam/EOS. Wymagania rzeczywistego join/reconnect, jednej reservation i barrier pozostają. Historyczne instrukcje sprzeczne z tym zakresem są zastąpione. GP-040 jest już zaakceptowany w zakresie CP890/C22; poniższe stare zadania 040 nie stanowią nowego przydziału.


2026-12-07. **Podstawowy zakres zlecenia zakończony: dwa szczegółowe plany i kontrakty wykonawcze. Etapy 040/050 nie są tym samym ukończone.** Nie korzystano z GitHuba/ReMCP, nie uruchomiono agentów. Oryginalne plany i dorobek 040 zachowane.

## Co przekazać zespołom

- `START.md` — autorytet, mapa czytania, granice.
- `GP-040-DetailedPlan.md` — 6 pakietów wykonawczych, od prawdziwego wyboru AST i motoru po wszystkie akcje/graf.
- `GP-050-DetailedPlan.md` — 7 pakietów, pełny zakres destrukcji/replikacji/late join/restartu.
- `Integration-Contracts.md` — rozwiązania najtrudniejszych granic: replayable akcja, reakcja fizyczna, continuation uchwytu, durable commit, catch-up i cold bootstrap.
- `Acceptance.md` — gotowa kolejka testera z kryteriami i brakami.
- `Evidence/` — kompilacja, test adaptera, manifesty i indeks źródeł. `Reference/` — archiwum istniejącego kodu 040.

## Stan kodu i kompilacji

W tej dostawie **nie zmieniano kodu gameplay, BP, map, konfiguracji ani save**. Nie dokładano kolejnych niepodłączonych prototypów. Praca jest architekturą/planem kontynuacji oraz weryfikacją realnej bazy kompilacyjnej. Bieżący projekt GP-030 zachowany; 040 nadal w osobnym checkoutcie.

Wykonano pełny target build `AST_V1_18Editor Win64 Development` w D:/PWG: **Succeeded**, 21 actions, compile i link, exit0; `PWGV3_WITH_BOX2D32=1` potwierdzone w wygenerowanych definitions. Czas218.06s. Zbudowana DLL AST_PWGv3 SHA256:
`1fc787f49ba3284403daff7814b31cd32fd7367cd515588b1df70717444baf6c`.
Build zaktualizował wygenerowane intermediate/binaria w projekcie. Nie wykonywano rollback do starej DLL. C4305 w istniejącym ShowcaseUE pozostały ostrzeżeniami. Nie oznacza to kompilacji przyszłych zmian 040/050.

GP-040 FieldAdapterTests z **obecnymi** nagłówkami GP-030: kompilacja MSVC C++20 /W4 /WX i **35 PASS**. Nie powtarzano T1 ani pełnego audytu. Nie uruchomiono UE/PIE/gameplay/MP; żadna nowa akcja nie została aktywowana. Brak pozostawionego procesu build/UE po weryfikacji.

## Pierwsze zlecenie GP-040

Przydzielić jednemu integratorowi W40-1/2/3: wydzielić side-effect-free wynik rzeczywistego Find Air Montage, przekazać go jako komendę do istniejącej domeny, zapisać ActionState w NP i podłączyć jeden skończony drive oraz finalne montage/warp/IK. Użyć zachowanych adapterów; przenosić ich delty, nie cały stary moduł. Dowód zakończenia: prawdziwy air grab/hang/release host/client z correction, a nie kolejny provider test.

Najpierw przeczytać plan040 §§1–4 i K40-A/B. Nie otwierać całej dokumentacji 050. Target selection i physics history muszą być połączone w jednej dostawie, zanim zespół rozszerzy tabelę mechanik.

## Pierwsze zlecenia GP-050

Wykonawca mutacji: P50-1/2 + K50-A; rzeczywisty tool request→existing J1/J3/F5 commit. Wykonawca sieci: P50-3/4 + K50-B; bounded snapshot/tail i finalna aktywacja rosteru. Jeden integrator współdzielonych plików Runtime/Boundary, bez równoległego nadpisywania.

Wykonawca persistence: P50-6 + K50-C. Nie podmieniać tick/nativeOrigin w archiwalnym BoundView: rootHash zawiera tick. Potrzebny jawny checkpoint activation i mapowanie przez dwa anchory, zachowujące trwały Tx/epoch/registry.

## Decyzja użytkownika / jedyny zidentyfikowany blocker konkretnej gałęzi

Dla rzeczywistego late join trzeba wskazać sposób auth/entitlement: istniejący skonfigurowany dostawca sesji projektu albo uzgodniony chroniony capability invite. Lokalny kod ma lifecycle i fail-closed seam, nie potwierdzony producer przed Login. **Nie prosić o ogólną zgodę na kontynuowanie etapu.** Zapytanie powinno dotyczyć wyłącznie tego wyboru, gdy zespół dochodzi do P50-5. W tym czasie pozostałe pakiety są wykonywalne.

Nie rekomenduję ponownego angażowania Astry do rutynowej implementacji/kompilacji. Konsultacja architektoniczna dopiero przy reprodukowalnej sprzeczności: pojedynczy writer niemożliwy w obecnym callbacku, brak możliwości exact NP anchor po wspieranym reset, albo używany AST montage wymaga nieodtwarzalnych danych. Do eskalacji minimalny reproducer, przypięty kod i konkretny złamany kontrakt, nie ogólny FAIL.

Nie ma dostępnego wiarygodnego licznika procentowego limitu; nie deklaruję jego wartości. Wyniki utrwalone lokalnie przed końcem pracy, zamiast czekać na wyczerpanie.
