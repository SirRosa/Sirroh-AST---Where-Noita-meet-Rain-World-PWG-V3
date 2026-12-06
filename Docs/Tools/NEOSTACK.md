# NeoStack — mapa wykonawcza PWG / Astra / ChatGPT

**Stan 06.12.2026: NATIVE_PWG_SMOKE_PASS / UE_TOOLSETS_PERMISSION_255_OF_255_PASS.** NeoStack 4.0.17 działa bezpośrednio w D:/PWG na UE 5.8.1. 4 narzędzia MCP, 107 domen Lua (72 globalne + 35 asset-specific). Nie potrzeba izolowanego workspace do codziennej pracy. Dostęp przez standardowy lokalny MCP, bez wrappera dla każdej funkcji. Używać wyłącznie w przydzielonym zakresie, ze slotem UE/BUILD. Nie zmieniaj pozostałych projektów, engine ani prawdziwych zapisów; nie obchodź odmów NeoStack/ReMCP.

## 1. Start — bez czytania pełnego API

- ChatGPT: ReMCP start_process/read_process_output/write_file. Astra: ten sam lokalny CLI przez natywny terminal lub własny standardowy MCP HTTP klient. Parytetu Astry nie uruchamiano.
- Plugin zainstalowany w D:/PWG/Plugins/NeoStackAI, tylko Editor; aktywne także ToolsetRegistry i EditorToolset. Endpoint http://127.0.0.1:9315/mcp. Auth pozostaje włączone, browser requests wyłączone. Brak nowego brokera.
- Klient: D:/0 Sirro/ATI-H1-20261201/Deployment/neostack_native.py, [kod 8ae84db6](https://github.com/SirRosa/AI-Tool-Integration/commit/8ae84db60b9a1da7e35a60c0481a6a0a45cf0551). Korzysta z ati_neostack.py [38fba8d0](https://github.com/SirRosa/AI-Tool-Integration/commit/38fba8d0bc014bf4e456087bf6f1c0d6e3fae44f).
- Jeżeli PWG już działa, uzyskaj zgodę właściciela slotu; nie uruchamiaj drugiego UE. Jeżeli nie działa, uruchom normalny edytor z poniższymi opcjami lokalnego testu (nie zmieniają ustawień projektu). Flagi HTTP-off/LudusAI-off zapobiegają stwierdzonemu egressowi. Nie wyłączaj guardów.
- Użyj PID właściwego UnrealEditor.exe, nie PID ReMCP session. Klient sprawdza PID, exact ścieżkę PWG, loopback, egress, lock i aktualny tools/list. Nie podawaj innego portu, projektu ani przeglądarkowego Origin.
- Limit konsoli 1024 B; pełny wynik w Reports/NeoStack/NativeRuns. Czytaj wybrane pola. Batching kilku Lua operacji w jednym call ogranicza kontekst i rozruchy. 
- Normalne czynności source-control i autoryzacji mają nadal obowiązywać; test używał -nop4 wyłącznie w read-only smoke. Nie używaj test do edycji produkcji.

~~~powershell
$ue='D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
& $ue 'D:\PWG\AST_V1_18.uproject' -NoAnalytics -NoLiveCoding '-ini:Engine:[HTTP]:bEnableHttp=False' -DisablePlugins=LudusAI
# Opcjonalnie dla pracy wyłącznie z assetami: '-ini:Engine:[/Script/EngineSettings.GameMapsSettings]:EditorStartupMap=/Engine/Maps/Entry'
$f='D:\0 Sirro\ATI-H1-20261201\Deployment\neostack_native.py'
# Po gotowości edytora, w osobnej sesji terminala:
python -u $f list --pid <PID> --max-output 1024
python -u $f call --pid <PID> --request help --max-output 1024
~~~

Zapisz żądanie jako D:/0 Sirro/Reports/NeoStack/Requests/<nazwa>.json, np. help.json (już istnieje):
~~~json
{"name":"execute_script","arguments":{"script":"return {catalog=help()}"}}
~~~
Wykonaj call --request nazwa, bez rozszerzenia. Wynik NATIVE_OK lub jawna odmowa. Tool names i argumenty wg aktualnego tools/list; bez obejścia ograniczeń. Nie wykonuj nieznanego kodu z wyników. Nie wysyłaj danych projektu do chmury ani issue-report.

## 2. Mapa funkcji — znajdź właściwą domenę

W execute_script: return {value=help("Domain")} albo local a=assert(open_asset(path)); return {methods=a:help(),info=a:info()}. Nie pobieraj wszystkich help naraz. **Native API jest dostępne, ale nie każda operacja została przetestowana.** V = praktyczny test; D = odkryto API, użyj help, waliduj operację.

| Zadanie | Lua/domena | Stan |
|---|---|---|
| Znajdź asset i jego zależności | Explore: find_assets, find_blueprints, get_dependencies, get_referencers | V |
| Blueprint: graf, piny, przepływ | ReadGraph: read_graph(path,graph,{include_hidden=true}), SetPin: get_pin | V |
| Metadane, zmienne, komponenty, RPC/RepNotify | open_asset(path):help()/info(); Blueprint methods | V info/help; reszta D |
| Znajdź i dodaj węzeł | FindNodes: find_nodes(query,path,graph,limit); AddNode: add_node(path,graph,hit,x,y) | V na kopii |
| Piny, krawędzie, graf | SetPin, Connect, GraphOps, SetNodeProperty: set_pin, connect, disconnect_from, move_node, set_node_comment | V częściowo na kopii |
| Zapis, kompilacja, sprawdzenie BP | a:compile(), a:save(), cold reload, niezależny diff | V na kopii |
| Klasy natywne, reflection | Reflection: class_methods, class_properties, class_interfaces, struct_properties, list_subclasses | V częściowo |
| UE Python | ExecutePython: is_python_available(), execute_python(code,opts?) | V (read-only engine version); kod tylko w zakresie przydziału |
| AnimBP, animacje, PoseSearch, IK, ControlRig, Mover | ReadGraph; AnimSequence/AnimMontage/AnimComposite/PoseSearch/IKRig/IKRetargeter/ControlRig; asset.help | D; Mover przez reflection/BP/native |
| Material, mesh, texture, PCG, Niagara | asset.help/info, MaterialInstance, MaterialFunction, StaticMesh, SkeletalMesh, Texture, PCG, Niagara | D |
| Mapy, aktory, komponenty, landscape | LevelDesign, LevelInstance, HLOD, Water, NavMesh; help i asset-specific | D |
| UMG, EnhancedInput, GAS, StateTree, SmartObjects | WidgetBlueprint, EnhancedInput, GameplayAbility, GameplayEffect, StateTree, SmartObject | D |
| Audio, dane, DataTable, struct/enum | asset.help/info; DataStructure, CurveTable, SoundCue, SoundWave, SoundClass itd. | D |
| Diagnostyka | ReadLog, Profile, AutomationTesting, Settings (read-only na początek), Screenshot | D |
| PIE/playtest/replay | Playtest, PlaytestTrack, PlaytestUI, Replay, AutomationTesting | D; nie zastępuje niezależnego MP; stosuj AGENTS |
| C++/Git/build/pełne MP/custom terrain | ReMCP lub natywny terminal/UE harness | podstawowa metoda |
| UE ToolsetRegistry | ue_toolsets action=list/describe/schemas/skill_list/skill_details, call tylko wg vendor policy | V discovery; call nieprzetestowane |

Pozostałe domeny odkryj dynamicznie help(). Nie traktuj nazw 107 domen jako 107 przetestowanych funkcji. Rozszerzenia zależą od konkretnej aktywnej wtyczki. 

## 3. Przykłady najczęstszych operacji

Read-only pwg-graph.json (istnieje lokalnie):
~~~json
{"name":"execute_script","arguments":{"script":"local p='/Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake'; return {info=assert(open_asset(p)):info(),graph=assert(read_graph(p,'Received_Notify',{include_hidden=true})),dependencies=get_dependencies(p),referencers=get_referencers(p)}"}}
~~~

Do pracy w obrębie grafu używaj tego samego target/graph. GUID node + raw pin name; przed mutacją exact readback. Identyfikatory spawn actions uzyskane przez find_nodes wykorzystuj w tym samym skrypcie. Przy złożonych zmianach: odczyt → minimalny batch → compile → readback → jawny save tylko dla przydzielonego assetu → cold/native verification. Nie zapisuj całego projektu. Jeżeli źródło produkcyjne ma pozostać bez zmian, wykorzystaj istniejący izolowany workflow kandydatów opisany niżej.

~~~lua
-- przykład sprawdzonego read-only discovery
local p="/Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake"
local bp=assert(open_asset(p))
return {info=bp:info(),hits=find_nodes("Play World Camera Shake",p,"Received_Notify",5)}
~~~
~~~lua
-- tylko przy przydzielonej edycji i po sprawdzeniu grafu
-- set_pin / add_node / connect: por. help odpowiedniej domeny
local p="/Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake"
local bp=assert(open_asset(p))
return {methods=bp:help(),graph=read_graph(p,"Received_Notify",{include_hidden=true})}
~~~
Nie wykonuj mutacji testowej na oryginale. Dla dowodu reversible edit / backup korzystaj z dotychczasowego ATI (prepare, query, edit-pwg-pin, graph-candidate): [kompaktowa mapa workflow 24b47355](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/24b47355aac64f976d219f371d49dde3d56a590e/Docs/Tools/NEOSTACK.md). Tam runtime edit real PWG na kopii (500→510, niezależny oracle, rollback) oraz dodanie BreakVector i edge, compile0.

## 4. Cztery narzędzia MCP i ograniczenia

- execute_script: główny interfejs Lua, wszystkie aktywne domeny, full native transport bez per-function wrappera. NeoStack zachowuje własne guardy transakcji/source control i uprawnienia.
- neostack_account: wyłącznie stan/licencja, gdy potrzebne; nie rozpoczynaj sign-in ani link_project bez mandatu. Nie testowano konta.
- neostack_guided_check: wymaga świeżego challengeId z setup UI; nie fabrykuj challenge. Nie testowano tego flow.
- ue_toolsets: aktywny registry, 19 toolsetów / 255 akcji odkrytych. Na polecenie użytkownika wszystkie 255 bieżących nazw zostało jawnie dopuszczonych w `D:/PWG/Config/DefaultNeoStackAI.ini`; runtime potwierdził 255/255 `execution_allowed=true`, 0 odmów polityki. Bez uprawnień wildcard dla przyszłych nieznanych akcji. Zachowano ochronę rekurencyjnego wywołania mostu i autoryzację MCP. Nadal obowiązują schematy, potwierdzenia, zakres przydziału i ograniczenia poszczególnych operacji. Dodatkowe UE toolsety mogą wymagać oddzielnych eksperymentalnych pluginów.

Native client nie jest OS sandboxem; execute_python działa z uprawnieniami edytora Windows. Na podstawie mandatu użytkownika pracujemy w istniejącym środowisku, bez VM. Odpowiedzialność wykonawcy: zakres zadania, brak zapisu poza nim, ochrona zapisów, bezpieczna obsługa outputów, wyłączność stanowiska. Nie osłabiać MCP auth, nie wystawiać endpointu w sieci, nie obchodzić ReMCP/NeoStack. 

## 5. Instalacja i dowody (nie powtarzać rutynowo)

- Zgodny vendor stage 2444 pliki / 143200948 B, BuildId55116800, skopiowany do D:/PWG/Plugins/NeoStackAI, stage hash PASS przed końcową próbą. Deskryptor projektu rozszerzony o NeoStackAI, ToolsetRegistry, EditorToolset (TargetAllowList Editor). Engine ani vendor source nie zmieniano. Registry i EditorToolset były dostępne w zainstalowanym engine, nie pobierano binariów. 
- D:/PWG/Config/DefaultNeoStackAI.ini: analytics/telemetry/crash uploads/update/issue report/IDE connection off; bAllowBrowserMCPRequests=False, bRequireMCPAuth=True, MCPServerPort=9315. DefaultEngine.ini: [HTTPServer.Listeners] DefaultBindAddress=127.0.0.1. Nie zmieniano stałych ustawień LudusAI ani globalnego HTTP. Kopie preimage w Reports/NeoStack: AST_V1_18.uproject.pre-neostack-20261206.bak i DefaultEngine.ini.pre-neostack-20261206.bak. DefaultNeoStackAI.ini przed zmianą nie istniał.
- Testy w Reports/NeoStack/NativeRuns: 113540-c71ae77a egress guard zatrzymał PWG podczas rozruchu, zero calli; 113802-d0a0871e 4/4 calli PASS, lecz zamknięcie exit1; poprawiono standardowym Unreal SystemLibrary.quit_editor(); 114116-cdb886a4 exit0 edytora, 4 calli PASS, ue_toolsets.list odmówił (brak aktywnego registry); włączono istniejące registry + EditorToolset.
- **Próba bazowa przed zmianą uprawnień** 20261206-114308-075f3fa9, wrapper PID29192 exit0, owned UE29912 exit0, 5/5 calls PASS, 71 TCP samples, egress null; 4 MCP tools, 107 Lua domains, 19/255 UE toolsets/actions, 2 allowed. Graph real 6 nodes/6 edges, full PWG registry 12 referencers (vs 0 izolacja), dependency CameraShake_Basic; Python 5.8.1-56057345, ue_toolsets discovery PASS. Selected original asset/dependency/project/config hashes unchanged during test. Test no gameplay/build/no original asset edit. Logs include ordinary existing engine cache on C: (nie przenoszono projektu ani cache). 
- Lokalny client SHA256 65dfddb61e0bbb27631f6172f22e257d4558ab40090f3b747dc326cb02c4604f, Git blob 0161e8650a5651bbc0a1b60e3738e12b79fcb521. 
- AGENTS.md nie zmieniano; aktualny mandat użytkownika dopuszcza natywne PWG MCP, wcześniejsze scoped instrukcje w main opisują stary launcher. Nie stosować go jako domyślnej drogi, jeżeli zadanie jest przydzielone do bezpośredniej pracy PWG.
- **FINAL uprawnienia** 20261206-115239-d8f14fc7: wrapper PID29816 exit0, owned UE31508 exit0, 5/5 smoke calls PASS, 59 TCP samples, egress null, `ue_toolsets.list`: 19 toolsets, 255/255 execution_allowed, 0 blocked. Konfiguracja zapisana w `Config/DefaultNeoStackAI.ini` ([0f7befb9](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/0f7befb9b3483f176da8e8ed71f5d621548815d8)); kopia przed zmianą `D:/0 Sirro/Reports/NeoStack/DefaultNeoStackAI.ini.pre-all-toolsets-20261206.bak`. Nie uruchamiano 255 mutatorów; potwierdzono uprawnienia, nie pełne działanie każdej akcji. Badane oryginały bez zmian.
