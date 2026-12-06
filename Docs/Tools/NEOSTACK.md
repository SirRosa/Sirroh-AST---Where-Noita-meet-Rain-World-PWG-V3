# NEOSTACK — mapa narzędzi dla PWG v3

Stan analizy: 2026-12-06. NeoStack 4.0.17 / ATI I1, Windows, UE 5.8.1 CL 56057345, BuildId 55116800 (pin instalacji wg launchera). Projekt docelowy: D:/PWG. Dokument nawigacyjny, nie grant uprawnień. AGENTS.md i ASTRA nadal obowiązują.

## 0. Najpierw sprawdź dostęp — stan po korekcie konfiguracji

**Stan: REAL_PWG_READ_PASS / PROBE_PASS / GUARDED_NUMERIC_PIN_CANDIDATE_PASS / PRODUCTION_WRITE_NOT_ENABLED.** Rzeczywisty odczyt i odwracalna edycja BP z D:/PWG potwierdzone 2026-12-06. Launcher działa na izolowanej kopii, nie na aktywnym projekcie. Nowe polecenia probe i edit-pwg-pin przeszły runtime. Pełne Lua i inne mutacje nie są odblokowane; nie utożsamiać jednego sprawdzonego typu edycji z całością NeoStack.

Launcher w ATI: [c47a9762](https://github.com/SirRosa/AI-Tool-Integration/commit/c47a9762041522efe0025a5897049d3bf67e79c7), gałąź work/ati-neostack-analyst. Git blob cfa3b4c85afce2f81c7551039b1223b623a2cc89; lokalny SHA256 4ff97b0bf1b5843c59023dc2d0f02f46f1f850344dc903f4fe8560857aed6c6a. Poprzedni dd413d6c zachowany jako Deployment/ati_neostack.py.pre-real-edit-20261206.bak (SHA256 9f6976f21edb0b3a91982f665dff46a7c8a22a02e6d942abcd7a059e7dc8c1ed).

Kopia przed zmianą: Deployment/ati_neostack.py.pre-20261206-neostack-analyst.bak; SHA256 522cb147d1976786a608e1f20551a0b91d6697d24ef16cc0ef2de50a66bb47bb (identyczna z oryginałem i blob 7f36bd5d1d35ad6f65b1ca963148bf4f4d3d78bf z ATI main).

**Rozróżniaj trzy poziomy:**
- **V — zweryfikowane runtime**: historyczne H1/H2/I1 i rzeczywiste PWG read/probe/edit-pwg-pin 06.12.2026. Zakres każdej próby osobno, nie globalny PASS.
- **S — statycznie potwierdzone**: nazwy, sygnatury i możliwości w lokalnym kodzie/skills 4.0.17. Runtime, licencja, rejestracja i integracja w konkretnym projekcie nie zostały potwierdzone.
- **O — opcjonalne**: integracja/plugin, zależność silnika lub dodatkowy moduł; obecność pliku nie dowodzi dostępności podczas sesji.

**Aktualny ATI nie jest ogólnym MCP dla agentów.** Domyślna ścieżka: prepare → probe (jedna sesja: metadane, zależności, referencje, graf, opcjonalne wyszukanie węzłów) → edit-pwg-pin (tylko niepodłączony, widoczny numeryczny input K2Node_CallFunction z exact preimage, compile/save, niezależny native cold read, rollback; kandydat poza produkcją). read i inspect nadal dostępne. Nie przyjmować surowego Lua/Python z chatu, nie otwierać portu, nie instalować wtyczki w żywym PWG. Dodatkowe funkcje S/O wymagają celowanego rozszerzenia lub natywnego workflow w odrębnie dopuszczonym środowisku.

## 1. Indeks zadanie → narzędzie

| Zadanie | Szukaj w sekcji | Dokładne funkcje | Dostęp teraz |
|---|---|---|---|
| Odczytać graf BP, połączenia i ukryte piny | [2](#2-ati--jedyna-dopuszczona-droga) / [3](#3-blueprint-i-grafy) | ATI read / read_graph | V fixture + real PWG |
| Znaleźć asset, klasę BP lub zależności | [4](#4-asset-registry-reflection-i-pliki) | find_assets, find_blueprints, get_dependencies, get_referencers | V probe: dependencies/referencers w izolacji; find_assets/find_blueprints S |
| CDO, komponenty BP, RPC i RepNotify | [3](#3-blueprint-i-grafy) | open_asset, bp:get, bp:info, class_properties | V probe: asset-info; pozostałe S |
| Zmienić pin, węzeł, połączenie lub BP | [3](#3-blueprint-i-grafy) | set_pin, find_nodes, add_node, connect, compile, save | V H2 + edit-pwg-pin real PWG; inne mutacje S; bez promocji |
| Odczytać aktory, komponenty, mapę, streaming | [5](#5-mapy-aktory-komponenty-i-teren) | open_level, list_actor_components, get_actor_properties, list_streaming_levels | S |
| Sprawdzić collision, skeletal/physics asset, animacje | [6](#6-animacje-rig-i-grafika) | open_asset, info, help, list, read_graph | S/O |
| Mover, Control Rig, IK, Pose Search | [6](#6-animacje-rig-i-grafika) | mover_info, mover_find, cr:list, read_graph | O |
| Materiały, Niagara, PCG, UI | [6](#6-animacje-rig-i-grafika) | open_asset, create_asset, read_graph, configure | S/O |
| Teren UE, splines, World Partition | [5](#5-mapy-aktory-komponenty-i-teren) | level:list, partition, open_mesh_terrain | S/O |
| Ustawienia, ini, pluginy, CVar | [7](#7-konfiguracja-logi-profilowanie) | get_setting, read_config, get_plugin, get_cvar | S |
| Błąd kompilacji, logi, FPS/trace | [7](#7-konfiguracja-logi-profilowanie) | read_log, profile, screenshot | S |
| Testy Automation | [8](#8-testy-gameplay-i-automation) | test_find, test_run, test_is_running, test_get_summary | S |
| PIE/MP, wejście, stan, screenshot | [8](#8-testy-gameplay-i-automation) | playtest_start, playtest_status, playtest_read_state, playtest_key | S |
| Obserwacja czasu, UI, replay | [8](#8-testy-gameplay-i-automation) | playtest_track_*, playtest_record_*, playtest_ui, replay_info | S |
| Brak znanej funkcji | [9](#9-kombinacje-i-oszczedzanie-kontekstu) | help, asset:help, ue_tool (opcjonalne) | S/O |
| C++/Git/build/pełne MP | [10](#10-kiedy-nie-uzywac-neostack) | terminal, ReMCP, native UE, harness | metoda podstawowa |

Wpisy S/O poza jawnie wymienionymi read/inspect/probe/edit-pwg-pin wymagają dostępnego, dozwolonego pełnego API; nie wywołuj ich przez obecny launcher. Przykładowe ścieżki /Game/Example/BP_Example, /Game/Maps/TargetMap i etykiety są placeholderami, nie stwierdzeniem istnienia assetów PWG.

## 2. ATI — jedyna dopuszczona droga

Launcher: D:/0 Sirro/ATI-H1-20261201/Deployment/ati_neostack.py
Stage: Deployment/Stage/4.0.17/NeoStackAI; manifest: Deployment/Stage/4.0.17/manifest.json.
Dokument operacyjny: [ATI AgentQuickStart](https://github.com/SirRosa/AI-Tool-Integration/blob/main/Docs/AgentQuickStart.md).

| CLI | Wymagania i użycie | Skutek / ograniczenie |
|---|---|---|
| check | python -u $f check | Sprawdza wersję silnika, BuildId, deskryptor i hash stage; nie uruchamia UE, ale czyta cały stage i bierze lock. Nie powtarzać rutynowo. |
| stage | python -u $f stage | Przygotowanie stage; operacja utrzymaniowa, nie rutynowa ani zalecana wykonawcom. |
| prepare | --owner ID --workspace NAME --source fixture albo pwg; dla pwg powtarzane --asset 'relative/file.uasset' | Kopia do własnego content-only workspace, max 32 pliki / 512 MiB, rozszerzenia uasset/uexp/ubulk; kopiuje także plugin. Źródło D:/PWG naprawione; marker wiąże source_root i hashe; stary/zmieniony zestaw odmówiony. |
| read | --owner ID --workspace NAME --target /Game/Path --graph NAME [--max-output 1024] | Uruchamia własny izolowany editor i wykonuje dokładnie read_graph(path,graph,{include_hidden=true}); wymaga istniejącego .uasset i nazwy grafu. Output 256–65536 B, default 12000; większe wyniki w Runs/graph.json. |
| inspect | --owner ID --workspace NAME --target /Game/Path --kind asset-info albo dependencies albo referencers [--max-output 1024] | Stałe read-only Lua; INSPECT_OK po zamknięciu i kontroli hashy; pełny wynik Runs/inspection.json. Tylko wybrane pakiety, referencje niepełnego Registry. Runtime PASS dla wszystkich 3 typów w probe na realnym BP. |
| probe | --owner ID --workspace NAME --target /Game/Path --graph NAME [--query "Node name"] [--limit 5] [--max-output 1024] | V: jedna sesja dla asset-info, dependencies, referencers, read_graph i opcjonalnego find_nodes (1–20 wyników). Runs/probe.json; akcje/spawnery tylko w bieżącej sesji, nie przenosić ID. |
| edit-pwg-pin | --owner, --workspace, --target, --graph, --node, --pin, --pin-type int/real, --old, --new, --source-sha, --authorize PWG_ISOLATED_PIN_CANDIDATE | V: real BP, jedna liczbowa wartość domyślna niepodłączonego wejścia. Dokładna wartość stara/nowa, GUID node, raw pin name; brak sidecarów targetu, max 32 pliki / 512 MiB jak prepare. Compile/save, native analyzer przed/po (pinowany BuildId i binaria), exact delta w jego eksporcie, rollback wszystkich wybranych pakietów, verified-candidate.uasset + edit-result.json. Nie zapisuje w PWG. |
| edit | --owner, --workspace, --target, --graph, --node, --pin, --old, --new, --authorize | Fail-closed: wyłącznie określony BP_H1/H1Probe, dokładne GUIDy i wartość 17→23, niezależny oracle. Historyczne H2; dla rzeczywistego PWG użyj edit-pwg-pin, nie edit. |
| retire | --owner ID --workspace NAME | Przenosi własny workspace do Retired; nie usuwa danych. Tylko własny zakończony workspace. |

Przykład historycznego fixture (nie uruchamiać bez wolnego slotu i powodu):
~~~powershell
$f='D:\0 Sirro\ATI-H1-20261201\Deployment\ati_neostack.py'
python -u $f read --owner ATI-D --workspace ready --target /Game/ATI/BP_H1 --graph H1Probe --max-output 1024
~~~

Szablon dla realnego BP **po uzgodnieniu slotu UE/BUILD i zależności**:
~~~powershell
python -u $f prepare --owner GP-XYZ --workspace bp-audit --source pwg --asset 'Example/BP_Example.uasset'
python -u $f read --owner GP-XYZ --workspace bp-audit --target /Game/Example/BP_Example --graph EventGraph --max-output 1024
python -u $f inspect --owner GP-XYZ --workspace bp-audit --target /Game/Example/BP_Example --kind asset-info --max-output 1024
python -u $f inspect --owner GP-XYZ --workspace bp-audit --target /Game/Example/BP_Example --kind dependencies --max-output 1024
# Zamiast osobnych read/inspect dla tego samego BP:
python -u $f probe --owner GP-XYZ --workspace bp-audit --target /Game/Example/BP_Example --graph EventGraph --query "Delay" --limit 5 --max-output 1024
~~~
Przykład faktycznie zaliczonej edycji jest w sekcji 12. Do kolejnych zadań użyj własnego owner/workspace i aktualnego hash źródła, nie edytuj wspólnego workspace analityka.
Powtórz --asset tylko dla jawnie ustalonych zależności i sidecarów. Nie kopiuj pełnego projektu. Workspace nie zawiera automatycznie modułów natywnych PWG, konfiguracji produkcyjnej ani wymaganych pluginów. Nie używaj wyników z brakującymi klasami/zależnościami jako prawdy o PWG. Dla map .umap prepare nie jest właściwą ścieżką (filtr rozszerzeń, read wymaga .uasset).

READ_OK/INSPECT_OK/PROBE_OK + exit 0 + zachowane hashe Content i źródeł PWG = sukces odczytu w tym workspace. Sam komunikat, fragment JSON lub isError=false nie wystarcza. Zachowuj tylko istotne pola i ścieżkę dowodu. Lock aktywny, zły owner, konflikt portu, integralność, nieprawidłowy profil lub entitlement → odmowa; nie kasuj locka, nie zatrzymuj cudzej sesji. Owner jest identyfikatorem zakresu, nie ACL. Monitor sieci próbkuje TCP; nie jest formalną izolacją UDP/child/process/packet-level.

### Astra kontra ChatGPT

| Warstwa | Astra (profil Codex) | Wykonawca ChatGPT |
|---|---|---|
| Droga wskazana przez AGENTS | Natywny terminal na tym samym hoście; ten sam launcher | ReMCP start_process + odczyt wyniku procesu; ten sam launcher |
| Dostęp do pliku | Deklarowany przez profil; nie wykonano próby Astry | Zweryfikowany odczyt launchera, stage i dowodów przez ReMCP w tej analizie |
| CLI i ograniczenia | Te same, JEŚLI uruchamia identyczny plik/stage i ma dostęp | Te same; brak bezpośredniego NeoStack namespace w aktualnym katalogu narzędzi ChatGPT |
| Pełne MCP / Lua | Producent opisuje Codex MCP, ale konkretna konfiguracja Astry i uprawnienia NIEPOTWIERDZONE | Brak potwierdzonego bezpośredniego MCP; ReMCP nie rozszerza autoryzacji ATI |
| Runtime PWG | Dostęp konkretnej Astry niepotwierdzony; ten sam CLI jeśli ma host/plik | V real read/probe/edit-pwg-pin przez ReMCP |
| Zasoby | Własny niezależny workspace zgodnie z profilem; wspólny host nadal wymaga koordynacji | UE/BUILD wyłącznie zgodnie z AGENTS; zwykły odczyt plików nie zajmuje UE |

Wniosek: równoważność funkcji **ograniczonego CLI** wynika z jednego programu, lecz nie jest praktycznie potwierdzona dla Astry. Nie zakładaj równości pełnych rejestrów MCP. Nie uruchomiono Astry. Dla autoryzowanej przyszłej sesji pełnego MCP porównać w obu klientach wersję/stage, faktyczne tools/list, schema i mały read-only fixture; odnotować integracje, entitlement, wynik i różnice. Nie robić tego w każdym zadaniu.

## 3. Blueprint i grafy

W pełnym NeoStack podstawowym narzędziem MCP jest **execute_script** z wymaganym argumentem script (string Lua). To nie zbiór osobnych MCP dla każdego BP. Kod rejestru pokazuje również narzędzia konta, guided check i warunkowy ue_toolsets (akcje UE 5.8 ToolsetRegistry); nie potrzebujesz ich do zwykłego grafu. Nie myl Lua binding z narzędziem bezpośrednio wystawionym agentowi.

Poniższe sygnatury są S poza historycznymi przypadkami V. Wzorcowy payload (nie polecenie ATI):
~~~json
{"script":"return read_graph('/Game/Example/BP_Example','EventGraph',{include_hidden=true})"}
~~~

| Funkcja / wymagane argumenty | Typowe zastosowanie PWG i przykład | Ograniczenia / wybór metody |
|---|---|---|
| read_graph(asset_path, graph_name?, opts?) | V fixture. return read_graph(p,"EventGraph",{include_hidden=true}); bez nazwy w pełnym API odkrywa grafy | Graf UE, nie dowód runtime; pin handles w obrębie sesji skryptu; hidden opcjonalne. Lepsze od ręcznego eksportera BP; ATI wymaga nazwy. |
| open_asset(path), a:help(), a:info() | local a=assert(open_asset(p)); return a:info() — klasa i dane assetu | Typy zależne od klasy; nil przy braku; możliwe załadowanie zależności. Lepsze niż ręczne czytanie binarnego .uasset. |
| bp:get(name), bp:get(component,property), bp:set(...) | return bp:get("SpringArm","TargetArmLength") — defaults/SCS, nie instancja PIE | CDO vs native defaults vs instancja; set zmienia asset. H1 CDO nie zostało udowodnione dopuszczonymi callami; probe asset-info potwierdzone na realnym BP, nie gwarantuje pełnego CDO. |
| bp:add_variable(name,type,opts), bp:add_component(name,class,parent?) | bp:add_variable("Lane","int",{default=0}); bp:add_component("SceneRoot","SceneComponent") | Mutacja tylko izolowana/zgodna z architekturą; typ assetu pełną ścieżką. Nie zastępuje native C++ kontraktu. |
| bp:add_function(name,{params,returns}), bp:add_custom_event(name,{params,...}), bp:add_event_dispatcher, bp:add_interface, bp:override_function, bp:add_timeline | bp:add_function("OnRep_CurrentLane"); bp:set_property("CurrentLane",{replicated=true}) | Replikacja deklarowana w assetcie nie dowodzi RPC ani autorytetu. Sprawdź sygnaturę konkretnej metody bp:help(); nie twórz dubli funkcji native. |
| find_nodes(query,asset_path?,graph_name?,max_results?) | return find_nodes("Delay",p,"EventGraph",5) — kompatybilny spawner | Query pierwsze! Wynik fuzzy; limit 1–100, default 10. Weryfikuj klasę, sygnaturę i piny, nie bierz ślepo pierwszego. |
| add_node(asset_path,graph_name,node_spec,x,y) | local n=add_node(p,"EventGraph",hits[1],400,0) | Właściwy spawner z find_nodes; graph schema; dla single-graph wariant bez graph_name wg help. Mutacja. |
| connect(from_handle,from_pin,to_handle,to_pin), disconnect_from(...) | assert(connect(a,"then",b,"execute")) | Handle z aktualnego read_graph/add_node; zgodność direction/type; potwierdzić linki po odczycie. |
| get_pin(handle,pin_name), set_pin(handle,pin_name,value), reset_pin(handle,pin_name) | V H2 + real PWG: edit-pwg-pin InnerRadius 500→510 | set dotyczy defaultu, nie wartości runtime; case-insensitive; sprawdź raw name, typ, kierunek, brak linku i unikalny pin. Wartości struktur Lua table; check stored_value. produkcja write blocked; kandydat edit-pwg-pin. |
| list_node_properties(handle), get_node_property(handle,property), set_node_property(handle,property,value), set_node_properties(handle,table) | return list_node_properties(h); set_node_property(h,"DefaultValue.R",0.5) | UPROPERTY może być na obiekcie węzła; przebudowa węzła, możliwa utrata pinów. Lepsze niż ręczny panel Details. |
| split_pin, recombine_pin, add_exec_pin, remove_exec_pin, convert_pin_type, promote_pin_to_variable, promote_pin_to_local_variable | split_pin(h,"Location"); convert_pin_type(h,"A","float") | Zależne od schema i typu węzła; mutują graf. Nie wymuszać po błędzie. |
| move_node, layout_nodes, distribute_nodes, set_node_comment, add_reroute_node, duplicate_nodes, delete_node, delete_nodes | layout_nodes(handles,{mode="topology"}) | Layout tylko kosmetyka; delete destrukcyjne. Nie stosować na produkcji; nie marnować czasu przed działającą funkcją. |
| bp:refresh(), bp:compile(), bp:save() | local c=bp:compile(); assert(c and c.success and c.error_count==0); assert(bp:save()) | compile/save oddzielnie od cold reload i MP; nie kompiluj w PIE. Zapisy tylko na własnej kopii przez H2 albo edit-pwg-pin. |

Przed użyciem pełnego API: help("ReadGraph"), help("FindNodes"), help("SetPin"), help("GraphOps"), bp:help(). Dla BP patrz lokalny skill neostack-blueprint. Nie traktuj nazw pinów ekranowych jako stabilnego identyfikatora.

## 4. Asset Registry, reflection i pliki

| Funkcja | Przykład / PWG | Ograniczenie i przewaga |
|---|---|---|
| find_assets(path,opts?) | return find_assets("/Game",{pattern="BP_*",limit=20}) — poszukiwanie assetów | max 5000; pattern/class/tag/recursive/offset; przy TRUNCATED stronicuj tylko potrzebny zakres. Registry szybszy niż skan binariów. |
| find_blueprints(path,opts?) | return find_blueprints("/Game",{parent="Character",limit=10}) | max 500; ładuje BP; filtry pattern,parent,component,interface,query; koszt większy niż find_assets. |
| get_dependencies(asset_path), get_referencers(asset_path) | return get_dependencies(p) — minimalny zestaw pakietów przed izolacją | V H1: zgodna suma zależności; brak rozdzielenia hard/soft w zweryfikowanym wyniku. V probe dependencies/referencers na realnym BP; wynik Registry tylko w przygotowanym podzbiorze. Nie gwarantuje runtime dynamic loads/native modules. |
| asset_exists(asset_path), get_sub_paths(base_path,recursive?) | return asset_exists(p) | Registry nie potwierdza load/compile ani semantyki. |
| create_asset(path,type,opts?), duplicate_asset(source_path,dest_name,dest_path?) | duplicate_asset(p,"BP_Probe","/Game/Tests") | Tworzenie/kopia może być dirty; jawny save, cold reload. World/Level duplicate odmowa na UE 5.8; użyj dedykowanej ścieżki mapy. |
| rename_asset(asset_path,new_name,new_path?), delete_asset(asset_path) | Tylko po przydziale i sprawdzeniu referencji; np. rename_asset(p,"BP_Probe2") w fixture | Destrukcyjne, redirectory, pakiety zależne, ryzyko utraty assetów. Nie uruchamiać w PWG przez ATI. |
| class_properties(target_or_class,opts?), class_methods, class_interfaces, struct_properties, list_subclasses | return class_properties("/Game/BP_Probe.BP_Probe_C",{editable_only=false}) | Reflection nie pokaże całej implementacji C++ i kontraktu autorytetu; potrzebuje załadowanej klasy. Lepsze niż zgadywanie UPROPERTY. |
| invoke(target,fn_name,args?), invoke_runtime(...), subsystem(class_name,scope?) | Najpierw class_methods; potem udokumentowana czysta funkcja na konkretnym obiekcie | Może uruchomić skutki uboczne, zmienić runtime; nie używać jako obejścia autoryzacji. |
| list_files(path,opts?), read_file(path,opts?), file_info(path) | return read_file("Config/DefaultEngine.ini",{offset=0,limit=40}) | Ścieżki ograniczone sandboxem; zwykły kod/logi czytaj bez UE (terminal/ReMCP), nie uruchamiaj editora tylko po to. |
| write_file, copy_file, move_file, delete_file | W dozwolonym fixture, np. write_file("Saved/Probe.txt","ok") | Modyfikacje FS; ReMCP/Git są właściwsze dla kodu; nie używać do obchodzenia izolacji. |

Źródło: bindingi Explore, OpenAsset, Reflection, ReadFile; domeny w help(). Asset class-specific a:list/a:get/a:configure zależą od typu.

## 5. Mapy, aktory, komponenty i teren

Wszystko S/O, nieobsługiwane przez ATI. Warunek: właściwy załadowany world/level w izolowanym editorze; wymagane pluginy i native classes. Zawsze rozróżniaj editor world od PIE.

| Narzędzie | Przykład / zastosowanie | Ograniczenia / przewaga |
|---|---|---|
| open_level(), level:info(), level:list(kind,filter?) | local l=assert(open_level()); return l:info() — faktyczna mapa; l:help() dla listy typów | Nie zakładaj mapy na podstawie nazwy; World Partition: unloaded actors mogą nie być w liście. |
| load_level(path), create_level(path,opts?), save_level_as(path), level:save() | create_level("/Game/Tests/L_Probe",{template="empty",open=true}) | Zmiana aktywnego świata, unsaved work; nowe assety i save; tylko własna sesja. Nie używać generic duplicate_asset dla Level. |
| level:add(kind,params), level:configure(kind,id,params), level:remove(kind,id) | l:add("volume",{class="NavMeshBoundsVolume",location={x=0,y=0,z=100},extent={x=500,y=500,z=200}}) | Native brush, actor/light/foliage/spline itp.; zmienia mapę, może rebuildować nav. Sprawdź help i l:list. |
| list_actor_components(actor), get_actor_properties(actor,opts?), get_actor_property(actor,property), get_component_properties(actor,comp,opts?) | return get_component_properties("Probe","Capsule",{all=true}) | Etykieta może nie być unikalna; changed_only porównuje CDO, default true dla komponentu. Odczyt editor ≠ runtime. |
| add_component(actor,params), configure_component(actor,name,params), remove_component(actor,name), set_actor_property(actor,property,value) | add_component("Probe",{type="StaticMeshComponent",name="Visual"}) | Własność instancji, transformy relative/world, inline edit-condition zmienia się automatycznie. Sprawdź zapis i readback; remove destrukcyjne. |
| duplicate_actor(name,opts?), duplicate_actors, select_actor, get_selected_actors, deselect_all, group_actors, ungroup_actors | duplicate_actor("Probe",{new_label="Probe_Copy",offset={x=100,y=0,z=0}}) | Mutacja/stan UI; unikaj globalnego zaznaczenia w cudzej sesji. |
| list_streaming_levels(), set_streaming_level(name,opts), add_streaming_level(package_path), remove_streaming_level(name) | return list_streaming_levels() — sublevels i ich stan | Nie dowodzi streamingu własnych chunków PWG ani World Partition runtime; add/remove zmienia mapę. |
| level:map_check(opts?) | return l:map_check({clear_log=false}) | Native Map Check, może zmieniać Message Log; nie zastępuje compile/PIE. |
| partition(verb,params), level:edit_layer(verb,params?), list_layers, get_actors_in_layer | l:edit_layer("list") — landscape layers; partition wg help | World Partition/Data Layers wymagają właściwego świata i wersji UE; konwersje duże i ryzykowne. |
| level:add("spline",...), level:add("spline_meshes",...), level:list("splines",filter?) | return l:list("splines",{actor="Road",sample_count=5}) | Native splines i mesh segments; nie utożsamiać z terenem PWG. |
| level:sculpt/paint/auto_paint, import_heightmap(params), import_weightmap(params), level:get_heightmap/get_weightmap | import_heightmap({file=".../Height.r16"}) tylko w fixture | Standard UE Landscape, nie destrukcyjny field/mesh PWG. Potencjalnie ciężkie, zapisuje duże pakiety. |
| open_mesh_terrain(path), create_mesh_terrain_sculpt(path,opts), terrain:add(kind,params), terrain:sample(params) | O: local t=open_mesh_terrain(terrain_path); return t:help() | MeshTerrain to integracja konkretnego systemu UE, nie automatycznie PWG. Nie migrować algorytmów do niej bez decyzji. |
| tick_component(actor,name,opts?) | tick_component("Probe","Visual",{count=1,delta=0.016}) | Ręczny TickComponent nie dowodzi normalnego world tick, network tick ani gameplay; mutuje stan. |

Źródło: LevelDesign, LevelInstance, HLOD, NavMesh i lokalne skills neostack-level-design, neostack-mesh-terrain. Dodatkowe funkcje li_list/li_edit/li_commit (Level Instance), geometry scripting, HLOD, foliage — tylko jeśli odpowiedni system w zadaniu. Nie zastępują własnych F6/J3 ani architektury chunk/field.

## 6. Animacje, rig i grafika

Wszystkie przykłady S/O; wymagają właściwych typów assetów, skeletonów i włączonej integracji. a = assert(open_asset(path)); a:help() identyfikuje dokładną listę operacji. Nie zakładaj, że wszystkie a:list/a:configure działają dla każdej klasy.

| Typ / funkcja | Praktyczny przykład | PWG i granice |
|---|---|---|
| AnimBlueprint: open_asset, bp.graphs, read_graph, bp:add_variable, graph:set_pin | return read_graph(path,"AnimGraph",{include_hidden=true}) | RIG: stan locomotion/transition, anim asset players. Compile nie potwierdza pose, wejścia ragdoll ani synchronizacji. |
| AnimSequence: a:set, a:set_bone_keys, a:info, a:save | sequence:set("bEnableRootMotion",true) | Root motion, bone keys, curve/notify; zmiany czasu i skeletonu wpływają na gameplay. Native animation preview i MP konieczne. |
| AnimMontage: a:list("slots"), a:add("segment"/"notify",params) | return montage:list("slots") | Montaż, sloty, notifies, motion warping; nie zakładaj poprawności slotów po samym zapisie. |
| BlendSpace: a:configure("axis"/"interpolation"/"settings",params), a:help | return blendspace:info() | Locomotion blend; sample i osie muszą pasować do speed/direction. |
| Skeleton, SkeletalMesh, PhysicsAsset, PoseAsset, AnimComposite | return assert(open_asset(physics_asset_path)):info() | Odczyt konfiguracji collision/bones/body constraints; edycje przez typowe metody typu wg a:help. Nie zastępuje dynamicznego kontaktu, solvera ani rzeczywistych testów RIG. |
| Control Rig (O): cr:list("graphs"/"shape_names"), cr:add, cr:configure, cr:set_control_value, read_graph | local cr=assert(open_asset(path)); return cr:list("graphs") | RigVM, hierarchia i kontrolki; zależne od pluginu. Nie przepisywać istniejącego GASP/RIG bez decyzji. |
| IKRig/IKRetargeter (O): a:set_mesh, auto_retarget, auto_map, run_batch_retarget | return assert(open_asset(rtg_path)):info() | Wymaga source/target mesh, rig i chain mapping; batch zapisuje assety, sprawdź bone tracks i cold load. |
| Mover (O): mover_info(component_path), mover_find({label,world}), handle:state(), handle:sample({frames}), queue_move/queue_mode/queue_modifier, cancel_modifier | return mover_info(component_path) | Przydatne do odczytu trybów, shared settings, prędkości, stance w izolacji. Queue zmienia rzeczywisty stan; nie stosować do fałszywego dowodu normalnego wejścia/replication. |
| Material: create_asset, read_graph, add_node, set_node_property; MaterialInstance: a:list("parameter_names"), a:configure("scalar"/"vector",params) | return mi:list("parameter_names") | Visual Foundation/field material; shader compile, parameter readback i obraz oddzielnie. |
| Niagara (O): a:add("emitter",params), a:configure("module",name,params), a:list("renderers",filter), a:compile | return ns:list("renderers",{emitter="Probe"}) | VFX, moduły i renderery; zależny od template, pluginu i runtime; nie dowód gameplay. |
| PCG (O): create_asset(path,"PCGGraph"), read_graph, a:list("nodes"), a:configure | return graph:list("nodes") | Dekoracje/autorskie POI; nie zastępuje deterministycznego generatora PWG ani własnego streamingu. |
| WidgetBlueprint: bp:add_widget(class,params), bp:configure_widget(name,params), read_graph | bp:add_widget("TextBlock",{name="Status",parent="Root"}) | HUD/diagnostyka; struktura widgetu nie dowodzi widoku gracza; użyj player_view po uruchomieniu. |
| DataTable/DataStructure, Curve/CurveTable, MaterialParamCollection, PhysicalMaterial, StaticMesh, Texture, Sound | return assert(open_asset(path)):info() | Parametry danych, collision, materiały i audio; discovery per asset; import/zmiany są mutacjami. |
| GameplayAbilities, EnhancedInput, Chooser, PoseSearch, StateTree, EQS, BehaviorTree, SmartObjects (S/O) | open_asset(path):help(); dla GAS efekt:configure("duration",params), ability:configure("policy",params) | Wyłącznie dla już zatwierdzonego systemu UE. Nie wprowadzaj GAS/StateTree itp. tylko dlatego, że NeoStack je obsługuje. |
| Sequencer, level sequence, media, Movie Render, MetaHuman, Paper2D, GeometryScripting (S/O) | return assert(open_asset(sequence_path)):help() | Narzędzia poboczne, odczytaj jeden odpowiedni skill przy konkretnym zadaniu; nie aktywuj masowo integracji. |

Lokalne skills: neostack-animbp, neostack-animation, neostack-animation-retarget, neostack-control-rig, neostack-mover, neostack-material, neostack-pcg, neostack-niagara, neostack-umg-widget, neostack-gameplay-abilities. Pozostałe moduły NSAI_*_Integration i katalog Resources/Integrations opisują dostępne rozszerzenia. Nie wszystkie są włączone; np. stub LuaBinding_ControlRig.cpp deleguje do integracji, nie dowodzi załadowanej funkcji.

## 7. Konfiguracja, logi, profilowanie

| Funkcja / parametry | Przykład / zastosowanie | Ograniczenie |
|---|---|---|
| list_settings(container?), search_settings(query,container?), get_setting(container,category,section), find_plugin_settings(plugin_name?) | return search_settings("Network","project"); potem uchwyt:list_properties() | Reflected ustawienia aktywnego projektu, nie pełne źródło hierarchii ini. |
| get_setting(...):get/:set/:save/:reset/:export_settings/:import_settings | uchwyt:get("Property") po discovery | Zapis/restore może mieć globalne skutki; nie edytować aktywnego PWG. Preferuj Git/ReMCP dla jawnego diff ini. |
| list_plugins(filter?), get_plugin(name), set_plugin_enabled(name,enabled) | return get_plugin("Mover") | set zapisuje .uproject, wymaga restartu; nie wyłączać zależności w celu uzyskania PASS. |
| get_cvar(name), find_cvars(query,opts?), set_cvar(name,value), exec_command(cmd) | return get_cvar("t.MaxFPS"); find_cvars("net.",{mode="prefix",limit=20}) | set/exec zmienia runtime; część CVar read-only/cheat. Nie obchodzić reguł. |
| read_config(file,section,key?), list_config_sections(file), write_config(file,section,key,value), remove_config | return read_config("DefaultEngine","/Script/Engine.Engine") po ustaleniu obsługiwanej nazwy pliku | Raw config ≠ efektywne ustawienie; write flush do dysku. Zwykłe pliki szybciej przeczyta terminal. |
| read_log(type,opts?) | return read_log("output",{...}) — help dla filtra kategorii/poziomu/limitu | output/message/compile/livecoding; compile aktywnie kompiluje, livecoding {compile=true} uruchamia kompilację, message clear/open ma skutek uboczny. Nie używać jako biernego odczytu. |
| profile(verb,opts?) | return profile("status"); profile("frame_stats"), profile("memory") | start/stop/analyze/snapshot/list_channels/list_presets; trace może generować duże dane i obciążać; nie dowodzi wydajności realnego MP. |
| screenshot(opts?) | screenshot({mode="level",max_dimension=1024,view_mode="wireframe"}) | Tryby active/level/asset, asset, focus_actor, camera, widget_capture. Zależne od viewport/RHI; możliwe zmiany widoku. Dla realnego ekranu spoza UE lepszy ReMCP. |

Profiluj na właściwej mapie, buildzie, obu rolach i po rzeczywistej interakcji. Nie ekstrapoluj prostego fixture do długotrwałego zachowania PWG.

## 8. Testy gameplay i Automation

S/O — statycznie istnieją, **nie są dopuszczone przez aktualny ATI**. Tylko przyszły autoryzowany tester na poprawnie zbudowanym, odizolowanym projekcie. UE/BUILD slot obowiązuje. Nie używać do zastąpienia istniejącego harnessu MP First.

| Funkcja | Przykład / użycie | Ograniczenie |
|---|---|---|
| test_list(filter?,tags?,flags?), test_find(pattern) | return test_find("Sirroh.PWG") | Wyłącznie zarejestrowane testy; odkrywaj wąski zakres. |
| test_run(test_names_or_filter,opts?), test_is_running(), test_get_summary(), test_get_results(filter_state?) | test_run("Sirroh.PWG.Example",{passes=1,timeout=120}) → odrębne poll → summary/results | Async, discovery wymaga ticków; wait=true odrzucone. timeout obejmuje discovery, nie kopiować jako uniwersalnego limitu testów. Nie mieszać ze starym wynikiem. |
| test_export_report(), test_get_report_path(), test_stop() | return test_get_summary() przed eksportem | Zapis raportu; stop tylko własnej próby. test_exclude/unexclude/clear_reports/set_settings/set_flags/set_dev_dir zmieniają konfigurację lub dowody; nie używać w celu PASS. |
| playtest_preflight(), playtest_start(opts?), playtest_status(), playtest_wait_for_pie(opts?), playtest_stop() | playtest_start({map=map,clients=2,network_mode="listen_server",run_under_one_process=true}) | In-process PIE/SIE, clients 1–10; map, mode, server_port, use_new_window. Nie dowodzi osobnych procesów ani packaged MP. Preflight Nanite/SM6 nie certyfikuje całości. |
| playtest_add_client({timeout=...}) | Odczyt faktycznego nowego pie_instance i połączenia | Wymaga aktywnej in-process sieci i servera; to nie implementacja late join PWG. Late Join pozostaje poza zakresem bez decyzji i działającego providera. |
| playtest_read_state(opts) | return playtest_read_state({pie_instance=0,label="Probe",properties={"CurrentLane"}}) | Dokładny actor/name/path,label,class,tag,component i pie_instance; zwraca value/type/serialized. Nie zgaduj roli po indeksie. |
| playtest_key(opts), playtest_axis(opts), playtest_click(opts?), playtest_text(text,opts?), playtest_console(command,opts?) | playtest_key({pie_instance=i,key="SpaceBar",event="pressed"}); playtest_wait_frames(1); playtest_key({pie_instance=i,key="SpaceBar",event="released"}) | Simulowane wejście, nie fizyczny input; EnhancedInput zależny od mappingu. Nie zastępuj rzeczywistego inputu bez dowodu dispatch. |
| playtest_wait(seconds), playtest_wait_frames(frames), playtest_wait_until(condition,opts?), playtest_assert(name,fn,opts?) | playtest_wait_until(function() return playtest_status().in_progress end,{timeout=15}) | Yield pozwala tickować; wynik sprawdzić, nie spać/blokować game thread, timeout warunku ≠ limit całej próby. |
| playtest_log_marker(), playtest_log_contains(text,opts?), playtest_assert_log_contains(text,opts?) | local m=playtest_log_marker(); return playtest_assert_log_contains("BeginPlay",{since=m,timeout=5}) | Marker przed akcją; nie akceptować starego logu ani tekstu jako wyłącznego dowodu. |
| playtest_observe(opts?), playtest_screenshot_marker(opts?), playtest_assert_screenshot_changed(before,after?) | playtest_observe({pie_instance=i,capture_mode="player_view",max_dimension=1024}) | scene pomija UI; player_view z UI; zmiana hasha ≠ poprawna mechanika. |
| playtest_record_start/mark/burst/stop/status/review, playtest_track_start/stop/status/summary/join | playtest_record_start({arm=true,stills={interval=0.1},label="jump"}); playtest_record_mark("jump_pressed") | Dowód osi czasu, próbkowanie; track konfiguruj wg help("PlaytestTrack") i selektorów; ogranicz frames, nie usuwaj materiału dowodowego. |
| playtest_survey(opts?), playtest_ui_snapshot(opts?), playtest_ui(opts) | return playtest_ui_snapshot({pie_instance=i}) | Rozpoznawanie runtime UI/świata, zależne od viewport; nie mylić z edytorem. |
| replay_list(path?), replay_info(name,path?), replay_get_events, replay_get_checkpoints, replay_validate | return replay_list() | Replay UE wymaga faktycznego replaya; nie implementuje zapisu PWG; nie usuwać/zmieniać replayów dowodowych. |
| playtest_write_state(opts) | NIE do odbioru gameplayu; tylko autoryzowany fixture z dokładnym selektorem i property/value | Bezpośredni zapis scalar property może ominąć normalne wejście, autorytet, replication. Nie uznawać za dowód gameplay. |

Przykład planu testu (nie uruchomiono):
~~~lua
local s=playtest_start({map="/Game/Maps/TargetMap",clients=2,network_mode="listen_server",run_under_one_process=true})
-- verify s.ok, readiness and actual roles using playtest_status()
-- select host/client by net_mode + player identity, not assumed numeric index
-- read baseline, send ordinary input to the selected role, read both after
-- collect marker-scoped logs and player_view if needed
-- always stop only your own session, verify stop and clean state
~~~
Nie zastępuje host+client w dwóch procesach; dla PWG właściwy jest istniejący harness/tester, rzeczywiste J3/F6/reset/disconnect/authority i mapy zadania. Nie powtarzaj zamkniętego GP-020 bez powodu.

## 9. Kombinacje i oszczędzanie kontekstu

1. **BP forensic:** najpierw sprawdź wersję i pełną ścieżkę; find_assets z małym limitem → get_dependencies → odczyt dokładnego grafu z include_hidden → odfiltruj konkretne GUIDy, raw pin names, types, link edges. Dzisiaj read/probe real PWG PASS; użyj probe, gdy potrzebujesz kilku operacji razem. Nie improwizuj pełnego API.
2. **Asset audit:** find_assets → open_asset:info → class_properties/get → minimalny porównawczy odczyt. W ATI użyj probe lub inspect, oba opierają się na zweryfikowanych na realnym BP funkcjach. W przypadku brakujących klas natywnych przerwij i przejdź do właściwego native exportera.
3. **Przyszła autoryzowana edycja:** read_graph → wybór dokładnego node/pin → find_nodes/add_node/connect lub set_pin → compile → save → cold reload → porównanie delta + niezależny oracle. Rollback i dowód nie mogą opierać się wyłącznie na wyniku narzędzia edytującego.
4. **Map/rig/visual:** l:info → list_actor_components → właściwy asset:info → minimalny screenshot/PIE state. Nie skanuj całego świata. Nie uruchamiaj PIE dla statycznego pytania.
5. **Test:** status/role → baseline → normal input → bounded wait → readback obu ról → log marker → stop/cleanup. Do badań czasu track/record w wąskim oknie. Jeśli potrzebne osobne procesy, native harness od początku.
6. **Discovery:** po odrębnej autoryzacji pełnego MCP, execute_script z help("ReadGraph") (funkcja sama loguje wynik) lub a:help() na jednym typie assetu. help() bez argumentu zwraca spis domen. ue_tool("list") / ue_tool("describe",opts) i ue_toolsets tylko w UE 5.8 gdy zarejestrowane, a "call" wymaga toolset_name, tool_name i arguments oraz allow/block policy. Nie rób pełnego dump tools/list ani wszystkich skills w każdej turze.

**Reguła kosztu:** jedna konkretna potrzeba → jedno celowane narzędzie → weryfikacja. Zgrupuj zależne od siebie operacje Lua w jednej sesji (handles są rejestrowane przez read_graph/add_node), lecz nie grupuj niezależnych niebezpiecznych mutacji. W Lua zwracaj kilka pól/liczby zamiast całych obiektów; w ATI --max-output 1024 i doczyt lokalnego graph.json, inspection.json albo probe.json. Nie zmieniaj launchera tylko dla wygody. Stronicuj wyniki; nie wklejaj logów i obrazów w całości. Zapisuj ścieżkę dowodu, wersję, mapę i rolę; nie duplikuj raportów. Po dwóch nieskutecznych próbach zmień podejście zamiast zwiększać skan.

## 10. Kiedy nie uzywac NeoStack

| Potrzeba | Lepsza metoda |
|---|---|
| Kod C++, header, ini, Git diff, Actions, tekstowe raporty | Astra: terminal/Git; ChatGPT: ReMCP/GitHub. UE niepotrzebny. |
| Build, UHT/UBT/UAT, native automation, commandlet, cook | Aktualny natywny workflow/tester; NeoStack nie zastępuje kompilatora. |
| Prawdziwy multiplayer, oddzielne PID, writer authority, reset, networking, late join | Istniejący native harness PWG + dowody host/client; PIE nie jest ekwiwalentem. |
| Własny field/terrain, deterministyczność, chunk lifecycle, serializacja | Własne API PWG, testy native i ślady. Landscape/PCG/MeshTerrain nie są zamiennikami. |
| Widoczny stan desktopu, crash dialog, proces, RAM/dysk, PID | ReMCP, systemowe narzędzia; NeoStack działa wewnątrz UE. |
| Asset z brakującymi native class/plugin dependencies | Właściwe odizolowane środowisko native; nie usuwaj zależności, aby wymusić odczyt. |
| Mutacja produkcyjnego assetu, dowolny Python/Lua, zapisy projektu | Obecny ATI nie wykonuje dowolnego Lua/Python ani promocji do produkcji. edit-pwg-pin dostarcza tylko zweryfikowanego kandydata. |
| Jednorazowe wyszukanie assetu po nazwie w drzewie plików | ReMCP list_directory lub terminal; nie uruchamiać UE. |

## 11. Dowody i ograniczenia weryfikacji

Lokalna baza: D:/0 Sirro/ATI-H1-20261201.
- Deployment/ati_neostack.py — odczytano realne CLI, fixed read_graph, limity, warunek H2 edit i stagecheck; poprawiono stałą PWG, dodano inspect i weryfikację aktualności źródła.
- Deployment/Stage/4.0.17/NeoStackAI/Source/NeoStackAI/Private/Tools/NeoStackToolRegistry.cpp i ExecuteNeoStackLuaTool.cpp — core MCP i wymagany script; większość funkcji to Lua bindings.
- Source/NeoStackAI/Private/Lua/Bindings/LuaBinding_*.cpp (w stage), Resources/Skills/neostack-*/SKILL.md, Resources/Integrations — źródło nazw/sygnatur i opcjonalnych domen. Lokalna dokumentacja z konkretnej wersji ma pierwszeństwo przed zmiennym web.
- Pilot/Evidence/comparison.json: H1 event 3 nodes/8 pins, function 4 nodes/16 pins/3 hidden/3 edges, repeat_equal, mismatches=[]; zależności union_match, bez hard/soft; CDO NOT_EXPOSED_BY_ALLOWED_CALLS; negative explicit_failure mimo structured_isError=false.
- H2/comparison.json: native i Neo reload value 23, rollback 17, unexpected=[], native_vs_neo=[]; to pojedynczy pin w fixture, nie ogólna edycja.
- Deployment/Workspaces/ATI-D/ready/Runs/20261201-092525-d520334a/run.json: exit 0, egress null, 36 próbek TCP, initialize + tools/list + tools/call. Sąsiadujący graph.json istnieje. 20261201-092628-7750f6a1/oracle-smoke.json: PASS, 17, matches_H2_oracle. Pozytywnej edycji przez nowy wrapper nie powtórzono (QuickStart).
- AGENTS.md PWG: ASTRA / NeoStack — [aktualne zasady](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/main/AGENTS.md). ATI: [AgentQuickStart](https://github.com/SirRosa/AI-Tool-Integration/blob/main/Docs/AgentQuickStart.md) (blob 93c1d6528d6a23ac08d9677a10d978635cdbdb3c).
- Producent: [docs](https://docs.neostack.dev/), [MCP configuration](https://docs.neostack.dev/getting-started/configuration/), [compatibility](https://neostack.dev/compatibility), [changelog](https://docs.neostack.dev/changelog/). Deklaracje publiczne nie potwierdzają lokalnych entitlement ani rejestracji rozszerzeń.

Pierwsza analiza była bez UE; dalszy etap §12 uruchomił izolowane UE, rzeczywiste MCP i natywny commandlet bez builda, Astry, gameplayu, destrukcyjnych testów lub zmian D:/PWG. Nie powtarzano H1/H2/I1. Statyczna mapa istotnych funkcji oraz nawigacja do pozostałych domen, nie pełny katalog wszystkich metod każdego pluginu. stagecheck i warunek entitlement zostały sprawdzone przez zaliczone wywołania runtime; natywna konfiguracja Astry nadal niepotwierdzona. Nie deklaruj pełnego parytetu, produkcyjnej gotowości lub runtime PASS.

## 12. Korekta ATI — wyniki real PWG i użycie (2026-12-06)

### Stan i dowody

- Poprzedni etap: 32/32 offline, PID18484 exit0; D:/0 Sirro/Reports/NeoStack/ATI-configuration-offline.json. Testy mock nie są runtime. Błędne źródło PWG naprawione, stagecheck pinowany, oryginał zachowany.
- Real workspace: Deployment/Workspaces/NEOSTACK-ANALYST/real-read01, owner NEOSTACK-ANALYST. Prepare PID23700 exit0; wyłącznie dwa realne pakiety z D:/PWG/Content, BP_AnimNotify_SimpleCameraShake (SHA256 2c7f81f77de8f15b2f42d8035ff1e2601c37e9f8c8e25e5742ea73d5ee6bf30c) i CameraShake_Basic (ef547e5a4006983c1c7027623846021c9a9bc6ffee16f3c3a96fa4217b5d3844). Pozostałe źródła nie były kopiowane.
- READ: PID18072 exit0, owned UE21884 exit0, schema PASS, 119 TCP samples, egress null, Received_Notify 6 nodes/6 connections, 15139 B wire result, --max-output 1024 (pełny plik Runs/20261206-105907-4439c791/graph.json, run.json). 
- EDIT: PID12868 exit0, native before31912 exit0, NeoStack29968 exit0, native after17580 exit0, egress null. Runs/20261206-110350-11610a1d: Native-before/snapshot.json, neo-before.json, neo-after.json, Native-after/snapshot.json, edit-result.json, verified-candidate.uasset. Node AA7441ED431D361908C7EC83BCC32E7B, PlayWorldCameraShake, input InnerRadius real<float>, unlinked, visible. Exact 500.000000→510.000000, compile success 0 errors/0 warnings; native before/after JSON identical po usunięciu AnalysisTimestamp i oczekiwanej jednej wartości LiteralValues. Niezależny offline recheck całego grafu NeoStack (PID33652): identyczny poza default InnerRadius. Natywny oracle potwierdza pełny zakres eksportu BlueprintAnalyzer, nie wszystkie ukryte pola UE; brak formalnego dowodu semantyki całego pakietu. Hash kandydata 3a5d569889772a83560e35b5da885b254b6e58156b19b76b2055cc3fe448b4ee. Niezależny rehash PID30260: oryginały, rollback obu kopii i kandydat zgodne. Brak zmian produkcyjnych.
- PROBE: PID34020 exit0, owned UE30444 exit0, 53 TCP samples, egress null. Runs/20261206-110729-cb17282b/probe.json: BP parent AnimNotify, dwa grafy Received_Notify (6), GetNotifyName (2), 1 variable; 1 dependency CameraShake_Basic, 0 referencers w izolowanym Registry (nie całym PWG); find_nodes "Play World Camera Shake" 1 wynik score100; graph 6/6; wire 16109 B, wynik limitowany. Pięć wywołań w jednej sesji UE. Metadane BP wymagają specjalnej obsługi uchwytu _open_blueprint (type z jego struktury).
- Pierwsze próby nie ukryte: PID33936 exit1 przed edycją, commandlet Python źle interpretował backslash w ścieżce; naprawiono as_posix. PID32440 exit1 metadata mismatch, Blueprint handle nie miał a.type; naprawiono zgodnie z kontraktem. Obie poprawione próby PASS. Osobny dodatkowy skrypt weryfikacyjny z subprocess dla złego SHA odmówiony przez politykę ReMCP; nie ponawiano go ani nie zmieniano uprawnień. Poprzednia bramka i testy odmowy pozostają, rzeczywisty negatywny przypadek nowego CLI NOT_RUN.
- UE/BUILD: świeży census brak UE/BUILD i aktywnego locka przed przygotowaniem, GP020/030 brak pending; jedyne własne zlecenie ATI. Procesy własne zakończone. Nie wykonywano gameplay, build, modyfikacji PWG/engine/zapisów, nie uruchomiono Astry.

### Najprostszy workflow dla wykonawcy

~~~powershell
$f='D:\0 Sirro\ATI-H1-20261201\Deployment\ati_neostack.py'
# Własny owner/workspace i jawna lista pakietów; najpierw slot UE/BUILD:
python -u $f prepare --owner GP-XYZ --workspace notify-audit --source pwg --asset 'Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake.uasset' --asset 'Blueprints/Cameras/CameraShake_Basic.uasset'
python -u $f probe --owner GP-XYZ --workspace notify-audit --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --graph Received_Notify --query 'Play World Camera Shake' --max-output 1024
# Tylko przy jawnie przydzielonej edycji: wymagana aktualna SHA i dokładne dane z probe.
# Poniższe to przykład zweryfikowanego przypadku, nie polecenie zmiany PWG:
python -u $f edit-pwg-pin --owner GP-XYZ --workspace notify-audit --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --graph Received_Notify --node AA7441ED431D361908C7EC83BCC32E7B --pin InnerRadius --pin-type real --old 500.000000 --new 510.000000 --source-sha 2c7f81f77de8f15b2f42d8035ff1e2601c37e9f8c8e25e5742ea73d5ee6bf30c --authorize PWG_ISOLATED_PIN_CANDIDATE
~~~

Kandydat jest gotowy do oddzielnego odbioru integracyjnego, nie jest automatycznie wdrożony. Po edit-pwg-pin workspace pozostaje preimage; następna zmiana względem innego baseline wymaga nowej izolowanej kopii i weryfikacji. Nie używać tokenu authorize jako dowodu rzeczywistego przydziału. Snapshot native używa lokalnego, istniejącego BlueprintAnalyzer 1.1.3, dokładnie przypiętego deskryptora i DLL (BuildId55116800), minimalnych kopii pakietów, standardowego UE PythonScriptCommandlet, bez NeoStack i bez kompilacji kodu. Nie pobierać vendor plików do Git. Gdy pin, hash, node, sidecar, plugin lub niezależny diff nie pasuje, fail closed. Zapis innych typów i modyfikacje produkcji wymagają właściwego narzędzia i osobnego, konkretnego kontraktu edycji. Nie ma ustawienia ACL, które bezpiecznie zapewnia nieograniczone execute_script przy tych granicach.

**Najprostsza wspierana konfiguracja teraz:** ten sam lokalny CLI dla Astra/ChatGPT, używający standardowego execute_script wewnątrz izolowanej sesji; ReMCP jest transportem ChatGPT. Nie jest potrzebny nowy broker ani instalacja produkcyjna. Rozszerzenia z pozostałych sekcji wprowadzać dla konkretnych operacji po dowodzie, nie pełen surowy Lua. Szczególnie BP z klasami natywnymi PWG, mapy, animacje, Mover i PIE nadal nie mają potwierdzonego runtime w tym content-only launcherze. Przy braku klas natywnych stosować istniejący natywny harness/izolowaną konfigurację projektu, nie wyłączać zależności. Nie wprowadzaj rozbudowanej infrastruktury tylko dla pokrycia katalogu.
