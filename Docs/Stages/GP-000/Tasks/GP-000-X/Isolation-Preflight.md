# GP-000-X — Isolation-Preflight
2026-11-28 | 20261128-GP000A-01 | baseline ca14293490b0e331a1e52a6b321c9ac983123d85 | UE 5.8.1 CL 56057345, historyczny BuildId 55116800.
## Decyzja STOP
**BLOCKED przed startem UE**. Nie uruchomiono nawet pustego commandletu, mapy, gameplayu ani BeginPlay. Nie uruchomiono Host/Client, nie utworzono testowego save. Nie uznawać braku wykrytej zmiany przy samym offline preflight za dowód runtime izolacji.
- ReMCP urządzenie online; list_windows, Get-Process filtr Unreal/AST_V1/ShaderCompile/AutomationTool/LiveCoding przed i po (PIDs 23568, 3480 exit 0, brak dopasowań). Sesja UE nie zajęta według tych próbek; nie sterowano cudzym oknem.
- Manifest SHA256 zgodny z A (PID 11528), Build.version 5.8.1/56057345/compatible 55116800. 1582 pliki z A, wszystkie zgodne dwukrotnie, zero różnic. Nie pełny baseline wszystkich plików, nie sprawdzono ABI DLL względem źródeł.
- BlueprintAnalyzer module StartupModule wywołuje Initialize menu; Type Editor, LoadingPhase Default. Nie udowodniono zachowania podczas commandletu i braku ładowania/kompilowania BP. W źródłach istnieją funkcje zapisujące tekst, nie dowód automatycznego zapisu.
- **LudusAI**: enabled w .uproject; engine Marketplace plugin z 10 modułami Editor, w tym LudusCefConfig PostConfigInit, pozostałe Default. Lokalna zawartość Source tego pluginu zawiera tylko .cs; brak implementacji C++ StartupModule/guardów. Istnieją Saved/Ludus i Saved/LudusCache. Nie dowodzi to szkodliwości, ale nie można wykluczyć działania startup hooków/absolutnych writerów. Nie wyłączono pluginu ani nie zmieniono descriptorów.
- **Python**: lokalne Engine/Plugins/Experimental/PythonScriptPlugin/Source/PythonScriptPlugin/Private/PythonScriptCommandlet.cpp:15–75 — wykonanie -Script; PythonScriptPlugin.cpp:1381–1387,1606–1689 — branch commandlet i RunStartupScripts, sys.path init_unreal.py i ustawione StartupScripts. Projekt Content/Python/init_unreal.py:1–5 importuje poi_authoring, poi_carry_props i wywołuje install_menu obu; poi_authoring.py zawiera funkcje load_map i save_loaded_asset (nie stwierdzono, że są wykonywane przy imporcie). Samo istnienie tych funkcji nie jest dowodem zapisu podczas startup; potrzebna pełna walidacja wszystkich importów, aktywnych hooków i automatycznych kompilacji/zapisów. DefaultEngine.ini:98 EditorStartupMap; Saved/Config zawiera ustawienia autosave, nie dowód effective commandlet settings.
- Project source startup/compile marker scan 10 dopasowań, 96 Source/Tools scripts; skan nie jest pełnym dowodem bezpieczeństwa engine/pluginów. Nie ma zweryfikowanej ścieżki bezpiecznego uruchomienia; nie zgadujemy flag wyłączających pluginy.
## UserDir — static PASS, runtime BLOCKED
Lokalny Paths.cpp:451–493,1940–1965 (PID 5200) odczyt mechanizmu UserDir; ProjectSavedDir wywodzi się z ProjectUserDir (114,485), generic SaveGameSystem.h:140,171 buduje SaveGames/slot.sav. D Persistence-Isolation.md §3 identyfikuje WindowsPlatformFeatures override; brak wykrytego override w badanych Config/Saved/Config kluczach, nie dowodzi backendu.
Pod oryginalnym run root:
- X: GP-000-X/isolated/UserDir
- E Host: GP-000-E/isolated/Host
- E Client: GP-000-E/isolated/Client
Każdy oczekiwany generic save root to <UserDir>/Saved/SaveGames. Trzy ścieżki różne, poza produkcyjnym Saved/SaveGames; istniejące przodki bez reparse przy sprawdzeniu, katalogi namespace nie istniały i nie zostały utworzone. Nie uruchomiono procesu UE, więc argumenty procesu, faktyczny FPaths i platform backend NOT_RUN/BLOCKED. Nie potwierdzono absolute path/cloud/BP writerów. E musi ponowić kontrolę dla własnych rzeczywistych PID, argv i paths przed gameplayem.
## Kontrola przed/po
| Zakres | Przed/po | Zmiany |
|---|---|---:|
| Unia pakietów z B/C/D/supplement | 1001/1001 | 0 |
| Pozostałe pliki baseline | 581/581 | 0 |
| Wybrane writer paths (Saved/SaveGames, Config, Autosaves, Logs, DebugMenu oraz .sav w Saved poza ChatGPT i reparse) | 152/152 | 0 |
| Produkcyjne .sav w powyższym skanie | 3/3 | 0; także identyczne z D |
| Dodatkowe potencjalne writer dirs (Ludus, LudusCache, .Aura, .sentry, SourceControl, Collections, Crashes) | 2420/2420, od supplementary scan do final | 0 |
Nie czytano payloadu save, wyłącznie bajty dla SHA. Jeden reparse katalog Saved poza zakresem pominięty, bez traversalu. Nie pełny monitoring I/O, brak dowodu dla writerów poza skanowanymi ścieżkami, cloud, systemowego AppData, engine cache, unknown absolute paths. Dodatkowe writer dirs są mierzone od osobnego momentu supplementary scan, nie od pierwszego preflight. Backup nietykalny DEC-013. Nie kasowano cache ani nie ingerowano w Drive sync.
## Prywatne dowody (prefix Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/)
- baseline-before-private.json: 119a5efbb6a4ab132e41680c056a77207d8ce424d5739f3eb8ef6fc6a707de38
- baseline-after-private.json: a61c7dfd5fe61f9e43bcf9dde02fc7652bc7ce72f39d2ccf53a9c62b0c86a2df
- writers-before-private.json: 0df8510d8bb18a51d6dbe375e1f159c7a2fe1a13aa6d626f6e2304dc6c484e9c
- writers-after-private.json: dc7c8064fb4726a88daef6942f8cf5d6a920cd3f3d5a345d9ba0c717d7a63af5
- extra-writers-private.json: a916c5b52aaa04e674f802c812b2c0ae631ddd1035cb702b00526926d0b1e12a
- startup-private.json: 224ff3cc50dce87d2544b690e6733ce6f07aa6c2b67e81f60861455a6ec1d4cc
- startup-supplement-private.json: fe9f3b9f2ecdc9c4dd50d8b0f810a7afe018a8bd47ea64e192edde37d70e50f1
- final-check-private.json: f01d6a99223ea3cac4c54d5e8eab11a0abe889be25740d9b0ceebb7417970f54
## Osobna bramka do decyzji Dyrygenta
Najpierw metoda offline z udokumentowanym package identity lub autoryzowany, fail-closed sposób ograniczenia startup modules/hooks i automatycznych zapisów bez modyfikacji produkcji; niezależnie zweryfikować engine commandlet, module allow/deny i zachowanie importów, asset load/compile, nie przyjmować samego -unattended/-nullrhi jako izolacji. Jeżeli nie da się tego wykazać w bieżącym zakresie, odrębna decyzja użytkownika dotycząca zabezpieczonego preflightu (nie klon projektu). Dopiero wtedy pomiar PID/argv, rzeczywistego ProjectSavedDir i aktywnego ISaveGameSystem bez testowego save, gameplayu i mapy. Potem D priority fresh graph, B/C dedup; E nadal WAITING. Jeżeli sama refleksja backendu wymaga uruchomienia gry, osobna bramka i jawna zgoda, nie obejście STOP.
