# GP-000-E — TestResults
Status oznacza wynik pełnego kontraktu danego ID, nie samo istnienie fixture. PASS_SCOPED w opisie = PASS tylko wskazanej podpróby. NOT_RUN = nie wykonano, BLOCKED = bramka/zależność lub niekompletny dowód. Bez GP-010+.

| ID | Status | Dowód / ograniczenie |
|---|---|---|
| E-BUILD | PASS | UBT exit 0, 209 akcji, DLL/receipt SHA, Build-Baseline.md |
| E-INPUT | BLOCKED | Realne wejścia i klatki wykonane, wcześniejsze przejście menu wykonane przez użytkownika; samodzielna nawigacja niezweryfikowana |
| E-BASE | BLOCKED | Rzeczywiste przejście menu z pomocą użytkownika, Host gameplay i save Test; seed inny niż S1–3, brak restart/reload |
| E-PERF | BLOCKED | Rzeczywiste logowane czasy 6 chunków/3 ground samples; brak surowego ciągłego CSV, kontrolowanych powtórzeń |
| E-B00 | BLOCKED | CDO + spawn + Walking i side keys D/Space/Num7; brak actual IMC priorities/instance capsule/mover/native binding |
| E-B01 | BLOCKED | D 2.009 s, screen ruchu, zmiana floor component, brak pomiaru vX/3 prób A/D, pełnej wyłączności |
| E-B02 | BLOCKED | Space 0.103 s, screen airborne/land i floor=1; brak powtórzeń/air time i X/Z pomiaru |
| E-B03 | NOT_RUN | coyote/edge |
| E-B04 | NOT_RUN | W/S/Sx2 lane |
| E-B05 | NOT_RUN | vault |
| E-B06 | NOT_RUN | mantle |
| E-B07 | NOT_RUN | hang |
| E-B08 | NOT_RUN | hang move |
| E-B09 | NOT_RUN | hop |
| E-B10 | NOT_RUN | drop/back-hop |
| E-B11 | NOT_RUN | vertical run |
| E-B12 | NOT_RUN | beam/narrow, fixture potwierdzony |
| E-B13 | NOT_RUN | pendulum/support fixture potwierdzony |
| E-B14 | NOT_RUN | melee/dodge |
| E-B15 | NOT_RUN | ranged |
| E-B16 | NOT_RUN | cover |
| E-B17 | NOT_RUN | loot/inventory |
| E-B18 | NOT_RUN | pullpush |
| E-B19 | NOT_RUN | NPC |
| E-B20 | NOT_RUN | native/AST A/B |
| E-C00 | PASS | scoped target map inspection, 5 map, commandlet exit 0 |
| E-C01 | BLOCKED | Test seed 1650571932, 6 regions, 4160m; S1 kopia/S2=847/S3=123 nie przeprowadzono |
| E-C02 | NOT_RUN | surface-underground-surface |
| E-C03 | NOT_RUN | 3 lane |
| E-C04 | NOT_RUN | visibility/culling |
| E-C05 | NOT_RUN | room/shaft traversal |
| E-C06 | NOT_RUN | supports/push |
| E-C07 | BLOCKED | 5 initial chunks i -3 runtime; seam/return nie testowano |
| E-C08 | NOT_RUN | unload/reload + drugi gracz |
| E-C09 | BLOCKED | rzeczywisty surface screen, profil nie zidentyfikowany; brak A/B, underground |
| E-C10 | NOT_RUN | POITorch CDO missing mesh potwierdzony w logu, efekt ognia nie testowany |
| E-C11 | BLOCKED | actual timings, brak 3 porównywalnych prób |
| E-D00a | PASS | 2 real API probes po nowym buildzie |
| E-D00b | PASS | dwie rzeczywiste menu -game, PID/argv/root/log, Ludus off; brak network roles |
| E-D00c | BLOCKED | fizyczna izolacja pierwszych zapisów Host potwierdzona, trigger UI wykonany przez użytkownika; brak wymaganego świata i osobnego profilu Client |
| E-D01 | BLOCKED | build/roots/GM znane, rzeczywiste NetMode/NetDriver/roles/connection niepotwierdzone |
| E-D02 | BLOCKED | brak prób listen/join po stop; przejście menu było pomocą użytkownika (potwierdzoną po runie) |
| E-D02a | BLOCKED | CDO znane, brak drugiej possession i PlayerState |
| E-D03 | NOT_RUN | multiplayer ruch |
| E-D04 / E-D04a | NOT_RUN | traversal replication |
| E-D05 / E-D05a | NOT_RUN | support/push/interaction |
| E-D06 / E-D06a | NOT_RUN | item/inventory/dup |
| E-D07 / E-D07a | NOT_RUN | combat/HP |
| E-D08 | NOT_RUN | wspólne stream/route |
| E-D09 / E-D09a | NOT_RUN | rozdzielone stream i Pawn0 |
| E-D10 | NOT_RUN | reconnect |
| E-D11 / E-D11a | NOT_RUN | logical persistence/CharacterId/Visits/restart |
| E-D12 | NOT_RUN | MP fixture |
| E-D13 | NOT_RUN | network conditions |
| E-D14 | NOT_RUN | dedicated |
| E-D15 / E-D15a | FAIL | procesy zakończone i wszystkie save/writer SHA zgodne; po zakończeniu jeden protected path rename, hash/size/mtime zgodne z A. Nie przywracano. Brak pełnego dowodu sync Drive. |

## C00 dowód map
Commandlet UnrealEditor-Cmd PID 19036, wrapper 25540, actual FPaths/argv, transient world, 1033 moduły, Ludus off, -nullrhi wyłącznie do odczytu. Exit 0, 31 checks, production 3 saves + 2341 writers + 9903 metadata identyczne. Package loads only 5 maps; registry discovery nie oznacza ładowania 97 map. ObjectIterator counts obejmują CDO/REINST, dlatego nie traktować wszystkich jako gameplay actor count.
- /Game/Levels/L_MainMenu: 2 obiekty (Brush, WorldSettings), default_game_mode=null, brak local LevelScriptBlueprint/actor, generatora. Rzeczywisty GameModeBase w -game. Safe explicit menu. Default project map nie menu.
- /Game/Levels/L_SirrohGameplay: 7 objects, AmbientSound/Brush/WorldSettings/LevelScript (w tym REINST/CDO), brak placed generator. BP_PWGGameMode, start_automatically=true, poi_test_mode=false, PawnClass=BP_SirrohCharacter_C, DefaultPawnClass=null, native PWGPlayerController, GameStateBase/PlayerState, PWGv2Generator. Level BP BeginPlay MotionMatch warm-up via GetPlayerCharacter/GetAnimInstance/DelayUntilNextTick; brak wykrytego save node. Nie dowodzi bezpieczeństwa każdej zależności.
- /Game/POIKit/L_AST_Showcase_PWG: 317 objects, BP_POITest_PWG, start_automatically=true, poi_test_mode=true; placed 95 ParkourActor_C, 1 BeamActor_C, 1 NarrowPassageActor_C, 4 BP_PullpushObject_C, 4 BP_Firearm_C, 5 BP_Ammunition_C, 1 NPC ragdoll i inne. Level BP MotionMatch.
- L_POI_Test_Shaft: 138 objects, BP_POITest_PWG; 81 ParkourActor_C, 38 POIKitBlock, 6 POIShaft, 2 BeamActor_C.
- L_POI_Test_Pendulum: 38 objects, POIWorkshopGameMode, 12 ParkourActor_C, 12 BP_PullpushObject_C, 4 BP_AST_FireSource_Igniter_C, 1 BP_Pendulum_Test_C, barrel/bench/crate.
- Maps/run-private.json 6fc8cfe10565781b79af1d6f2ed6dbfdecc4f1ce34e7855ce7371da63bd66ddc; Maps/maps-private.json 49927b6a2a9ab03ae3f773bc95532b3e354162f4c130f6bbf70f4a9d868d6206. Transformy i dostępne CDO prywatnie; nie wszystkie WorldTable/RegionsTable/variant property names udało się odczytać z reflection. Nie wolno przypisać pełnej coverage C.

## D00a/c i defekty
HostAttempt1 PID 3500: save 2207 B, load assertion oczekiwała 321 mimo zapisu 322 (błąd harnessu), UE -1; dowody i plik zachowane pod HostAttempt1. Poprawiono wyłącznie test i uruchomiono ponownie.
Host PID 4608: 2207 B SHA cf8e259003a23e2324ded5af0fb86ec38b2a06a815ccee0865986ea69c386d96; Client PID 10424: 2207 B SHA 3fc50874e2f17279d2cc48727fbc200e57670ef3d6f11555210d04e421f2ea7c. Oba FPaths resolved, PID/CIM argv, transient world, Ludus off, native USirrohCharacterSaveGame, ProfileVersion=322 i testowy tekst, real save/load/payload/delete unique slot, exit 0, wzajemne namespace bez zmian. Host/run-private.json 524c25fd1aee95473667494571dc31047ed21512d910508ba1d979ebb65de37a; Client/run-private.json 789e009e2e1bdb2235a424d1b1044f32a6a6cc408eaac8e3a9c2309ab50b57e2.
Pierwsze faktyczne pliki gry były wyłącznie w isolated/Host/Saved/SaveGames, Client pusty do końca. Profile 2548 B SHA 7fd7e55500f06113497fb27642f7fb22dda8c537ccc47e761d4a1792c1379849, first world 2539314 B SHA c6402cbca4f4e829938cd2df9abbafd4b3e79574e09e42f2b371624f6756cab1, final world 2539812 B SHA 5049ca9e243b74629e4a7def1818ffa807bf00d2bc285684a83cd783e769b9ea. Nie publikować payloadu. Nie dowodzi poprawności triggera ani persistence logicznej.
Runtime log: CDO Constructor POITorch missing m_deco_cave_torch w obu -game; nie potwierdzono wpływu w faktycznym Light room. Creator preview appearance application failed w obu; obraz kreatora czarny, użytkownik niezależnie potwierdził brak widocznej postaci w kreatorze; postać w gameplay widoczna. Host LogPWGv2 Error Could not save world 'Test' 14:34:44.923, wcześniejsze/późniejsze pliki zmieniały SHA. Przyczyna nieustalona, możliwy efekt monitorującego odczytu podczas zapisu (hipoteza, nie dowód); nie naprawiano. Chooser StateManagerVariables: brak trafienia tego dokładnego tokena w E runtime extract, nie dowód braku problemu w traversal.

## E2 — wynik aktualny (E1 pozostaje historyczny)
PASS tylko dla podanego zakresu; BLOCKED gdy niepełny kontrakt, FAIL dla rzeczywistej nieprawidłowości. 
| ID | E2 status | Dowód / ograniczenie |
|---|---|---|
| E-BUILD | PASS | reuse, SHA 4 artefaktów przed/po, 511/511 preflight |
| E-INPUT | PASS | autonomiczne menu/profile/world create/reload oraz Client creator, real D/A/W/S/Space/E/I, PID+screens, brak pomocy |
| E-BASE | FAIL | UI, seed847 generation i restart/reload PASS; powtarzalne Could not save world, pozycja cave nie odtworzona |
| E-PERF | PASS | scoped core SP: 5738 gameplay frames, 6960 mixed, 2x idle/2x move, cave, CPU/GPU/RAM/VRAM, settings; brak MP/3x60s |
| E-B00 | BLOCKED | actual Pawn/PC/R30 HH86, ground, real bindings; niepełne IMC/mover |
| E-B01 | BLOCKED | scoped A/D dwukrotnie 10s, kamera ~36.5m i return; brak 3 prób/vX pawn |
| E-B02 | BLOCKED | scoped 2 skoki i lądowania real input/klatki; brak pełnego air-time/pomiaru |
| E-B03 | NOT_RUN | coyote/edge |
| E-B04 | BLOCKED | scoped 3 lane Y -200/0/+200/0/-200 PASS; brak Sx2 i blocked lane |
| E-B05 | BLOCKED | próba A/Space przy bench/POI, brak dowodu zakończonego vault |
| E-B06 | BLOCKED | próba traversal, brak dowodu mantle |
| E-B07 | NOT_RUN | hang |
| E-B08 | NOT_RUN | hang move |
| E-B09 | NOT_RUN | hop |
| E-B10 | NOT_RUN | drop/back-hop |
| E-B11 | NOT_RUN | vertical run |
| E-B12 | NOT_RUN | beam/narrow |
| E-B13 | BLOCKED | Pendulum rzeczywiście załadowany, bench sweep/Flying; brak potwierdzonego ruchomego podparcia |
| E-B14 | NOT_RUN | melee/dodge |
| E-B15 | NOT_RUN | ranged |
| E-B16 | NOT_RUN | cover |
| E-B17 | BLOCKED | I inventory, E w cave; brak dowodu item transfer |
| E-B18 | PASS | scoped E/A bench rzeczywiste przesunięcie X 42.006cm; nie pełne pull/ownership |
| E-B19 | NOT_RUN | NPC |
| E-B20 | NOT_RUN | native/AST A/B |
| E-C00 | PASS | reuse E1 |
| E-C01 | BLOCKED | Test 1650571932 + nowy 847 6 regions/4416m PASS scoped; brak 176674148 i 123 |
| E-C02 | BLOCKED | real surface i cave movement; teleport tylko setup, brak pełnej trasy naturalnej |
| E-C03 | PASS | scoped rzeczywiste trzy lane w obie strony |
| E-C04 | BLOCKED | widoczny render surface/cave, niepełna visibility/culling |
| E-C05 | BLOCKED | rzeczywisty POI chain movement, brak kompletnego shaft traversal |
| E-C06 | BLOCKED | real bench push PASS scoped; niepełny support |
| E-C07 | BLOCKED | CSV actor count 257->210 i X trasa/return, raw chunk logs; niepełny seam/unload |
| E-C08 | BLOCKED | client crash po join, brak testu 2-player stream |
| E-C09 | BLOCKED | surface/cave lit frames; viewmode unlit/lit diagnostic, brak pełnego profilu A/B |
| E-C10 | BLOCKED | fire source inicjalizacja i real flames w Pendulum, nie zweryfikowano POITorch Light room |
| E-C11 | BLOCKED | ciągłe 2x idle/2x move/cave, brak 3 matched runs i pełnych cook series |
| E-D00a | PASS | reuse identycznych UserDir/build, E1 probes |
| E-D00b | PASS | actual SP1/SP2/MPHost/MPClient root/PID/log/module; SP1 fresh log niezależnie potwierdzony |
| E-D00c | PASS | scoped fizyczna izolacja Host world847 i osobnego Client profile AuditClient, SHA po zamknięciu |
| E-D01 | BLOCKED | real IpNetDriver listen, loopback socket, connection YES/NO, PC_1; niepełne Pawn/PlayerState |
| E-D02 | FAIL | Host Join succeeded + client travel complete, po ~3s klient fatal exit3 |
| E-D02a | BLOCKED | Host PC_1 connection, possession/PlayerState nieudowodnione przed crash |
| E-D03 | BLOCKED | multiplayer input niemożliwy po crash |
| E-D04 / E-D04a | BLOCKED | traversal replication zależne od D02 |
| E-D05 / E-D05a | BLOCKED | support/push/interaction MP zależne od D02 |
| E-D06 / E-D06a | BLOCKED | item/inventory/dup MP zależne od D02 |
| E-D07 / E-D07a | BLOCKED | combat/HP MP zależne od D02 |
| E-D08 | BLOCKED | wspólne stream/route zależne od D02 |
| E-D09 / E-D09a | BLOCKED | rozdzielone stream i Pawn0 zależne od D02 |
| E-D10 | BLOCKED | reconnect bez nowej hipotezy po fatal nie wykonano |
| E-D11 / E-D11a | BLOCKED | logical persistence/CharacterId/Visits MP nieudowodnione |
| E-D12 | NOT_RUN | MP fixture |
| E-D13 | NOT_RUN | network conditions |
| E-D14 | NOT_RUN | dedicated |
| E-D15 / E-D15a | PASS | E2 scoped zaakceptowana ścieżka, 3/2341/9903 zgodne przed/po, cztery build SHA, no remaining UE, E1 FAIL nieanulowany |

### Defekty E2
SP1 log 11 Could not save world (Test 2, 847 9); SP2 log 5 Could not save world 847, w tym 2 przy powrocie menu. W SP2 monitor nie otwierał live isolated saves, wyłącznie metadata i pełne SHA po zamknięciu; wyklucza konflikt uchwytu monitorującego jako konieczny warunek reprodukcji. Przyczyna nieustalona, zapis istnieje i jest odczytywalny, brak odtworzenia pozycji po cave. Nie wszystkie zapisy nieudane (rozmiar/hash zmienia się). MP fatal dokładny stack: Client EXCEPTION_ACCESS_VIOLATION reading 0x0000000000000000, APWGPlayerController::UpdateASTInteractionPrompt() PWGPlayerController.cpp:1062 -> PlayerTick():113, exit3. Host accepted/Join succeeded; PC_1 przy close; null PromptPawn prawdopodobny, nie dowód pełnego chain possession. Brak identycznego retry po jednoznacznym crash. Creator nadal czarny preview, UI InputMode:UIOnly Non-Focusable SBorder w world picker; save klienta działa. POITorch E1 pozostaje, ogień innego fixture działa. Nie naprawiano.
