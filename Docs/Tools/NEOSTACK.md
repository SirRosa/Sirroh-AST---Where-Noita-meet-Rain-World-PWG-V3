# NeoStack — kompaktowa mapa dla PWG / Astra / ChatGPT

**Stan 06.12.2026:** rzeczywisty read/probe/query/edycja BP na kopii PWG PASS_SCOPED. 95 domen z realnego help (62 globalne, 33 asset-specific); 28 operacji query, 6 akcji graph-candidate. Pełny surowy execute_script NIE jest dopuszczony na hoście. Poniżej najszybsza ścieżka do dostępnych funkcji. Szczegółowa wcześniejsza mapa i dowody: [3168b34d](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/3168b34dbfec41d19a4471c0ec84921b6cbcebda/Docs/Tools/NEOSTACK.md).

## 1. Start (nie czytaj całego API)

- ChatGPT: ReMCP start_process + read_process_output; Astra: ten sam lokalny CLI przez natywny terminal, jeśli ma dostęp do hosta. Nie uruchamiać Astry tylko do weryfikacji. Nie potrzeba dodatkowego brokera.
- Lokalny launcher: D:/0 Sirro/ATI-H1-20261201/Deployment/ati_neostack.py; [kod 38fba8d0](https://github.com/SirRosa/AI-Tool-Integration/commit/38fba8d0bc014bf4e456087bf6f1c0d6e3fae44f), blob 32faeb6c45c4a56b1ea6b6d4f5d5d3ded9845da0. SHA256 a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e.
- Źródło D:/PWG/Content, UE5.8.1 BuildId55116800, NeoStack 4.0.17. Uzgodnij slot UE/BUILD; nie zajmuj pulpitu. Własny owner/workspace; wybrane assety i zależności, max 32 pliki / 512 MiB. Content-only, .uasset/.uexp/.ubulk; brak automatycznego importu native classes i map.
- Najpierw prepare, potem probe lub query. Domyślnie --max-output 1024; pełny wynik w lokalnym Runs. Czytaj tylko potrzebne pola. Nie wykonuj check przed każdym wywołaniem (stagecheck jest w operacjach). Nie czytaj dokumentacji wszystkich domen.
- Nigdy nie zapisuj do produkcyjnego PWG podczas próby. Kandydat poza projektem, exact preimage/backup/rollback, integracja tylko zgodnie z przydziałem. Brak kodu gry, zapisów, zmian silnika.

~~~powershell
$f='D:\0 Sirro\ATI-H1-20261201\Deployment\ati_neostack.py'
python -u $f prepare --owner GP-XYZ --workspace bp-task --source pwg --asset 'Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake.uasset' --asset 'Blueprints/Cameras/CameraShake_Basic.uasset'
python -u $f probe --owner GP-XYZ --workspace bp-task --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --graph Received_Notify --query 'Play World Camera Shake' --max-output 1024
~~~
Powyższy asset to przykład sprawdzonej ścieżki, nie domyślny cel edycji. Zastąp go assetem z przydziału. Workspace: Deployment/Workspaces/<owner>/<workspace>. Nie używaj workspace analityka.

## 2. Mapa: wybór operacji według zadania

V = runtime PASS w podanym zakresie; S = obsługiwany wrapper, konkretna operacja nieprzetestowana; N = natywne API widoczne w help, niedopuszczone przez aktualny launcher.

| Zadanie | Użyj | Stan |
|---|---|---|
| Odczyt BP / piny / przepływ | probe, read, query read_graph/get_pin | V |
| Katalog narzędzi | query help bez domain; help z domain; asset.help | V |
| Metadane, grafy, zmienne, komponenty | query asset.info, asset.help; asset.get/list | info/help V, get/list S |
| Znajdź asset/BP w wybranym zbiorze | query find_assets/find_blueprints/get_sub_paths/asset_exists | pierwsze dwa V, reszta S |
| Zależności i referencje | probe lub query get_dependencies/get_referencers | V, tylko izolowany Registry |
| Klasy, properties, funkcje, interfejsy | query class_methods/class_properties/class_interfaces/struct_properties/list_subclasses | methods/properties V, reszta S |
| Węzły dostępne do dodania | query find_nodes, probe --query | V |
| Odczyt właściwości węzła | query list_node_properties/get_node_property | list V (pusty wynik dla badanego node), get S |
| Zmień jeden numeryczny pin | edit-pwg-pin (int/real; exact stary/nowy, native delta, candidate) | V |
| Zmień strukturę BP | graph-candidate: add_node/connect/move_node/set_node_comment/set_pin/disconnect_from | pierwsze 4 V; set_pin V przez osobny numeric wrapper, pozostałe warianty i disconnect S |
| Testy UE, pluginy, CVar, wydajność | query test_list/test_find/list_plugins/get_plugin/find_cvars/get_cvar/profile (odczyt) | S |
| AnimBP, ControlRig, IK, PoseSearch, Mover | help ReadGraph/ControlRig/IKRetargeter; asset.help/info/list | discovery V; runtime danej klasy N/S |
| Material, Niagara, PCG, UMG | help odpowiedniej domeny, asset.help/info/list | discovery V; mutatory N |
| Audio, mesh, texture, data assets | asset.help/info/list/get | discovery V; runtime danej klasy N/S |
| Mapy, aktory, landscape, level, world partition | help LevelDesign/LevelInstance/HLOD/Water/NavMesh | discovery V; wykonanie N, mapy nie są w aktualnym prepare |
| PIE, input, screenshot, replay, automatyzacja | help Playtest/PlaytestTrack/AutomationTesting/Screenshot/Replay/Profile | discovery V; runtime N; istniejący harness/tester MP |
| C++, Git, build, rzeczywiste SP/MP i pole terenu PWG | ReMCP / terminal / natywny harness | podstawowa droga, nie NeoStack |
| Python, invoke, console, config, source control, pliki, UE Toolsets | odpowiedni autoryzowany natywny workflow | N, nie włączaj surowego execute_script |

## 3. Query: jeden plik, do 16 operacji w jednym UE

ReMCP write_file zapisuje JSON jako query-<name>.json w swoim workspace (obok ati-owner.json). Następnie:
~~~powershell
python -u $f query --owner GP-XYZ --workspace bp-task --request audit --max-output 1024
~~~
Przykład query-audit.json (zmień target, graph, class według przydziału):
~~~json
{"queries":[
  {"op":"help"},
  {"op":"help","domain":"GraphOps"},
  {"op":"asset.help","target":"/Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake"},
  {"op":"class_methods","class":"GameplayStatics","filter":"CameraShake"},
  {"op":"find_assets","path":"/Game","pattern":"*Camera*","limit":10}
]}
~~~
Pełna składnia (28 nazw; op obowiązkowe, reszta wg wiersza):

| op | Pola |
|---|---|
| help | domain opcjonalne (puste = katalog) |
| asset.help, asset.info, asset_exists, get_dependencies, get_referencers | target |
| asset.get | target, property |
| asset.list | target, selector |
| find_assets, find_blueprints | path (domyślnie /Game), pattern, limit 1–100, offset 0–10000 |
| get_sub_paths | path |
| class_methods, class_properties, class_interfaces, struct_properties, list_subclasses | class, filter opcjonalnie |
| read_graph | target, graph |
| find_nodes | target, graph, query, limit 1–20 |
| get_pin | target, graph, node GUID, pin |
| get_node_property | target, graph, node GUID, property |
| list_node_properties | target, graph, node GUID |
| test_list, test_find, list_plugins, find_cvars | filter opcjonalnie |
| get_plugin, get_cvar | name |
| profile | verb: help/frame_stats/memory/snapshot/list_channels/status |

Nie podawaj surowego Lua, metod spoza listy ani nieznanych pól. Wszystkie targety muszą istnieć w workspace; find_* tylko /Game, niepełny Registry. Jeżeli nieznana sygnatura, odczytaj help właściwej domeny / asset.help zamiast zgadywać. Wynik QUERY_OK + exit0, query-results.json w Runs; nieudany batch pozostawia dotychczasowe wyniki, nie oznacza PASS całości. Odróżniaj pusty wynik od pełnej enumeracji.

## 4. Edycja: kandydat, nie produkcja

**Jedna liczbowa zmiana:** edit-pwg-pin, składnia:
~~~powershell
python -u $f edit-pwg-pin --owner GP-XYZ --workspace bp-task --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --graph Received_Notify --node AA7441ED431D361908C7EC83BCC32E7B --pin InnerRadius --pin-type real --old 500.000000 --new 510.000000 --source-sha 2c7f81f77de8f15b2f42d8035ff1e2601c37e9f8c8e25e5742ea73d5ee6bf30c --authorize PWG_ISOLATED_PIN_CANDIDATE
~~~
**Więcej zmian grafu:** graph-candidate, plik graph-<name>.json w workspace. Jeden target/graph, exact source_sha, maks. 12 działań. Przykład graph-structural.json (faktycznie sprawdzony):
~~~json
{"target":"/Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake",
 "graph":"Received_Notify","source_sha":"2c7f81f77de8f15b2f42d8035ff1e2601c37e9f8c8e25e5742ea73d5ee6bf30c",
 "actions":[
 {"op":"add_node","name":"Break Vector","alias":"@break","x":800,"y":400},
 {"op":"connect","from_node":"B021D6D2497AC221801F32834ADAC212","from_pin":"ReturnValue","to_node":"@break","to_pin":"InVec"},
 {"op":"move_node","node":"@break","x":900,"y":450},
 {"op":"set_node_comment","node":"@break","text":"ATI isolated graph candidate"}]}
~~~
~~~powershell
python -u $f graph-candidate --owner GP-XYZ --workspace bp-task --request structural --authorize PWG_ISOLATED_GRAPH_CANDIDATE
~~~
Dodatkowe akcje: set_pin {node,pin,pin_type:bool/int/real/string,old,new}; disconnect_from {from_node,from_pin,to_node,to_pin}. Node = GUID lub alias z poprzedniego add_node. Połączenie nie może automatycznie zastępować już podłączonego wejścia. Nie używaj niejednoznacznych akcji, a identyfikatorów find_nodes nie przenoś między sesjami. Compile, save, niezależne native snapshoty, kontrola hashy, rollback. GRAPH_CANDIDATE_COMPILED_REVIEW_REQUIRED wymaga sprawdzenia diffu neo-before/after oraz native-before/after; nie jest automatycznym odbiorem semantyki. Zachowane preimages i candidate-review-required.uasset. Brak zapisu do PWG. Bramka nie obsługuje targetu z sidecarami. Nie zmieniaj markerów workspace ani guardów.

## 5. Granica pełnego dostępu — istotne

NeoStack ma 95 domen wykrytych w uruchomionym UE, nie 95 niezależnych narzędzi MCP. Główny execute_script wywołuje Lua, w tym extension ExecutePython (arbitrary Python), invoke/subsystem, ustawienia, operacje plikowe i zewnętrzne. Native source-control guard nie jest ACL; LuaPathSandbox dopuszcza zapis w temp i projekcie. UE Toolsets ma odrębne allow/block; nie zmieniać. Loopback i sam workspace nie stanowią twardej izolacji hosta. Nie wystawiać surowego execute_script na aktualnym koncie Windows, nie obchodzić odmów ReMCP. Pełne wykonanie API wymaga osobnego odizolowanego środowiska z realną granicą systemową (oddzielna maszyna/VM, tylko kopia zadania RW, engine RO, bez pozostałych projektów i prawdziwych zapisów, ograniczony egress). Host: Windows 10 Home, brak Windows Sandbox.exe/Hyper-V Manager, HypervisorPresent=False; nie instalowano hypervisora i nie zmieniano uprawnień. Dalsza decyzja użytkownika tylko jeśli wymaga pełnego dowolnego wykonania; dla dostępnych operacji nie jest potrzebna. Parytet Astra nieprzetestowany; używa tego samego CLI, jeśli ma host.

## 6. Dowody i ograniczenia

Root lokalnych dowodów: Deployment/Workspaces/NEOSTACK-ANALYST/real-read01/Runs.
- read/probe/numeric edit: [poprzedni raport 3168b34d](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/3168b34dbfec41d19a4471c0ec84921b6cbcebda/Docs/Tools/NEOSTACK.md#12-korekta-ati--wyniki-real-pwg-i-uzycie-2026-12-06).
- query: PID31604 exit0, UE6984 exit0, 14/14 calli, 58 TCP samples, egress null, Runs/20261206-111851-88484429/query-results.json. Katalog 62 globalne + 33 asset domains; get_pin po rollback 500.000000. Pierwsza próba PID20516 exit1 (scalar return nie był JSON); poprawiono kopertę structured result. 13 różnych op w 14 wywołaniach; pozostałe op S. 
- graph-candidate: PID28300 exit0, owned UE34740, Runs/20261206-112205-2a6f8e53. 6→7 nodes, 6→7 connections. BreakVector GUID 2B1065F84FECC083FE539EB89BC625CE, GetActorLocation.ReturnValue→InVec, (900,450), komentarz potwierdzony. Native node i edge niezależnie potwierdzone po cold load; po ich odjęciu native eksport bez innych zmian (PID23384). Compile 0 errors/0 warnings; candidate SHA256 21c2dbf9f9aaa136a99d36d6b6a4ddfbc477a84f4dae069dd8cc0b818c50fad8. Oryginały i rollback kopii hash PASS. Nie jest pełną walidacją wszystkich pól UE.
- Negative scope: PID29768 exit1 target not in owned workspace (przed UE). Bez zmiany ACL, bez obejścia odmowy. Backup poprzedniego launchera: ati_neostack.py.pre-catalog-20261206.bak, SHA256 4ff97b0bf1b5843c59023dc2d0f02f46f1f850344dc903f4fe8560857aed6c6a.
- Nie wykonano testów wszystkich asset-specific API, map, PIE, MP, animacji ani dowolnego kodu. Nie zmieniono D:/PWG, silnika, AGENTS.md ani zapisów. Pełny dostęp pozostaje ograniczony bezpieczeństwem, nie mylić z 95 wykrytymi domenami.
