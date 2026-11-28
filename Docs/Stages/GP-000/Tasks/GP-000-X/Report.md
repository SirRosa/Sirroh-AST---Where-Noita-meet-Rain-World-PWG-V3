# GP-000-X — Report / handoff

> **Aktualny stan: X2 — rzeczywisty eksport częściowy; pełny X pozostaje BLOCKED.** Wyniki X2 na końcu; treść poniżej do separatora to zachowany historyczny X1.

**STATUS BLOCKED — preflight offline PASS w oznaczonym zakresie, bez świeżych eksportów.** Nie jest VERIFIED, nie odblokowuje E. 2026-11-28.
Run 20261128-GP000A-01; main dokumentacji e8daa7fbb8b01fa5ba52eab0becccd1da94083f8; snapshot ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f; UE 5.8.1 CL 56057345, historyczny BuildId 55116800.
| ID | Status | Dowód |
|---|---|---|
| X-01 | PASS (static) | aktualny main, A VERIFIED, trzy rzeczywiste commity raportów B/C/D, ReMCP online i próbkowo brak UE przed/po |
| X-02 | PASS (static) | manifest A SHA zgodny; 1582/1582 match A przed i po, 1001 deduplicated package candidates + 581 innych plików, 0 różnic |
| X-03 | PASS (static, ograniczony) | 152/152 writer paths, 3/3 saves, również zgodne z D; dodatkowe 2420/2420 writer files bez zmian w supplemental/final scan |
| X-04 | BLOCKED | historyczne 150 JSON, 62 graph-like, 0 top-level provenance hash keys; 0 przyjętych jako current, brak pełnego dowodu identity |
| X-05 | BLOCKED / STOP | LudusAI enabled, binary startup modules, Python init_unreal hook, brak dowodu commandlet safety |
| X-06 | STATIC PASS / BLOCKED | UserDir static source i trzy namespace candidates, ale effective FPaths/backend/argv/propagation NOT_RUN |
| X-07 | NOT_RUN | fresh BP/CDO/SCS/placed/DT/material/dependency export D/B/C; brak uruchomienia UE |
| X-08 | NOT_RUN | gameplay/PIE/build/host-client/E, poza zakresem i zakazane |
Brak FAIL mechaniki; brak wykonanych runtime testów. Żaden pakiet nie został wyeksportowany. Nie twierdzimy, że historyczne grafy są fałszywe ani że LudusAI jest szkodliwy. Bloker to niewykazana gwarancja bezpiecznego startu.
## Wykonanie i ograniczenia
Przypięte aktualne instrukcje i raporty pobrane przez GitHub; bardzo długie dokumenty miały obcięty output narzędzia, użyto odpowiednich sekcji, nie deklaruje się pełnego odczytu każdej linii wszystkich dokumentów. Weryfikacja rzeczywistych pakietów przez ReMCP (Drive sync niebadana; MCPENROUZ niepotrzebny). Przyjęto dedup po ścieżce pliku i uzupełniający filtr nazw, nie aktywny AssetRegistry. Skan historycznego JSON sprawdzał top-level provenance, nie wszelkie możliwe zewnętrzne powiązania. Nie rehashowano pełnych 10025 plików ani wszystkich możliwych writer paths. Nie sprawdzono licencji. 
Dowody prywatne w Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/; skrypty preflight.py (02715341574f9a71d3a743df28da0543324e444774885eaa176dd9ead800716e), supplement.py (f8384a280ab56e63491a571503de1d1f3f8736bfd670aee27804aca8632c7e02), final_check.py (e725588bed28f54765fa49b40478a42cd8343eea5981808c8c1e6e7c7be03757). PID 10720 before, 13500 supplement, 9940 after, 25452 final — wszystkie exit 0; konkretne liczniki i SHA w pozostałych dokumentach. Odczyty pomocnicze PIDs 11528,11752,13492,3276,1560,23520,20328,5200 zakończone. Final process check PID 3480 exit 0, brak dopasowanych UE i brak okna UE. Nie uruchamiano UE, nie ingerowano w cudze procesy, backup, synchronizację, cache, source/config/maps/BP/engine/save. Jedyny lokalny zapis: własny evidence root. Nie publikowano surowych grafów, licencjonowanych assetów, prywatnych danych ani treści save.
## Dostawy
audit/gp-000-x, dokładnie 4 nowe dokumenty w Docs/Stages/GP-000/Tasks/GP-000-X/ (ExportIndex.md, Isolation-Preflight.md, Coverage-B-C-D.md, Report.md). Finalny SHA i ref/diff sprawdzić w rzeczywistej publikacji; nie modyfikować wspólnych dokumentów.
## Decyzja dla Dyrygenta
Zarejestrować X BLOCKED, nie VERIFIED, nie zmieniać statusów B/C/D na pełny PASS. Właściciele B/C/D dostają indeks kandydatów i ograniczenia, nie aktualne grafy. Wymagana osobna bramka bezpiecznego offline exportu lub startup izolacji przed jakimkolwiek UE; bez samowolnej modyfikacji pluginów/config. Jeżeli wymaga zmiany zakresu, zgoda użytkownika. Zweryfikować rzeczywiste argv, FPaths i backend przed E. E WAITING, nie rozpoczęto GP-010+. Patrz Isolation-Preflight.md — rekomendacja bramki.


---

## X2 — 2026-11-28 (aktualizacja zastępująca decyzję STOP X1)
Run 20261128-GP000A-01; snapshot ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f. UE 5.8.1 CL 56057345. Poprzedni raport X1 zachowany historycznie. Prywatne dowody: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/. Surowe grafy, wartości, listy i logi pozostają lokalne.
**Aktualny status GP-000-X: BLOCKED (pełne pokrycie i runtime isolation), X2 real export PARTIAL / integrity PASS_SCOPED.** Poprzednia blokada samego startu usunięta w zakresie commandletu, nie dowód bezpieczeństwa gameplayu.
 
- Próba 1 PID 10248 / ReMCP 25100 exit -1 (4294967295): Python EditorLoadingSavingSettings nie wystawione, przerwano przed eksportem. Naprawiono wyłącznie prywatny skrypt.
- Próba 2 PID 23548 / ReMCP 11024 exit 1: GP000X2_DONE 584 i Python script executed successfully. Błędy logu: CDO POITorch missing mesh, Chooser overlay StateManagerVariables not Found on Class/Struct OverlayGraph_C; nie przypisywać im runtime gameplay failure bez testu. 487 świeżych plików; walidacja PID 5828 exit 0.
- Próba 3 PID 13008 / ReMCP 3432 exit 0: 2 uzupełnienia IMC na podstawie lokalnego InputMappingContext.h, 47/47 action/key, 2/2 hash match, 0 profile overrides. Wcześniejszy exporter używał deprecated Mappings; pozostawiono jego dane i osobny indeks. Zapis 489 prywatnych plików dla 487 unikalnych assetów.
- Kontrole after.py: 1582/1582 zgodność A i przed/po, 2341 writer files bez zmian, 9903 metadata bez zmian, 3/3 production saves identyczne. Monitor zakończony, brak alertu; final check nie wykazał UE/UBT/ShaderCompileWorker. Dozwolone cache/logs, normalne procesy usługowe mogą pozostać. Nie modyfikowano uprawnień, backupu ani projektu; nie wykonywano restore.
- 152 BP/Anim/Widget/ControlRig graph, 145 niepustych, 21932 nodes/23627 links; 108 niepustych CDO/56 niepustych SCS templates; 487 lists/5494 dependency edges; 19 DT (17 niepustych); 28 IA i 2 IMC; 69 material partial, 97 World BLOCKED. 69 innych rekordów bez niepustych wybranych properties; nie deklarować pełnego pokrycia. 
- Ograniczenia: rzeczywisty ProjectSavedDir izolowany, Ludus niezaładowany, commandlet bez mapy gameplay; skuteczne autosave property nie odczytane (CLI + commandlet + monitoring); SaveGameSystem unknown. Brak pełnego monitoringu kernel I/O i całego engine/AppData. Brak map placed/WorldSettings/Level BP, pełnych grafów materiałów i aktywnych assignmentów, domknięcia dependency/writerów, effective priorities; brak testu runtime, builda, PIE/host/client. 
- Narzędzia ReMCP i GitHub; Drive sync niezweryfikowane, MCPENROUZ niewykorzystane. Jedna próba uruchomienia walidatora przez relay nieudana, powtórzenie exit 0. Lokalna polityka uruchamiania pliku PS1 gate odmówiła wykonania; nie zmieniano jej, użyto normalnego inline odczytu procesu/warunkowej bramki. Długie dokumenty czytano sekcyjnie z uwagi na limit odpowiedzi narzędzia. 
- Next: przekazać prywatny wspólny indeks D/B/C do analizy. D musi ustalić backend i realne ścieżki writerów przed E; X nadal BLOCKED na kompletność map/placed i materiałów, bez zgody na zmianę projektu. E WAITING, nie rozpoczęto innych zadań. Slot zwolniony. Dowody i polecenie w ExportIndex.md / Isolation-Preflight.md / Coverage-B-C-D.md. 
