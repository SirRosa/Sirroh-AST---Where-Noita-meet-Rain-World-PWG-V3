# NeoStack_Raport — GP-040-A
Obserwacje z normalnej pracy, bez osobnego testowania NeoStack. 07.12.2026, NeoStack 4.0.17 / UE 5.8.1. Dowody lokalne: D:/0 Sirro/Reports/NeoStack/NativeRuns/<run>/result.json.

| Funkcja / zakres | Wynik | Obserwacja / dowód |
|---|---|---|
| read_graph(include_hidden=true) | OK | Odczyt rzeczywistych grafów BPC, IK, layer; pokazuje ukryte piny. 115122, 115233. |
| find_nodes | OK z ograniczeniem | Działa, ale zwraca fuzzy matches i kilka spawnerów tego samego gettera (różne nazwy/spacje). Nie zakładać unikalności po normalizacji; wybrać dokładny getter. 115558, 115654. |
| add_node, connect, disconnect_from, duplicate_nodes, set_pin | OK | 7 rzeczywistych krawędzi BPC, klon return node i enum input. 115406. |
| read_graph — nazwy pinów | NIESPÓJNOŚĆ API | connect przyjmuje raw 'else', read_graph pokazuje 'False'; pierwotna kontrola odrzuciła poprawny link. Uwzględnić oba aliasy. 115315, 115406. |
| list_node_properties, get_node_property, set_node_property | OK | Odczyt Node.AlphaInputType=Bool; zmiana na Float odsłoniła pin Alpha. 115233, 115654. |
| add_variable, find_nodes/getter, connect (AnimGraph) | OK | Dodanie PWGv3NativeIKWeight, połączenie z Alpha. 115654. |
| open_asset, compile, save | OK | BPC i oba AnimBP: 0 błędów/ostrzeżeń, zapis potwierdzony i hash plików zmieniony. 115449, 115517, 115727, 115835. |
| execute_script — rollback po Lua error | OK w obserwowanym zakresie | Nieudane skrypty wycofane; ponowny preflight tych samych preimages przeszedł. 115315, 115558. |
| help | OK / ograniczenie ergonomii | help('SetNodeProperty') działa, nazwa funkcji help('get_node_property') i 'NodeProperty' nie rozpoznane; help domeny, nie pojedynczej funkcji. 115233, 115503, 115528. |

**Nie są błędami NeoStack:** ukryty Alpha w oryginalnym grafie (Bool); błędne założenie o unikalności getterów w skrypcie; początkowa kontrola aliasu else. Realna niespójność: nazwy pinów w readback vs connect. Nie testowano innych funkcji. Brak dowodu crasha/utraty zapisów. Aktualizować wyłącznie po kolejnych rzeczywistych operacjach.
