# GP-000 — FinalReport / G
2026-11-29 | ACCEPTED_WITH_LIMITATIONS (DEC-014). Audyt zakończony z usterkami; nie jest pełnym VERIFIED. Planowanie GP-010 odblokowane.

## 1. Stan bazowy i dowody
Run 20261128-GP000A-01; snapshot własnego kodu ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f; UE 5.8.1 CL 56057345. Oryginał D:/0 Sirro/Unreal Projects/AST_V1_18, backup użytkownika D:/AST_V1_18 - BACKUP (istnienie .uproject potwierdzone, kompletność/restore niebadane). A VERIFIED 2cbc01bb3613ae33690682a2b6f8f28398a0b3f9; B2 06f3e1362acc8c3c0b401c05a0470c4331574e2c; C2 a881030f74f207da82b9a50d80fb55199dbb17de; D2 7499c561b9ba60edfc07d6f2e61b1714e5fc31ec; X2 1967098816e704fcd804ce42b25c30d6284ed3ca; E1 49d354f0201743f2df7226f92912e1b70980d44f; E2 aba5145dfd4c9a195ab1e29e93245ae5e0a95932. Wszystkie raporty w Docs/Stages/GP-000/Tasks/. E1 build AST_V1_18Editor Win64 Development exit 0, 209 akcji; aktualny build użyty w E2, artefakty w E/Build-Baseline.md. E2 prywatne dowody: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-E/E2/. Indeks final-evidence-E2-private.json SHA ad062ab8282b575c4e5ae8d2827b53a6430b899735f44281bd3f3c23dff337c9.

## 2. Niezależna kontrola G
- Rzeczywisty ref E2, diff względem E1: jeden commit, dokładnie pięć własnych dokumentów. ReMCP PID 1000, 23884, 15616, 12116 exit 0: SHA indeksu i czterech logów zgodne; ponownie przeliczono SHA wszystkich 111/111 wpisów indeksu, zero mismatch, w tym 4 kopie testowych save; trzy aktualne production save zgodne z phase3/after-private.json. Brak UE/UBT/ShaderCompileWorker w próbce procesów. Finalny indeks E2 raportuje 2341 writer hashes i 9903 metadata bez zmian, cztery build hashes zgodne; G nie powtórzył pełnego hashowania projektu ani całego monitoringu. E1 pojedynczy path drift z identycznym SHA zachowany jako historyczny FAIL; E2 nie wykrył kolejnej zmiany w badanym zakresie. Nie dowodzi to pełnego kernel I/O, sync Drive ani poprawności wszystkich referencji.
- Odczyt logów: SP1 11 i SP2 5 Could not save world; rzeczywisty listen bind 127.0.0.1:17777, Join succeeded 15:35:40.888 UTC, Client TravelCompleted 15:35:40.862, EXCEPTION_ACCESS_VIOLATION 15:35:43.908 w APWGPlayerController::UpdateASTInteractionPrompt PWGPlayerController.cpp:1062. Kod snapshotu :1059 ma guard PromptPawn w innym warunku, :1062 bezpośrednio dereferencjonuje PromptPawn. To silna hipoteza przyczyny null, nie przetestowana poprawka. Nie przypisujemy błędu replikacji ani logicznej persistence bez testu.
- Przeliczone wszystkie sześć surowych CSV (nearest-rank, niezależnie od interpolacji E2; różnice percentyli minimalne). Liczby próbek i maksima zgodne. 5738 gameplay + 6960 mixed = 12698 klatek. Nie powtarzano gry, nie ingerowano w lokalny projekt; raport i próbki dowodów, a nie samodzielna ponowna reprodukcja przez G.
- E2 opisuje samodzielne menu, reload, nowy seed847, osobny profil AuditClient, real input A/D, Space, trzy lane -200/0/+200, cave/POI setup teleport + real movement, bench push 42.006 cm. E1 pomoc użytkownika była jawna; E2 bez pomocy. Nie zalicza się teleportu jako naturalnego zejścia, inventory screen jako transferu przedmiotu ani Flying jako vault/mantle. Brak pełnego IMC/parametrów i testów traversal/combat.

## 3. Mierzalny baseline SP
Ryzen 7 5800H, RTX3060 Laptop driver 591.59, D3D12/SM6, 1280x720 windowed, t.MaxFPS=0, VSync=0, resolution quality100 i pozostałe quality groups 3; monitor aktywny. Jeden proces SP, UE -game Development, nie packaged. Dwie pary ~22 s, nie trzy 60 s; cave 8.836 s. G nearest rank (ms):
| scenariusz | n | p50 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|
| Test idle 1 | 1357 | 16.011 | 17.787 | 20.634 | 50.623 |
| Test move 1 | 1239 | 17.194 | 20.252 | 24.271 | 154.497 |
| Test idle 2 | 1342 | 16.188 | 18.152 | 20.405 | 50.803 |
| Test move 2 | 1285 | 16.840 | 18.892 | 21.017 | 50.033 |
| 847 cave/POI | 515 | 16.865 | 20.479 | 23.682 | 50.835 |
| mixed menu+load | 6960 | 6.630 | 16.644 | 21.495 | 13699.330 |
Mixed nie jest benchmarkiem gameplayu; cold load osobno. UE game thread p50 ok.16–17 ms, render ~7–10, GPU ~4–6 (E2); w tej próbie ograniczenie bardziej po stronie game thread, nie pełna diagnoza kosztów. RAM procesu WS ~9.98–10.01 GB, private ~14.09–14.24 GB, dedicated GPU counter ~3.91–4.04 GB (56 próbek). Nie budżety docelowe D-10. Brak pełnych powtórzeń, per-query/cook i sieciowego steady state. Porównywać przyszłe buildy przy zgodnej metodzie, scenie/seedzie/ustawieniach.

## 4. Bramki i statusy
| Kryterium G | Werdykt | Uzasadnienie |
|---|---|---|
| Snapshot, backup, środowisko | VERIFIED scoped | A; brak restore/licencji indywidualnych |
| Build i real gameplay v2 | VERIFIED scoped | E1/E2 real RHI, UI, movement |
| Główne kontrakty AST/PWG/Y/net/save | VERIFIED scoped | B2/C2/D2, X2 487 assetów, C00 5 map; braki per raport |
| Real input | PASS scoped | E2 samodzielny harness, ruch/skok/lanes |
| Host/client | FAIL | rzeczywisty join i crash klienta, brak stabilnego remote gameplay/possession |
| Baseline wydajności i ruchu | PASS scoped / PARTIAL | ciągłe CSV SP; dokładne parametry ruchu i niektóre fixture niepełne |
| Izolacja plików | PASS scoped E2 | D00a/b/c i D15; E1 historyczny path FAIL; nie logiczna persistence |
| Persistence gameplay | FAIL | 16 błędów zapisu SP1/SP2, reload nie odtwarza pozycji cave; przyczyna otwarta |
| Regresje traversal/combat/visual/streaming | PARTIAL | konkretne statusy E/TestResults.md; nie zaliczamy niewykonanych |
| Ryzyka, wiedza i handoff | DOSTARCZONE | Bugs&Solutions.md, GP-000-ConductorHandoff.md |
E: wykonanie i wyniki zweryfikowane, pełny kontrakt niezaliczony. G: audyt dostarczył miarodajne informacje, ale pełna bramka nie jest VERIFIED. Zgodnie z DetailedPlan §5 odstępstwo od krytycznych braków wymaga jawnej decyzji użytkownika. Nie uruchamiamy E3 bez nowej hipotezy; kolejny identyczny join nie dostarczy istotnej wiedzy. Nie naprawiamy mechanik w GP-000.

## 5. Rekomendacja do akceptacji użytkownika
Zakończyć GP-000 jako udokumentowany baseline z istniejącymi usterkami i dopuścić planowanie GP-010 mimo FAIL E-BASE/D02 i niepełnych regresji. Warunki: GP-010 pozostaje opt-in, bez modyfikacji produkcyjnych zapisów/menu/generatora v2; stabilne host/client z rzeczywistymi wejściami i izolacją w Sandboxie są jego obowiązkową bramką; rozwiązać/obejść przyczynę crasha w izolowanym kontekście, udowodnić poprawność lifecycle/possession i testować regresję v2; jeśli konieczna zmiana współdzielonego kodu, celowany checkpoint/backup, osobna decyzja zakresowa oraz test regresji. Persistence Sandbox niezależna od istniejącego błędnego v2; zbadać save/reload przed użyciem do realnego testowania, nie przenosić singleton CharacterId/Pawn0 jako architektury v3. Produkcyjne naprawy v2 (save, creator, torch) tylko jako odrębnie zatwierdzone zadania; nie maskować ich. Brakujące testy traversal i parametry ruchu przenieść przed zmianę kontraktów GP-020/040, combat/interakcje przed GP-130, sieć/streaming GP-010/050/070, persistence GP-010/090, pomiary D-10 GP-010/030. Licencje przed redystrybucją. Nie zmieniać kolejności etapów bez decyzji. Użytkownik może zamiast odstępstwa zażądać dodatkowego etapu naprawczego przed GP-010. Decyzja użytkownika udzielona — patrz poniżej.

## 6. Akceptacja końcowa
**DEC-014 — 2026-11-29 (decyzja użytkownika):** GP-000 zaakceptowany jako audyt zakończony z istniejącymi usterkami i niepełnym pokryciem testów. Użytkownik świadomie akceptuje odstępstwo od pełnej bramki G (E-BASE i E-D02 FAIL); nie zamieniamy historycznych FAIL/BLOCKED/NOT_RUN na PASS. Nie poświęcamy kolejnych etapów na osobne naprawy PWG v2 tylko po to, aby zaliczyć baseline. PWG v3 ma być zaprojektowany lepiej, bez dziedziczenia wadliwej architektury v2. Wykryte defekty pozostają otwartymi referencjami i wymaganiami regresji dla nowych systemów. Ochrona v2, produkcyjnych zapisów, backupu i opt-in nadal obowiązuje. Ewentualna konieczna zmiana współdzielonego kodu AST wymaga uzasadnienia, celowanego checkpointu, uzgodnienia zakresu oraz rzeczywistej regresji v2. Użytkownik zatwierdza przejście do planowania GP-010 przez nowego Dyrygenta; bramki GP-010 i dalszych etapów nie zostają zniesione.
