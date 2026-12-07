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

## CP11 — odczyt faktycznego profilu AST (07.12, 13:18–13:23)
- **OK:** read_graph (Get Is Valid Climb Gap, AirPredictPath, BPFL_AST.GetParkourMontages, AST_GameInstance.GetParkourMontages), chooser info/list(rows)/list(columns), montage info/list(notifies/sections/segments), get('Parkour Montage') zwrócił pełną tablicę 95 montaży. NativeRuns 131830-58836152, 131944-45e13b1a, 132019-f0a686d7, 132116-4cb50822.
- **BŁĄD / ograniczenie:** Blueprint list_properties('Parkour') zwróciło target not found, mimo że get('Parkour Montage') zwrócił dane. Cała operacja oznaczona FAILED (132019-f0a686d7); nie używać list_properties w tym celu bez poprawnej sygnatury.
- **Niespójny status execute_python:** klient NATIVE_OK / exit0 mimo wewnętrznego # ERRORS (132157-f85fe80a: multiline w mode=statement; 132219-33877b71: UE odmawia odczytu protected Notifies). Pierwszy to błąd użycia, drugi to prawidłowe ograniczenie UE, nie błąd odczytu NeoStack. Status NATIVE_OK nie wystarcza: sprawdzaj # ERRORS i rezultat.
- **OK:** execute_python z pojedynczym exec(...), natywne publiczne MotionWarpingUtilities.get_motion_warping_windows_from_animation i extract_root_motion_from_animation. Odczyt obu rzeczywistych modyfikatorów, bez zmian assetów (132239-be75a83c, 132259-4ae67d93).
- Odmowa pierwszego wywołania z PID wrappera (not expected UE editor) prawidłowa, ponowiono z rzeczywistym PID26004. Brak osobnych testów NeoStack.