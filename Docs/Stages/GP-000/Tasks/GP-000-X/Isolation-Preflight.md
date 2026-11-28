# GP-000-X — Isolation-Preflight

> **Aktualny stan: X2 — rzeczywisty eksport częściowy; pełny X pozostaje BLOCKED.** Wyniki X2 na końcu; treść poniżej do separatora to zachowany historyczny X1.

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


---

## X2 — 2026-11-28 (aktualizacja zastępująca decyzję STOP X1)
Run 20261128-GP000A-01; snapshot ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f. UE 5.8.1 CL 56057345. Poprzedni raport X1 zachowany historycznie. Prywatne dowody: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/. Surowe grafy, wartości, listy i logi pozostają lokalne.
**X2: PASS_SCOPED kontrolowanego uruchomienia bez gameplayu. Runtime isolation/backend BLOCKED.**
Źródło flag: lokalne UE, PluginManager.cpp 1431–1465 (opcjonalne zależności), 1469–1479 parsing, 1585–1599 DisablePlugins, 1704–1716 pomijanie wcześniej skonfigurowanych wpisów, 2039–2068 konfiguracja CLI przed target, 2842–2848 konfiguracja przed fazą ładowania. LaunchEngineLoop.cpp 6564,6809 EarliestPossible/PostConfigInit. ModuleDescriptor.cpp 724–740 Editor/EditorNoCommandlet. LudusAI wyłączony tylko procesowo; AST/Mover zachowane. Nie znaleziono zależności projektowych pluginów od LudusAI ani innych marketplace odniesień w badanym zakresie. PID 23548 i 13008: 1033 moduły, zero Ludus, BlueprintAnalyzer DLL obecny, argv zgodne. 
PythonScriptCommandlet.cpp 15–75: ForceEnablePython, RunStartupScripts, SourceControl scope. PythonScriptPlugin.cpp 115–119 DisablePython (nie użyto), 1381–1387 i 1606–1698 startup; projektowe init_unreal importuje poi_authoring / poi_carry_props i rejestruje menu, deklaracje load_map/save_loaded_asset nie są wywołane podczas importu; ControlRig/IKRig rejestrują workflow/menu. Log potwierdza trzy startup scripts. Brak alternatywnego zweryfikowanego parsera offline. 
EditorLoadingSavingSettings.h 94,129,171; ConfigCacheIni.cpp 1716,2317–2435: override -ini; UnrealEdEngine.cpp 545–570 i PackageAutoSaver.cpp 304,333–362: autosave w tick i guard; LaunchEngineLoop.cpp 3930–4090 commandlet; AutomationTest.cpp 544 smoke pomijane bez force; SourceControlSettings.cpp 58 SCCProvider. **Nie potwierdzono efektywnej wartości autosave przez Python** (properties niewystawione); świadomie użyto CLI override + nieinteraktywnej ścieżki commandlet bez normalnego tick edytora, bramki i monitoringu. Nie twierdzić, że property odczytano. Source control disabled w logu.
 
Polecenie wykonane (X = pełna ścieżka oryginału/Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X):
```text
UnrealEditor-Cmd.exe "<oryginał>/AST_V1_18.uproject" -run=PythonScript -Script="<X>/X2/export2.py" -UserDir="<X>/isolated/X2" -DisablePlugins=LudusAI -EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer -unattended -nullrhi -nosound -nosplash -SCCProvider=None -stdout -FullStdOutLogOutput -abslog="<X>/X2/UE-X2-attempt2.log" -ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False
```
Exe z D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Binaries/Win64. Próba 1 export.py / UE-X2.log, próba 3 imc.py / UE-X2-imc.log, pozostałe flagi identyczne. Faktyczne argv w process-private.json i process-imc-private.json.
Preflight: namespace bez reparse, początkowo pusty, >20GB wolnego, nie wykryto UE użytkownika. Rzeczywisty saved dir z Python: <X>/isolated/X2/Saved/; editor world /Temp/Untitled_0.Untitled. Nie wykonano SaveGame, PIE, gameplay, host/client ani BeginPlay. Backend SaveGameSystem nieznany; nie odblokowuje E. 
Monitoring: cykliczne hashe produkcyjnych save + lista/rozmiar/mtime 9903 wybranych chronionych plików, kontrola alertu, przed/po SHA 1001 pakietów +581 innych z A, 2341 znanych writer files (Saved/SaveGames/Config/Autosaves/DebugMenu/Ludus/LudusCache/.Aura/SourceControl/Collections), 3 produkcyjne save. W X2 2341 jest innym zestawem niż X1; nie sumować. Wszystkie 3 próby: zero wykrytych różnic SHA w 1582, zero zmian 2341 writer files, zero zmian metadata 9903, 3/3 save identyczne; monitor bez alertu i zakończony. Nie jest to kernel I/O attribution, pełne hashowanie całej instalacji ani wszystkich AppData. Dopuszczone logi/DDC/Intermediate: shader/cache w izolowanym namespace, zwykła automatyczna obsługa wspólnego Zen/DDC (log odnotował maintenance 8 drobnych plików i puste katalogi), nie ręczne czyszczenie. UBT ValidatePlatforms/OutputSDKs nie jest buildem gry. In-memory asset compression/rebuild przy odczycie, brak stwierdzonego zapisu assetów/binarnych w badanym zakresie. Nie zmieniano systemowych uprawnień, projektu, silnika ani backupu. Nie otwierano map gameplay.
 
Dowody SHA256:
- before-private.json c6bae111f47bdcab8e61fc4fd012b50cfde5fcc730524c189a44349a633ed776
- after-attempt1-private.json aab89d8c660298a6928b4fe533821c586e887b98108b5e94aeb70d1fd090fccd
- after-attempt2-private.json 724a1b5459ea5e7d0f098723596fa2fe6526f1ea964670ff22be58f3b9e6b4d9
- after-imc-private.json 3e17bcb3de105aba67536bc66a25722118df224405f1c8f19c7b2c93f6f02db6
- process-private.json c3c81bd490a8d4fc1cb254a72cb023f3028deb2ee7b43a587a93f8073b2b909e
- probe-private.json b35aa7d084130987af8d81f4166473bb33ad8f8d663687910b0243783fa5cd7d
- UE-X2.log 373f5451e325e6b7378adb648d68d4803b0dbc70886fbd45201d0db7bea02a73
- UE-X2-attempt2.log 1361a3ab5a3401752cd4e779ced8b0c6024c2787589a513b5605b7af7f499322
- process-imc-private.json 77cb8e7b02b34eb9d8f5394ec55f8523bc24f54b265244b6a8f699f102c1a109
- UE-X2-imc.log e7a3204b137e81e542d6cb8bf868d9442e576a91a5b64b554c74d7276d5287c3
