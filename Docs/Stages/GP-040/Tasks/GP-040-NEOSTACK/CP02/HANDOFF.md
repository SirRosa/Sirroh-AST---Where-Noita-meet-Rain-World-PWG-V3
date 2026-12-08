# GP-040-NEOSTACK CP02 — diagnoza CP88 i rejestr problemów (08.12.2026)

Status: DIAGNOSED_LOCAL_VALIDATOR / CP02 PASS_OFFLINE / NOT_DEPLOYED / LIVE_NOT_RUN. GP-040-A10 zachowuje slot. Nie ponawiano żadnego odmówionego wywołania, nie wysyłano MCP, nie uruchamiano UE/buildów, nie zmieniano D:/PWG, konfiguracji, vendor pluginu, sieci ani guardów.

## P0: invalid owner/workspace (A10 CP88, A6 CP40)

Dowody:
- GitHub d119d491ce3def90f602f068bbd6063e7cc8e466, Docs/Stages/GP-040/Evidence/A/CP88/CP88-CLOSING.md.
- D:/0 Sirro/Reports/GP-040-A/NeoStack_Raport.md linia 4; centralny D:/0 Sirro/Reports/NeoStack/NeoStack_Raport.md, CP38 i CP40.
- ReMCP read_process_output PID31968: exit1, dokładnie {"status": "REFUSED_OR_FAILED", "reason": "invalid owner/workspace"}. list_sessions zachowało tylko prefiks polecenia, do "--"; nie ustalono literalnego argumentu --request. Próba odzyskania historii rozmowy nie dała wyniku.
- Istnieje pusty NativeRuns/20261208-051306-131cebf1; nie ma request.json ani result.json z tej próby. To wspiera lokalną odmowę przed tools/call, nie dowodzi wykonania grafu. Zarejestrowanie czterech narzędzi przez MCPServer nie dowodzi dostępu do grafu.
- Istnieją pliki Requests/gp040a10-cp87-hop-preflight.json i Requests/a6-cp40-hand-pins.json. Ich treść to żądania execute_script; same nazwy bez rozszerzenia spełniają regułę. Odczytano je bez wykonania.
- W przypiętym aktywnym ati_neostack.py linia 15: NAME = ^[A-Za-z0-9][A-Za-z0-9_-]{0,47}$; linia 52 named(s) wywołuje require(...,"invalid owner/workspace"). W aktywnym neostack_native.py linie 125–136: main najpierw connect(), następnie run_dir(), potem przy call używa ati.named(a.request) przed relfile, odczytem JSON i tool_call. RPC ma osobne komunikaty błędów. Dokładny tekst pochodzi z walidacji lokalnego identyfikatora, nie z ACL Blueprintu ani ze sprawdzenia właściciela sesji UE. Zatem odmowa zgodna z regułą formatu; błąd ergonomii i kolejności walidacji klienta. Brak dowodu zmiany konfiguracji/uprawnień lub odmowy po stronie grafu.
- START.md dokumentuje --request <nazwa> (bez ścieżki i rozszerzenia); klient sam dopisuje .json. CP38 udokumentował identyczny błąd po przekazaniu pełnej ścieżki oraz sukces przy udokumentowanej nazwie. To historyczny dowód kontraktu, nie dowód co dokładnie przekazano w CP88/CP40. Pełna ścieżka, .json albo inny niedozwolony znak są hipotezami szczegółowymi; nie przedstawiać ich jako ustalonego argumentu A10.

Wspierany następny krok: przekazać A10 diagnozę, odzyskać literalne poprzednie argv/--request i sprawdzić je statycznie z kontraktem START.md. Nie powtarzać odmówionego żądania na podstawie tego raportu. Nowe wywołanie tylko po wyraźnej decyzji właściciela o wznowieniu i w jego przydzielonym slocie, standardowym klientem i zgodnie z kontraktem nazwy, bez modyfikacji zabezpieczeń, przy normalnym pozytywnym preflight. Jeżeli poprawny format nadal otrzymuje odmowę, stop i dokumentacja dokładnego etapu, nie obejście. Nie ma obecnie podstaw do zmiany ACL, konfiguracji, uprawnień ani portów. Hop wiring i rzeczywisty MP pozostają NOT_RUN.

## Rejestr problemów z dwóch lokalnych raportów i CP01

| Problem | Stan / klasyfikacja | Dowód i następny krok |
|---|---|---|
| invalid owner/workspace | Lokalny walidator; niejasny komunikat i walidacja po połączeniu; CP02 offline | CP38, CP40, CP88; literalne argv CP40/88 nieznane |
| PWG has non-loopback TCP | Zamierzona ochrona; pozostaje | CP39 PID31092; konkretne połączenie nieustalone. Nie zmieniać guardów; standardowy zatwierdzony profil START.md, stop przy odmowie |
| Zbiorczy Lua return >10000 wartości | Zamierzony budżet serializatora | CP38/A3, NativeRuns 191249-cb8a7d54 i 192154-5ceaa855; planowane mniejsze odczyty, nie zwiększać limitu |
| NATIVE_OK po błędzie serializacji/Pythona | CP01 wdrożony, 8/8 offline; live NOT_RUN | 066bc72367d2d13c88ab4a0fdb5b3f02734d2a86; aktualny SHA zgodny; nie wdrażać ponownie |
| read_graph pokazuje False, connect wymaga raw else | Niespójność prezentacji API; otwarta, bez dowodu defektu połączenia | NativeRuns 115315, 115406; rozróżniać raw name/display alias, potwierdzić istniejący schemat przed operacją; nie zmieniać vendor pluginu |
| find_nodes fuzzy i duplikaty getterów/spawnerów | Ograniczenie wyszukiwania, nie dowód awarii | 115558, 115654; dokładna identyfikacja, nie zakładać unikalności |
| help('get_node_property') i help('NodeProperty') nierozpoznane | Ergonomia sygnatur | 115233, 115503, 115528; help domeny SetNodeProperty, a:help() zgodnie z indeksem |
| list_properties('Parkour') target not found | Otwarta kwestia sygnatury/targetu, niepotwierdzony błąd vendor | 132019-f0a686d7/request.json i result.json; a:list_properties("Parkour") FAIL, a:get("Parkour Montage") zwraca dane; osobne znaczenie metod, sprawdzić autorytatywną sygnaturę przed nową zatwierdzoną próbą |
| Python multiline w mode=statement | Błąd użycia, nie awaria pluginu | 132157-f85fe80a; używać dokumentowanej sygnatury dla nowych dozwolonych operacji |
| Python protected Notifies | Prawidłowa odmowa UE | 132219-33877b71; nie obchodzić ochrony; publiczne API w dozwolonym zakresie; CP01 poprawił status |
| PID wrappera zamiast UnrealEditor.exe | Prawidłowa odmowa identyfikacji procesu | CP11, rzeczywisty PID26004 w historycznym raporcie; nie zmieniać PID guardu |
| Ukryty Alpha w grafie Bool | Zachowanie oryginalnego grafu, nie błąd NeoStack | 115233, 115654 |
| Ostrzeżenia zależności pluginu | Otwarte ostrzeżenia metadanych kompilacji, osobny problem | CP38; istniejący cp87-build-r02.log: 263 wystąpienia Warning: Plugin 'NeoStackAI' does not list plugin ... as a dependency (m.in. Water, MeshPartition, MeshPartitionWater, MeshModelingToolset, GeometryProcessing). To nie 263 unikalne awarie. Nie było nowego builda. Wymaga odrębnego mandatu do vendor/kompilacji, nie jest przyczyną invalid owner/workspace |

Nie utożsamiać pozostałych błędów IK/Hop z NeoStack. CP72/73 i CP49–68 bez wywołań nie są dowodem naprawy. Nie stwierdzono utraty zapisów ani crasha NeoStack w dostępnych raportach.

## CP02: mała poprawka klienta (izolowana, nie wdrożona)

Zmienia wyłącznie main(): wywołuje niezmienione ati.named przed lock/connect/run_dir i zwraca jednoznaczny komunikat invalid --request name z kontraktem. Nie normalizuje nazwy, nie obcina .json, nie przyjmuje ścieżek, nie zmienia regexu ani relfile, PID/guard/RPC, nie ponawia wywołań. CP01 tool_call pozostaje identyczny AST. Tylko lokalna walidacja nazw, nie legalizuje dostępu do grafu.

Preimage (aktywny CP01): 241831c8300af3db8af2160a56c77efd3f1cfbbc2ac7d4761398699dc765ed3f
Companion (niezmieniony): a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e
CP02 candidate: a938205d48ccd7095be19a20ac88688bf6de54eb00f3e1bd45b10ca4b5f43010
Lokalny pakiet: D:/0 Sirro/Reports/GP-040-NEOSTACK-CP02
Test: python -B "D:/0 Sirro/Reports/GP-040-NEOSTACK-CP02/verify_cp02.py", ReMCP 44800 exit0, 8/8 PASS (0.020 s). Weryfikuje prawdziwy przypięty walidator wyekstrahowany AST, syntetyczne nazwy (nie replay odrzuconych żądań), odtwarza starą kolejność z atrapą connect, nową odmowę przed połączeniem, identyczną akceptację poprawnych nazw, brak retry przy symulowanej odmowie TCP, list, inne funkcje i aktywne hashe. Nie importuje prawdziwego ATI, nie ma połączenia ani dostępu do edytora.

Wdrożenie tylko po odrębnej zgodzie: brak aktywnego klienta i konfliktu z GP-040, sprawdzić trzy hashe, zweryfikować kopię wyłącznie neostack_native.py (preimage CP01) i zastąpić tylko tym przypiętym kandydatem; ponowna kontrola hashów i 8/8 testów z zainstalowanych bajtów. Przy rozbieżności lub odmowie stop. Rollback do CP01, nie do wersji sprzed CP01. Live odbiór przez właściciela slotu osobno; dopóki brak, NOT_RUN. Nie modyfikować main, D:/PWG ani konfiguracji. Nie przejmować slotu.

STOP: FINAL_OFFLINE. Zdiagnozowano źródło komunikatu i udowodniono niezależny defekt klienta. Brakuje literalnego argv CP40/88 i zgody na nową operację na żywo; nie deklarować odblokowania Hop.
