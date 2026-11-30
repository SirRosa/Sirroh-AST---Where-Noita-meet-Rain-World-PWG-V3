# Bugs&Solutions.md — PWG v3

Żywy rejestr wiedzy technicznej, nie dziennik wszystkich poleceń. Celem jest niedopuszczenie do powtarzania rozpoznanych błędów i kosztownych ślepych uliczek.

## Statusy i zasady

- OPEN — odtworzony problem, bez potwierdzonego rozwiązania.
- INVESTIGATING — trwa diagnoza; przyczyny mogą być hipotezami.
- FIXED — wdrożone rozwiązanie potwierdzone odpowiednim testem, z dowodem.
- REGRESSION — powrót wcześniej naprawionego problemu; zachowaj poprzedni wpis.
- REFERENCE — historyczna wiedza spoza bieżącego PWG v3, do sprawdzenia przed użyciem.

Nie uznawaj udanej kompilacji za dowód poprawnego wyglądu lub gameplayu. Zapisuj również nieudane próby i powód ich odrzucenia. Aktualizuj istniejący wpis zamiast tworzyć duplikat. Przy powrocie błędu dopisz nową obserwację i wersję.

## Aktualne błędy PWG v3

Brak zarejestrowanych i zweryfikowanych błędów PWG v3 na moment utworzenia pliku (2026-11-28). Nie oznacza to braku błędów w grze. GP-000-A zweryfikował statyczny baseline lokalnego projektu; runtime nadal niezweryfikowany.

## Wiedza referencyjna z PWG v2 i narzędzi

Źródło: AGENTS.md z World & Sword, commit ccc413db2d58846c513d8045dbc4329bf3a320c4. Szczegóły historyczne zachowano w AGENTS.md w tym repozytorium. Poniższe wpisy nie są potwierdzeniem działania PWG v3.

| ID | Status | Problem i wniosek | Dowód historyczny / test zapobiegawczy |
|---|---|---|---|
| REF-001 | REFERENCE | Unreal może zakończyć proces z kodem 0 mimo nieudanego testu automatycznego. Sprawdzać faktyczne Result, liczbę testów i logi. | AGENTS.md, sekcje 5–6; kontrola Test Completed / Result |
| REF-002 | REFERENCE | Niespójne ścieżki UE powodowały mieszanie nagłówków. Sprawdzić EngineAssociation, UBT, ścieżki kompilatora i cache; nie usuwać całego projektu. | AGENTS.md, sekcja 5; kontrola logów buildu |
| REF-003 | REFERENCE | Render culling nie może wyłączać kolizji ani symulacji; ukrywanie całego komponentu może ukryć potrzebną geometrię. | World & Sword: 5d63687, 70e8598, d6276b2; test powierzchnia–podziemia–powierzchnia |
| REF-004 | REFERENCE | Zastępowanie właściwych obiektów parkour zwykłymi blokami prowadziło do softlocków. Chronić kontrakty traversal i interakcji. | World & Sword: fe1ee26; test przechodzenia pomieszczeń |
| REF-005 | REFERENCE | Test headless z -nullrhi nie potwierdza wyglądu. Wymagać rzeczywistych renderów i osobnej oceny wizualnej. | AGENTS.md, sekcje 5 i 8; render A/B z tym samym seedem i kamerą |

## Ryzyka wykryte w audycie statycznym (nie potwierdzone błędy PWG v3)

| ID | Status | Obserwacja / ryzyko | Następna weryfikacja |
|---|---|---|---|
| RISK-001 | REFERENCE | POIKitBlock tworzy 2–3 aktywne AST ParkourActor na blok AST, każdy z POIGripQuery; ParkourActor ma Construction Script z tworzeniem spline mesh. Nie skalować tego do naturalnego terenu per krawędź. | Lokalny POIKitBlock.cpp i eksport ParkourActor.json; porównanie liczby obiektów, czasu generacji i pamięci z data-driven traversal. |
| RISK-002 | REFERENCE | BPC_ParkourSystem używa trafień, LedgeActor, Get Spline i wielu ścieżek akcji; zmiana tylko Find Parkour Location może złamać pozostałe akcje. | Eksport Parkour-v22-graph.json; audyt wszystkich konsumentów, runtime i multiplayer. |
| RISK-003 | REFERENCE | Historyczne POI ruchome korzystają ze światowych warp targets i zatrzymywania fizyki; odłączona bryła wymaga osobnego kontraktu. | Source/Docs/POI_V21_TRAVERSAL.md; test uchwytu podczas ruchu i destrukcji. |

Szczegóły audytu i propozycja architektury: TheGreatPlan.md, sekcja 10. Nie są to zmierzone regresje wydajności ani naprawione błędy.

## Zweryfikowana wiedza GP-000-A

- REF-006 — baseline lokalny różni się od World & Sword main ccc413db2d58846c513d8045dbc4329bf3a320c4: raport porównania 184 identyczne, 14 zmienionych, 19 nowych źródeł i 8 config. Nie nadpisywać lokalnego kodu historycznym repo. Przypięty snapshot ca14293490b0e331a1e52a6b321c9ac983123d85 (238/238 blobów zgodnych, 7/7 próbek lokalnych). Raport A 2cbc01bb3613ae33690682a2b6f8f28398a0b3f9.
- REF-007 — historyczny receipt/BuildId 55116800 oraz UBT success nie dowodzą zgodności aktualnych DLL z bieżącym kodem. E musi wykonać nowy build i real input. BP/WorldSettings i zapisy wymagają odrębnej weryfikacji; nie uznawać nazw assetów za aktywne przypisania.

## Obserwacje statyczne GP-000-B/C/D
- RISK-003 — uzupełnienie: POIMovingTraversalComponent.cpp:62,89 używa component-relative warp anchor i local contact Mover; historyczne world-only warp/zamrażanie nie jest aktualnym faktem. Rotacja, detach, dynamiczne podpory, multiplayer i destrukcja wymagają testów.
- RISK-004 — P0 izolacja: SirrohUISubsystem.cpp:178 stały slot SirrohCharacter; osobny PWGWorld nie chroni postaci, POI layout może mieć własny stały slot. -UserDir kandydat, backend/propagacja/writery nieudowodnione. Bez dowodu przed pierwszym zapisem/BeginPlay nie uruchamiać E.
- RISK-005 — P0 multiplayer: PWGv2Generator.cpp:356 Pawn0, SirrohASTInventoryComponent.cpp:146–148 Session CharacterId. Ryzyko wspólnego visit/inventory i braku per-client AOI, nie odtworzony błąd. E po izolacji, bez naprawy GP-000.
- REF-008 — historyczny BP export nie jest dowodem aktualnej wersji; B porównał 18 par asset/archiwum, 16 różnych; potwierdzić hash pakietu. Wspólny eksport X. Źródła: snapshot ca14293490b0e331a1e52a6b321c9ac983123d85, raporty B/C/D w Tasks.

- REF-009 — offline preflight X (68adaee8787cac0b130ab99e87660d1b589d67b8): LudusAI ma binarne moduły Editor/PostConfigInit, Python commandlet uruchamia startup scripts, init_unreal.py instaluje menu; funkcje save/load w importowanych modułach nie dowodzą automatycznego zapisu. Nie zakładać, że unattended/nullrhi/UserDir same zapewniają izolację. Weryfikować opcje startu w lokalnym kodzie UE i realne efekty, nie blokować tylko z powodu zamkniętych źródeł. X2, bez zmian projektu.

- REF-010 — X2 (1967098816e704fcd804ce42b25c30d6284ed3ca): kontrolowany commandlet UE 5.8.1 z procesowym -DisablePlugins=LudusAI i osobnym -UserDir rzeczywiście wyeksportował 487 assetów; 0 modułów Ludus, AST/Mover zachowane. Commandlet exit 1 mimo zakończenia eksportu — sprawdzać log i walidację, nie uznawać za build/runtime PASS. IMC DefaultKeyMappings.Mappings zastępuje deprecated Mappings (UE 5.7+). SaveGameSystem nadal unknown. Obserwacje logu POITorch missing mesh i Chooser StateManagerVariables not Found wymagają celowanego sprawdzenia, nie przesądzają błędu gameplayu.

- REF-011 — D2 (7499c561b9ba60edfc07d6f2e61b1714e5fc31ec): real SaveGame API na unikalnym slocie z -UserDir: save/exists/physical path/hash/load payload/delete PASS_SCOPED, 2208 B, 3 produkcyjne saves bez zmian wg dowodów. Nie dowodzi izolacji procesów -game ani per-player persistence. Powtórzyć gate E-D00 po buildzie. Forward slash i cudzysłów w -Script; pierwsza próba backslash zakończyła się błędem parsera.
- REF-012 — B2 (06f3e1362acc8c3c0b401c05a0470c4331574e2c): 47 X2 FKey rekordów ma nieczytelny opaque repr, nie uznawać za ustalone fizyczne klawisze. Odczytać nazwy w E-B00; konfiguracja priority 0/0 nie jest dowodem runtime. C2 (a881030f74f207da82b9a50d80fb55199dbb17de): rzeczywiste DT lane spacing 200 cm vs inne wartości configured w kodzie; sprawdzić effective instancję, nie przyjmować fallbacku jako pomiaru.

- REF-013 — E1 (49d354f0201743f2df7226f92912e1b70980d44f): rzeczywisty build AST_V1_18Editor Win64 Development początkowo C2953/C2976/C2011/C1189 z dwiema ścieżkami UE; zachowanie nieaktualnego PCH pod .pch.gp000e-stale i regeneracja UBT przywróciły build PASS (209 akcji, 352.17s). Nie kasować szeroko cache ani zmieniać silnika. Cztery build artefakty niezależnie zgodne. Normalne okna -game z -log to dwa okna na proces, nie cztery instancje.
- BUG-E1-01 — kreator postaci: czarny podgląd, LogSirrohUI preview appearance application failed, niezależnie potwierdzony przez użytkownika; w gameplay postać widoczna. Przyczyna nieustalona; bez fixu w GP-000.
- BUG-E1-02 — LogPWGv2 Could not save world 'Test' 14:34:44.923 UTC, wcześniejszy i późniejszy zapis istnieją. Hipoteza konfliktu monitorującego odczytu niepotwierdzona. E2 zweryfikuje przy bezpiecznym odczycie/ponowieniu, bez naprawy gry.
- OBS-E1-03 — log CDO POITorch missing m_deco_cave_torch w obu -game; efekt gameplay niezweryfikowany. Chaos Input trimesh contains 8 bad triangles; wpływ nieznany.
- OBS-E1-04 — po zakończeniu E1 pojedynczy path delta tekstury Meadow_Blocks (mojibake -> U+2014), niezmienione 202195 B i SHA 9a324ebfbb8d6c8d702375509b4e424f972852fbdddef048602603d6e6241e47, przyczyna nieustalona. D15 E1 FAIL ścieżki; bez restore. Zatwierdzono wyłącznie tę różnicę jako wejście E2, nie zmieniać A; sprawdzić ładowanie/referencje.

- BUG-GP000-01 — OPEN / P0 / E2 aba5145dfd4c9a195ab1e29e93245ae5e0a95932: real loopback listen i Join succeeded 15:35:40.888 UTC, client fatal 15:35:43.908, EXCEPTION_ACCESS_VIOLATION null read, APWGPlayerController::UpdateASTInteractionPrompt (PWGPlayerController.cpp:1062) -> PlayerTick:113. G zweryfikował oba logi i snapshot :1059–1063: PromptPawn guard ograniczony do innego warunku, następnie dereference bez guard. Hipoteza null Pawn/lifecycle, niezweryfikowana poprawka. Przed GP-010 bramką stabilnego host/client rozwiązać w izolowanym kontekście, potwierdzić possession/PlayerState i real input, regresja v2 przy ewentualnej uzgodnionej zmianie shared code. Nie powtarzać identycznego retry bez nowej hipotezy.
- BUG-E1-02 — aktualizacja E2 OPEN/P0: 11 SP1 +5 SP2 Could not save world (zweryfikowane logi); SP2 monitor bez live isolated save handles, więc taki konflikt nie jest konieczny do reprodukcji. Reload 847 działa, pozycja cave nie odtworzona. Przyczyna nieustalona; nie wszystkie zapisy nieudane. Fizyczne rooty Host/Client odseparowane, nie mylić z logiczną persistence. GP-010 własny test save/reload, GP-090 właściwe kontrakty, produkcyjny fix v2 tylko osobna zgoda.
- REF-014 — E2: samodzielny input przez PID/HWND/foreground, aktualne screeny, 5738 gameplay CSV frames, 6960 mixed; G 111/111 SHA i surowe percentyle sprawdzone. Mixed menu/load osobno, nie średnia FPS gry. Wykryto reconnect ReMCP i powtórzono preflight; nie zakładać kontynuacji procesów po utracie łącza. E2 D15 PASS scoped, E1 FAIL nieanulowany.

## GP-010 — A / wiedza i ryzyka
- RISK-GP010-01 — OPEN P0 / A 73494aed2d6907bce3146b9371f86eb690bc512a: istniejący USirrohUISubsystem::HandlePostLoadMap (395–452) na nieprodukcyjnej mapie wywołuje ScheduleSavedCharacterApply, potem timer -> GetFirstPlayerController()->GetPawn() -> USirrohCharacterIdentityComponent::ApplySaved (51–56), fixed slot SirrohCharacter. Potwierdzone lokalnym kodem przez Dyrygenta, nie runtime odczyt produkcji. Native GI override nie usuwa subsystemu wg A; -SirrohSkipMainMenu nie omija else. A nie posiada Pawn. Zakres shared UI zatwierdzony DEC-015; C wdrożył exact map guard, zweryfikowano minimalny diff i targeted v2 exit0 (PASS_SCOPED), brak pełnej D/F writer coverage i T09; nie uruchamiać właściwego Pawn przed skuteczną izolacją. Guard dokładnego Sandbox world/opt-in i opóźnionego callbacku lub równoważny adapter; backup i rzeczywista regresja v2. Nie zmieniać statusu na FIXED bez dowodu.
- REF-GP010-01 — A diagnostic standalone D3D12 rzeczywiście działa, UBT 28.37s, 19/19 indeksowanych dowodów oraz 3/3 aktualne produkcyjne saves niezależnie match. PWGv3_DIAGNOSTIC_READY input_ready=0 nie oznacza gotowości do inputu; root A-specific, nie używać bez dostosowania dla kolejnych ról. Brak pełnego I/O trace nie blokuje prac przy skutecznym scoped preflight.
- BUG-GP010-01 — OPEN / narzędziowy: próba automatycznego PIE przez Python LevelEditorPlaySettings niedostępna przed BeginPlay; editor map load PASS, standalone PASS_SCOPED, exit 0 nie jest dowodem PIE. Użyć alternatywnej kontrolowanej metody w C/E po zapewnieniu izolacji; nie powtarzać identycznej próby. Negative activation i pełny rollback/v2 runtime nadal NOT_RUN.

## Szablon nowego wpisu

### BUG-NNN — krótki tytuł

- Status / data / powiązany etap PLAN-NNN:
- Wersja, commit, seed, mapa i warunki odtworzenia (jeżeli dotyczą):
- Objaw i kroki reprodukcji:
- Oczekiwany rezultat:
- Dowody: log, zrzut, test, pomiar, ścieżka kodu:
- Hipotezy i sposób ich sprawdzenia:
- Potwierdzona przyczyna (lub nieustalona):
- Próby nieudane i powód odrzucenia:
- Rozwiązanie i dlaczego działa:
- Commit poprawki / checkpoint / backup:
- Test regresji, rzeczywisty wynik i pozostałe ograniczenia:
- Odbiór użytkownika (jeżeli wymagany):

## GP-010 — B1
- REF-GP010-02 — B1 bcc90e01bb095fde262c97c270e840cff12578b9 VERIFIED OFFLINE; Actions 46212754102 Windows 32/32, Linux 31/31 applicable + 1 ABI skip, manifest 6/6 oba. Pierwotny CI FAIL przed jobs, przyczyna nieustalona; końcowe CI SUCCESS. Nie promować do live PASS. B2 Contract.md / B2-Integration.md: OS SendInput/focus race, owned Job/capture/DPI i rzeczywiste rooty wymagają live testów, nie nowej offline rewizji bez konkretnego dowodu. Polling protection nie jest kernel I/O; zmierzyć narzut.
- RISK-GP010-02 — OPEN / rzeczywista niezgodność gate A (A-specific root) z B roles/attempt; native GI w argv B nieustalony. C właściciel dopasowania gate i native identity/state; B właściciel ewentualnych zmian harnessu; przed B2/E wymagany faktyczny early isolation proof (nie samo approval JSON), AST Pawn i native bridge. Nie obchodzić gate ani nie uruchamiać produkcyjnych writerów. DEC-015 zatwierdza tylko minimalną izolację shared UI; inne shared zmiany wymagają zgody.

## GP-010 — C
- REF-GP010-03 — C e522ecdef61033d462657c9d7b8b6e31e96e7255: rzeczywisty AST/Mover/IMC i MP, 115 par, Y=0, klient real D/A, Falling/Walking; reconnect i exit0 bez starego crasha. Wynik scoped dla 977b180; latest 92701ef compiled, MP NOT_RUN. BUG-GP000-01 pozostaje historyczny OPEN v2, nie naprawiono v2. RISK-GP010-01 exact UI guard verified scoped, D/F/E writer readiness i T09 nadal otwarte. RISK-GP010-02 root/GI C zintegrowany scoped; B2 bez approval. Nie mylić c-input-ready z pełnym input-ready.
- BUG-GP010-02 — OPEN / cztery negative gate deny poprawnie, ale InitGame error w pierwszym travel prowadzi do fatal exit3. C2 ma zapewnić kontrolowaną odmowę bez aktywacji i bez osłabienia bramki; nie naprawiać silnika. Testować pozytyw i negatywy na tym samym buildzie.
- BUG-GP010-03 — OPEN / Windows foreground activation denied w SP/host. C2 bezpieczny focus tylko własnych okien (jeżeli potrzebne działanie użytkownika, jawna prośba), brak inputu do obcych okien; nie zaliczać testu na podstawie samego SendInput. Stary bridge brak atomowego state w dedicated Space sample, poprawka 92701ef compiled, ponownie sprawdzić w MP.
- REF-GP010-04 — final-artifacts-private.json UI git_blob nieprawidłowy 0dc8a52e019fa343b2d7acbf397e4edacbf6cfa4; niezależnie obliczony lokalny blob fc365214b0a5498607014c12068c0a3553d724b3 zgodny z GitHub i SHA256. C2 skoryguje nowy manifest, nie nadpisywać starego indeksu. 145/145 dowody i 10/10 artifacts SHA match.

## GP-010 — D1
- REF-GP010-05 — D1 07b6b4fa69fbee8bca71361696075c38eaa8e0b2 VERIFIED_SCOPED/OFFLINE PASS; final Actions 46219023046 Windows/Linux po 71 PASS assertions, CTest 1/1, 7/7 manifest, real C++17 core i scratch IO. Native UE wrapper WIP niekompilowany; D2 integracja, real auth/provisioning/restore transport, writer coverage i runtime pozostają NOT_RUN. FNV checksum tylko accidental corruption; nie auth. Testowy import fresh root w jednym procesie offline nie dowodzi restartu UE. Nie powtarzać CI bez zmiany kodu; nie oznaczać BUG-E1-02 jako FIXED.
- RISK-GP010-03 — D2 wymagany trusted test principal broker i zweryfikowany jednorazowy transfer exact bytes do fresh root; brak roli/join index jako identity, brak secrets w URL/logach i brak legacy fallback. D2 i F1 uzgadniają rzeczywisty fixture apply/save/load seam; nie blokować pracy na gotowym finalnym panelu F2 i nie raportować queued load jako PASS. Full B2 readiness wciąż wymaga D writer evidence + F real fixture.

## GP-010 — C2 / F1
- REF-GP010-06 — C2 a2e0d719c41934dd7aea0143db404ac12374559c, build e9258ad, 190/190 evidence, 10/10 local artifacts, 3/3 production saves independently match; real SP+MP scoped (both input, jump, wall, no Y bypass, F9 diagnostic respawn, >=60s MP, reconnect exit0). BUG-GP010-02 graceful denial PASS_SCOPED 7/7 final (initial timeout retained, request42 actual0; explicit no activation), BUG-GP010-03 physical input scope resolved but automatic foreground PARTIAL; B2 safe focus fallback. REF-GP010-04 UI metadata corrected in new C2 manifest. No full v2/PIE, natural death, D/F or B2 claims.
- BUG-GP010-04 — OPEN / Windows bridge contention: 40 PermissionError reads, 83 failed atomic publishes, 93 gaps, zero parse errors observed. C2 share-delete audit 722 attempts no errors, ordinary observer still active. B2 owner implements share-delete read + bounded retry/freshness/identity, actual integrated live validation. No need C3 unless actual regression. D2 may use C2 reader in its own test tools.
- REF-GP010-07 — F1 fb5f56c50ef451c1d8c68ec6cdab6061646751a5 VERIFIED_SCOPED OFFLINE: Actions 46220918088 exact e2717703, 1484 assertions/OS and 13/13 manifest, final only docs. UE native WIP; D2 permitted targeted service seam/actual lifecycle, F2 HUD and real reset/MP/diagnostics; no fake PASS, no dependency cycle on final HUD. Check actual geometry/clearance and runtime load/reset lifecycle, labels not actual biomes. F1 offline transaction mocks are not engine results.

## GP-010 — D2
- REF-GP010-08 — D2 a6dfba0bc219c1272f8c68d5231c0bb4fa9af911: D-01..04 VERIFIED_SCOPED; independently verified 332/332 evidence, 17/17 source, DLL and 3/3 production saves; current build daaf646e Succeeded 13.51s. Actual SP 210B and MP 291B restore (historical pinned builds), role swap/reconnect and real host/client ready after reset (current build). Do not reclassify historical failures or BUG-E1-02 v2. No B2 approval. Nonpilot startup/physical HUD remain F2; no full same-build restore claim.
- REF-GP010-09 — D2 generic Windows UE SHA256 assert fixed scoped with CNG; IPC command reply collision fixed scoped with immutable per-seq replies, log oracle buffering resolved by clean exit verification. Keep historical failures and distinct from BUG-GP010-04 B reader contention; B2 still owns share-delete/freshness/identity. Writer coverage scoped, not kernel proof. F2 must exercise native service physical HUD/real inputs and actual readiness, no synthetic or premature PASS.

## GP-010 — F2
- REF-GP010-10 — F2 80d45798002a1341cbe4373901cf8f5267935804, build 96de5b5a, scoped actual SP HUD/reset/rollback. Independently verified 17/17 Git+local source, DLL, 129/129 screenshot hashes, 3/3 saves, five UBT logs and raw movement audit. F-01/02 PASS_SCOPED, F-03 NOT_RUN, F-04 PARTIAL. Attempt12 runner coordinate failure retained (not product rollback failure); attempt14 successful actual rollback/recovery. F3 targeted physical persistence SP/MP and resource/diagnostic closure; no B2 approval.
- BUG-GP010-05 — isolated Sandbox movement direction regression (F2). Actual key/IA_Move present, controller yaw0/180 caused Mover +/-Y input with X=0; fixed scoped nonlegacy controller -90 control basis in SetControlRotation/pre-tick. Attempt12 10/10 real movement probes, six actual post-reset moves, Y=0, attempt14 recovery 410.826cm. VERIFIED_SCOPED SP, MP/current integrated build regression still F3/E. Not evidence of global absence of invisible walls, nor proof of climbing. No shared AST/Mover changes. Manual focus confirmed by user; automatic focus still PARTIAL, do not claim auto focus success.

## GP-010 — F3
- REF-GP010-11 — F3 61b352f35a00552a3cb877e09f75fed87d9d34ae VERIFIED_SCOPED F-01..04 cumulative same DLL; 356/356 evidence, 17/17 source, DLL and 3/3 saves independently verified. Actual SP13 and MP6/MP8 physical persistence/authority/reset/restore/movement; MP8 both roles 2->4->2 blocks, epochs and positions restored, no Y drift; 6 native writer observations per evidence. MP7 actual physical obstruction, not input regression; test order corrected. No native change or B2 approval. F4 not required. E/B2 retains own matrix and benchmark, manual focus and capture freshness.
- BUG-GP010-06 — OPEN intermittent MP Load IO_ERROR (F3 MP6). Actual HUD click observed, no successful load_begin, canonical snapshot unchanged. Precise low-level cause unproven; MP7/MP8 PASS same DLL, NOT FIXED. E/B2 track actual status and lifecycle/open/write/path/share diagnostics if recurrence, owner D2 for targeted fix; no automatic retry hiding FAIL, no full re-audit solely for nonreproducible issue. Prior MP3/4/5 harness mapping/start/focus failures and MP7 physical obstruction retained in F3 evidence; B2 adopts tested corrections and real evidence, not all are product bugs.

## GP-010 — B2a / E1 checkpoint
- REF-GP010-12 — B2a d963ee63d8a477b2d521a873597bed5b01a91f84 VERIFIED_OFFLINE: exact final CI 46244829178 Windows 51 PASS, Linux 49 PASS+2 intended skips, 9/9 manifest, actual Win32 temporary-file share-delete rename PASS. UE runtime NOT_RUN; B2b after E1 actual evidence/release and conductor exact proof. BUG-GP010-04 external reader candidate verified offline, not live resolution; BUG-GP010-06 still OPEN.
- BUG-GP010-07 — OPEN E1 native Match settings count mismatch, independently inspected E head 2bb7062d05101bcb8005e3a41549e4c0df0ad4a0, PWGv3Measurement.inl Match requires 4 but compares 5 keys. E1 owner correct and verify real positive + mismatch-negative ack/CSV; B retains five fields. E1 checkpoint PARTIAL, no B2 approval or released slot. No native change by conductor.

## GP-010 — E1 delivery
- REF-GP010-13 — E1 0f729003d68d3afcf89095ea4d01c8dfa91058bd VERIFIED_SCOPED; build 463bb7e7f622392f0c9e5766e6c8c577e1f9f880 exact DLL 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, independent 40/40 candidate, 21/21 Git blobs, 295/295 evidence incl.14 closed CSV, 3/3 saves, raw build04 Succeeded29.49s. Actual B2a archived parser validation 21 positive /4 expected rejected /10 valid CSV; mixed menu excluded, short intervals only. Actual E SP/MP native integration, scoped file rollback/re-enable, layout rehearsal PASS; no B2 runtime approval. Full E2 T01–T10 remain as documented, T09 BLOCKED, no unsafe PIE/v2. No native edits by conductor.
- BUG-GP010-07 — RESOLVED_SCOPED: E1 comparator requires all five keys; actual positives and wrong-settings negatives verified. Prior SP2 measurement append I/O failure retained, native append/retry improvement verified scoped on later build; not D2 Load IO_ERROR. BUG-GP010-06 OPEN, BUG-GP010-04 still live B2 test pending. B2b exact fresh preprobes then conductor private proof; no fabricated approval.

## GP-010 — B2b preprobe approval
- REF-GP010-14 — B2b 2d3726c43d3ac24758cc2dba3c79a6b3bcbf9589 PREPROBE VERIFIED_SCOPED, 5/5 actual fresh role probes, independent 105/105 +18/18 mapping artifacts, 40/40 candidate, 2/2 IMC and 3/3 saves, 8/8 staged scripts; exact three conductor private config/proof files, validated unchanged B2a parsers read-only, no supervisor started. B2b live authorized exact runs only, actual runtime NOT_RUN. BUG-GP010-04/06 remain OPEN. No new native change or production configuration change.

## GP-010 — B2b live checkpoint 01
- BUG-GP010-08 — full guard scheduled from start rather than completion, causing consecutive 22.368/25.687s scans and prelaunch deadline failure in SP-E01. Actual result FAIL with no child/input and integrity PASS; consumed root cannot be reused. Guard correction 907002cc9e173c99115019ac0ce52f577c09df70 accepted scoped offline for live validation, not runtime resolution; stage 9/9 and manifest10/10 verified. Read-only profile reported ~21.028 ->10.529s with same metadata/writers; held input may safely abort at due full audit. No evidence that user activity caused failure. B2b retains authority for ordinary corrections and bounded fresh replacement proof generation under explicit GP-010-Progress policy. BUG-GP010-04/06 OPEN.

## GP-010 — B2b final
- REF-GP010-15 — B2b 487241452f42db397438a2b337d451bc67e8ebce VERIFIED_SCOPED/PARTIAL. Independent 10/10 manifest, 9/9 staged, 42/42 candidate+IMC, 3/3 saves, 398/398 final SP-P02/MP-P02 evidence, actual COMPLETE 5+8 tests and 61s MP/reconnect/physical persistence, all process exits0. Preserve earlier failures (including E02/E03 terminal FAIL); focus loss/CSV NOT_RUN -> E2, no B3. 70 Windows offline tests reported twice; no new Linux claim. BUG-GP010-08 guard schedule fixed scoped runtime; status publication, bootstrap and passive observation corrected scoped; long full scans/heartbeat delays remain measured overhead, not safe to bypass. BUG-GP010-04/06 OPEN; current native publication failures remain, IO_ERROR not reproduced not fixed. E2 distinguish native operation time from end-to-end ready, maintain protection and matched performance profiles.

## GP-010 — E2 final
- REF-GP010-16 — E2 23951a751b6f7a5566b48dd8f077ab22d2655005 VERIFIED_SCOPED/PARTIAL; independent 733/733 evidence, 42/42 candidate+IMC, 21/21 native Git blobs, 3/3 saves, 10/10 actual stage, 9 exact raw outcomes (five COMPLETE, four FAIL incl expected-negative), UE idle. Current-build SP restart/import/wrong-format, collision/Y, real focus-loss release and native CSV scoped; baseline SP/MP triplicates matched 800x600 segmented, no full perf acceptance. No native change. Generic B2 voice label retained on main, exact archived E2 stage preserved. T01/09/10 blocked for isolation, T05–08 limitations remain, user decision mandatory. G reduced independent review, at most one justified live test, no blanket repeat.
- BUG-GP010-09 — OPEN E2 ephemeral reset applied actual fixture/epoch/full-ready but native lifecycle pair missing, E02 raw FAIL, cause not established; persistent reset evidence separate, no reclassify. Guard-held abort E03 is known safety behavior not proven gameplay regression. BUG-GP010-04/06 remain OPEN. User-observed locomotion animation/travel mismatch tracked separately, no repair in GP-010.

## GP-010 — G independent closure review
- REF-GP010-17 — G b2df4080bb4e37e8ee68c252ef2b57679c715eac VERIFIED_SCOPED/PARTIAL, representative read-only independent review: CSV 6/6 (26,888 frames), production save hashes 3/3, candidate hash samples 3/3; gameplay collision, MP reconnect, SP restore and actual focus-loss evidence consistent within stated scope. No material new discrepancies. No runtime replay; NOT_RUN, justified as duplication. T01/T09/T10 safety blockers and T05–T08 limitations remain, BUG04/06/09 OPEN. GP-010 awaits explicit user acceptance with limitations. FIX-001 locomotion separate; previous movement PASS does not verify expected movement speed.

## GP-010 acceptance and FIX-001
- DEC-016 — GP-010 ACCEPTED_WITH_LIMITATIONS by user, preserve all historical FAIL/BLOCKED/NOT_RUN and BUG04/06/09 OPEN.
- FIX-001 — OPEN locomotion animation/travel mismatch, report c25bd021879fcd4307d6833bc99c63f8d7375553. Reported 55 plateau165 cm/s with full Mover X, 35 clear forward sweeps; exported Walk165 Run375 Sprint585. Conductor independently confirmed v2 RefreshASTPossession exists, v3 lifecycle lacks it. Actual gait/cache/effective speed and causality UNCONFIRMED, no fix yet. Isolated Sandbox uses real AST pawn, Mover, animations and IMCs, not legacy PWG controller. Explicitly preserve AST contract rather than replace movement; authorized targeted execution, no GP-010 reopen.

## FIX-001 — resolution
FIX-001 — RESOLVED / VERIFIED_SCOPED, 2026-11-30. User independently tested and confirmed movement problem repaired. Delivery f51cd6da4e946034ecbb30f2afb496294f2f3aac, actual native build source 63ba6bfc352f276eb41d0c89d4750b2797f5045d, DLL SHA256 716b926b135e87be5efe41a45d1e5b94bc5abae95d2069bc0a8bc8006ced9f65, UE5.8.1 CL56057345. Exact one source file PWGv3SandboxGameMode.cpp +84 lines (blob 58992c4756b48012412ab35ee0f161da0f0aa2ef, source SHA256 80ab77b98e0b7767534edbef6be2cd07cb7001584583ee8ae362e12f8f80a0d8), no removed lines, no native asset/shared/v2/config/engine edits. Restored AST StateManager ownership refresh on possession, acknowledgment and relevant unpossess, checked zero-parameter reflection signature, isolated nonlegacy controller scope; diagnostic read-only opt-in flag retained, no F10 mutation or gait/speed forcing. Causal same-pawn A/B archived samples hashes4/4 independently verified, 165 to ~375 cm/s as reported, actual cache/gait/animation consistency. Conductor independently read actual three regression summaries and verified their hashes, candidate manifest and all 50/50 current protected path hashes, 3/3 original production saves, build.log hash and raw UBT success17.11s, private candidate/production-before/runner hash; no UE/build process observed. Actual 17/18 strict final directional checks (SP6/6, host5/6, client6/6); host sprint D correct gait/override585, median573.43 peak582.98, 2 rather than required3 settled samples; retain false strict verdict, no demonstrated sprint defect, no rerun. Original SP sprint input injection failure retained, scan-code retry PASS. SP reset/respawn, jump/land, wall, W/S Y0 and MP reconnect passed scoped; all five final regression native exits0, no held keys/stale ready/test saves/persistence per summaries. No independent full raw rehash or runtime replay, no full traversal/combat/v2 regression, no repeat GP-010. Historical GP-010 E1/E2/B2b evidence stays tied to original DLL 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, not claimed on new candidate. Current local candidate is FIX-001 build. Private evidence Saved/ChatGPT/PWGv3/GP-010/20261130-FIX001-FINAL/GP-010-F and 20261130-FIX001-DIAG/GP-010-F/sp-ephemeral-2; final candidate.json SHA256 594881fd73fca57dcbc96e70b3fd4cfab28df2a911875f8121695baaae6390c5. All slots released. GP-010 ACCEPTED_WITH_LIMITATIONS DEC-016 remains closed; BUG04/06/09 and previous test limitations unchanged. No further FIX-001 phases. GP-020 ready for successor planning only upon separate user instruction; no GP-020 started.
