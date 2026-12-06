# START — wywołanie wybranej funkcji (czytaj dopiero po wyborze)

**ChatGPT:** ReMCP write_file + start_process + read_process_output. **Astra:** natywny terminal (ten sam klient). Nie trzeba dodawać osobnego MCP do rozmowy ani tworzyć workspace. Nie uruchamiaj UE dla samego katalogu.

1. Uzyskaj przydział slotu UE/BUILD. Jeżeli właściwy PWG już działa, uzyskaj zgodę właściciela sesji; nie uruchamiaj drugiego UE.
2. Jeśli UE nie działa, uruchom D:/PWG. Klient wymaga dokładnego PID/ścieżki projektu, localhost i braku nie-loopback TCP. Flagi poniżej pochodzą ze sprawdzonego rozruchu.
~~~powershell
$ue='D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
& $ue 'D:\PWG\AST_V1_18.uproject' -NoAnalytics -NoLiveCoding '-ini:Engine:[HTTP]:bEnableHttp=False' -DisablePlugins=LudusAI
~~~
3. Po gotowości edytora (PID właściwego UnrealEditor.exe, nie sesji ReMCP) zapisz małe żądanie JSON w D:/0 Sirro/Reports/NeoStack/Requests/<nazwa>.json. Użyj własnej nazwy.
4. Wywołaj klienta. Poniżej podstaw rzeczywisty PID:
~~~powershell
$f='D:\0 Sirro\ATI-H1-20261201\Deployment\neostack_native.py'
python -u $f call --pid <PID> --request <nazwa> --max-output 1024
~~~
Przez ReMCP: start_process z analogicznym poleceniem i pełną ścieżką w cudzysłowie. Wynik NATIVE_OK lub jawna odmowa. Pełny wynik w Reports/NeoStack/NativeRuns/<run>/result.json; czytaj tylko niezbędne pola. Nie używaj list/tools-list rutynowo.

## A. NeoStack Lua

Globalna sygnatura (np. SetPin) — jedno konkretne help, nie cały katalog:
~~~json
{"name":"execute_script","arguments":{"script":"return {value=help('SetPin')}"}}
~~~
Metody konkretnego assetu (podstaw path):
~~~json
{"name":"execute_script","arguments":{"script":"local a=assert(open_asset('/Game/MyAsset')); return {methods=a:help()}"}}
~~~
Przykład rzeczywiście sprawdzonego odczytu:
~~~json
{"name":"execute_script","arguments":{"script":"return {graph=assert(read_graph('/Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake','Received_Notify',{include_hidden=true}))}"}}
~~~
Właściwe wywołanie składa się z Lua zgodnego z help. Łącz potrzebne wywołania w jeden skrypt, jeśli mają wspólny kontekst. GUID i raw pin name z rzeczywistego odczytu. Nie przenoś identyfikatorów spawn actions między sesjami.

## B. UE ToolsetRegistry

Pełna nazwa z pliku kategorii = nazwa zestawu + kropka + nazwa akcji. Przed pierwszym wywołaniem odczytaj schemat:
~~~json
{"name":"ue_toolsets","arguments":{"action":"describe","toolset_name":"editor_toolset.toolsets.blueprint.BlueprintTools"}}
~~~
Wynik opisuje narzędzia; wybierz tylko właściwe pola schematu. Wywołanie:
~~~json
{"name":"ue_toolsets","arguments":{"action":"call","toolset_name":"editor_toolset.toolsets.blueprint.BlueprintTools","tool_name":"editor_toolset.toolsets.blueprint.BlueprintTools.list_graphs","arguments":{}}}
~~~
Powyższe arguments={} to **szablon**, uzupełnij wymagane pola wg schematu. Obsłuż wymagane potwierdzenie zgodnie z interfejsem producenta; nie omijaj odmowy. Dopuszczenie 255/255 nie oznacza, że wszystkie wywołania zakończą się sukcesem.

## C. Zapis i test

Przed zmianą: przydział + readback/preimage. Po zmianie: compile (jeśli dotyczy), readback, zapis tylko wskazanego assetu, niezależna weryfikacja. Nie zapisuj całego projektu. Jeżeli zadanie zabrania modyfikacji oryginału, użyj [workflow kandydatów ATI](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/24b47355aac64f976d219f371d49dde3d56a590e/Docs/Tools/NEOSTACK.md). Rzeczywisty MP i C++/build: istniejący harness/terminal.

Nie zmieniaj auth, guardów, pozostałych projektów, engine ani prawdziwych zapisów; nie wysyłaj danych projektu do chmury. Python ma uprawnienia procesu UE. Nie stosuj Lua/Pythona jako obejścia odmowy. [Powrót do mapy](../NEOSTACK.md).
