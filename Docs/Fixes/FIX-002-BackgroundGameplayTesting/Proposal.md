# FIX-002 (proponowany) — Background Gameplay Testing

**Status: PROPOSAL / NOT_AUTHORIZED / NOT_IMPLEMENTED / RUNTIME_NOT_RUN**  
Data: 2026-11-30. Dokument do decyzji użytkownika i Dyrygenta, nie aktywne zadanie. Numer FIX-002 jest proponowany, nie stanowi rezerwacji zakresu.

## 1. Cel i granica obietnicy

Umożliwić wykonawcom zwykłego ChatGPT prowadzenie rzeczywistych automatycznych testów gry PWG v3 na tym samym komputerze, podczas gdy użytkownik pracuje w innych aplikacjach. Domyślna ścieżka testowa ma nie wymagać oddawania myszy, klawiatury, fokusu, minimalizowania własnych okien ani ręcznego przełączania hosta i klienta. Gra ma wykonywać swoje normalne mechaniki, a nie zwracać spreparowane wyniki testów.

Rozdzielić trzy niezależne zagadnienia:
- **Pulpit:** wejście i obraz przypisane do procesu gry, bez ingerencji w fizyczne urządzenia i okna użytkownika.
- **Zasoby projektu:** nadal jeden właściciel lokalnego buildu/UE, izolowane role i zapisy. Brak fokusu nie oznacza bezpiecznej równoległej modyfikacji tego samego projektu.
- **Sterowanie pracą agentów:** istniejący lokalny supervisor może sam wykonać skończony, z góry zadany scenariusz i zapisać rezultat. Nie oznacza to, że zakończony chat samodzielnie rozpocznie kolejny turn, odczyta wynik, poprawi kod lub wyśle komunikat do innego chatu. To osobny problem Command Center, poza zakresem.

**Wyłącznie zwykły ChatGPT + GitHub + ReMCP (MCPENROUZ jako istniejący fallback) + lokalny Unreal/Python/C++.** Bez Codexa, Work, OpenAI API, nowych płatnych usług, uzależnienia od agentów chmurowych lub automatyzacji interfejsu ChatGPT. GitHub Actions może sprawdzać przenośny kod i kontrakty offline, nie zastępuje lokalnego runtime AST. Brak założenia, że runner ma licencjonowane assety, pełny projekt, odpowiedni GPU lub zainstalowany silnik. Nie uzależniać rozwiązania od rozwiązania problemu transportu Command Center.

## 2. Stan faktyczny i źródła

Audyt repozytorium: main [af2ab09ba550d64011ce04b83138b96b3f40ddd4](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/af2ab09ba550d64011ce04b83138b96b3f40ddd4). Nie wykonano lokalnego audytu instalacji, builda ani runtime w ramach sporządzania tej propozycji.

Źródła wewnętrzne (linki względne, interpretować według wskazanego snapshotu):
- [AGENTS.md](../../../AGENTS.md), §4, §5, §8, §14 (Gameplay Verification First), §19, §20; [CONDUCTORS.md](../../../CONDUCTORS.md), §8–10. DEC-013: jedyny projekt roboczy AST_V1_18, zakaz drugiej pełnej kopii i naruszania backupu. Aktualne zasady wymagają normalnego inputu i fizycznego slotu przy metodzie SendInput. Propozycja nie zmienia tych zasad.
- [B1 Contract](../../Stages/GP-010/Tasks/GP-010-B/Contract.md), [B2a Contract](../../Stages/GP-010/Tasks/GP-010-B/B2a/Contract.md), [B2b FinalDelivery](../../Stages/GP-010/Tasks/GP-010-B/B2b/FinalDelivery.md), [E2 FinalDelivery](../../Stages/GP-010/Tasks/GP-010-E/E2/FinalDelivery.md). To istniejący kontrakt i historyczne dowody, nie wyniki FIX-002.
- [win.py](../../../Tools/GP-010-B/win.py), linie 18–126: Win32 SendInput, GetForegroundWindow, kontrola własności HWND; ImageGrab.grab odczytuje prostokąt ekranu, nie wewnętrzny render gry. Obydwie ścieżki zależą od aktywnego okna.
- [b2_runtime.py](../../../Tools/GP-010-B/b2_runtime.py), m.in. preflight, notice_launch, role_args, eligible, stable_window, launch, focus, layout, sample, panel_capture, toggle: oczekiwanie na bezczynność użytkownika, widoczne okno, fokus oraz fizyczne F8 i kliknięcia. Stable window wymaga m.in. 12 s stabilności i co najmniej sześciu progresywnych obserwacji. Samo zastąpienie SendInput nie wystarczy.
- [b2_bridge.py](../../../Tools/GP-010-B/b2_bridge.py): identity, state_record, full_pair, validate_runtime_config, proof_extension, broker_request, measurement_ack. To fundament dalszej izolacji; background wymaga nowego jawnego profilu, nie obchodzenia walidatora istniejącego.
- [PWGv3SandboxGameMode.cpp](../../../Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp): APWGv3SandboxController::InputKey (F8, F9/F10, fizyczny pointer i panel); PlayerTick/readiness; kontrola faktycznej obecności IMC_Sandbox i IMC_AST, akcji związanych z rzeczywistym Pawn, possessed, writer, ready/pawn epoch. Zatem nie każda czynność to Enhanced Input Action; szczególnie panel i diagnostyczne F-key wymagają osobnej klasyfikacji.
- [GP-020-Progress.md](../../../GP-020-Progress.md): C ma wyłączny slot lokalnego UE/buildu/inputu; A/B przyjęte w zakresie. Nie przeszkadzać C, nie zmieniać jego gałęzi ani nie przenosić wyników FIX-002 na GP-020 automatycznie.
- E2 §Benchmark summary: rzeczywisty SP ephemeral startup-to-full-ready 91.094–108.640 s (niekontrolowane warm/cold); koszt pełnego guarda w próbach SP ok. 24.53–25.07 s, MP ok. 37.47–38.70 s. Próbki pamięci SP B03 working-set ~8.87–8.93 GB, dedicated GPU ~2.39 GB; MP B01 private ~11.45–11.48 GB per rola w obserwowanych próbkach. Nie są to dane o aktualnej wolnej pamięci ani prognoza kosztu offscreen. Uzasadniają ostrożne grupowanie testów, nie wyłączenie guardów.
- AGENTS §5 zawiera istniejący przykład commandletu Automation z -nullrhi; nie stanowi dowodu, że prawdziwa postać AST zadziała w NullRHI.

### Dokumentacja producenta (UE 5.8, sprawdzona przy sporządzaniu planu)
- [Enhanced Input: InjectInputForAction](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/EnhancedInput/IEnhancedInputSubsystemInterface/InjectInputForAction?lang=en-US)
- [Enhanced Input: StartContinuousInputInjectionForAction](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/EnhancedInput/IEnhancedInputSubsystemInterface/StartContinuousI-?lang=en-US)
- [UGameViewportClient::InputKey](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UGameViewportClient/InputKey?lang=en-US), [FInputKeyEventArgs](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FInputKeyEventArgs?application_version=5.8)
- [Command-Line Arguments Reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-command-line-arguments-reference?lang=en-US&application_version=5.8): RenderOffScreen i nullrhi.
- [FScreenshotRequest::RequestScreenshot](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FScreenshotRequest/RequestScreenshot?application_version=5.8)
- [Gauntlet overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/gauntlet-automation-framework-overview-in-unreal-engine?lang=en-US&application_version=5.8): uruchamianie i walidacja sesji, nie automatyczna implementacja gameplayu.

Repo raportuje UE 5.8.1 CL 56057345. Istnienie publicznego API/flag UE 5.8 nie jest dowodem dostępności konkretnej sygnatury w lokalnym buildzie, poprawnego routingu AST, braku fokusu w czasie startu ani funkcjonowania offscreen z D3D12. Te rzeczy są osobnymi bramkami.

## 3. Rejestr wykonalności: fakt, hipoteza, wykluczenie

| Element | Stan na dziś | Wymagany dowód/ograniczenie |
|---|---|---|
| Odczyt i zapis GitHub, lokalny supervisor, build/test przez ReMCP, normalny runtime AST w izolacji | POTWIERDZONE historycznie w GP-010/020 | Zachować faktyczne zabezpieczenia i przypisanie zasobów |
| SendInput i ekranowy capture bez fokusu w obecnym harnessie | NIEZGODNE z jego konstrukcją | Nie próbować zmusić starego backendu do pracy w obcym oknie |
| In-process event do viewportu lub lokalnego kontrolera | API udokumentowane, integracja HIPOTEZA | Kompilacja w dokładnym UE; realny FKey -> IMC -> action -> AST/Mover, bez fokusu |
| Enhanced Input injection | API udokumentowane, integracja HIPOTEZA | Normalne bound actions, Started/Triggered/Completed, hold/release, wartości osi; nie dowodzi mapowania fizycznych klawiszy |
| RenderOffScreen + D3D12, prawdziwa gra i obraz bez aktywnego okna | Flaga udokumentowana, HIPOTEZA na tym PC | Brak przejęcia fokusu od startu do końca, progres gry, poprawny viewport i klatki obu ról |
| NullRHI dla czystej logiki / części testów fizyki | Tryb udokumentowany, kontrakt repo ma przykład | Każdy zakres oddzielnie; nie dowodzi animacji, renderu, UI ani zgodności pełnego AST |
| Menu F8, kliknięcia, Save/Load, reset bez pulpitu | HIPOTEZA; obecnie zależne od fizycznego pointera i panelu | Osobny adapter logicznego pointera/hitboxa i realna ścieżka operacji, nie fałszywy wynik |
| Parkour, walka, ragdoll, destrukcja, dynamiczne obiekty | POTENCJALNE zastosowania, NIEZWERYFIKOWANE | Wykazać właściwe wejścia, zachowanie i obserwowalny wynik w przyszłych GP; bez obietnicy pełnego pokrycia teraz |
| Użytkownik pracuje w innych aplikacjach podczas MP | HIPOTEZA integracyjna, cel FIX-002 | Test współbieżności, brak ingerencji, stabilny runtime i brak przeciążenia |
| Użytkownik edytuje ten sam projekt UE podczas buildu/gry | POZA aktualnym kontraktem | Odrębna decyzja o izolacji plików/writerów, brak obietnicy |
| Bezobsługowe zakończenie jednego zadania supervisor | Możliwość zgodna z istniejącym modelem procesów, wymaga testu nowego profilu | Ograniczony scenariusz, lease, watchdog, log i exit code; po utracie chatu bez nieograniczonego inputu |
| Nieograniczona autonomiczna praca zwykłego chatu po zakończeniu turnu | NIE ZAKŁADAĆ | Poza FIX-002; brak obietnicy samowznowienia |

## 4. Wybór architektury — kolejność kandydatów

**K1 — zdarzenie klawisza w UE, preferowane jeśli działa.** Wygenerować FInputKeyEventArgs wewnątrz właściwego procesu i przekazać je do normalnego wejścia własnego game viewportu; ewentualnie do InputKey lokalnego APWGv3SandboxController, jeżeli viewportowa ścieżka okaże się nieosiągalna. Porównać obie na podstawie lokalnego źródła silnika, nie zgadywać constructorów, device ID ani tick order. Cel: zachować FKey, rzeczywiste mapowania, triggery/modifiers i normalny routing. Controller-level omija wcześniejsze etapy viewport/Slate, dlatego poziom wejścia jawnie raportowany. Klawisze wyłącznie w lokalnym graczu danej roli, nie na serwerowym kontrolerze reprezentującym zdalnego klienta.

**K2 — wstrzykiwanie InputAction.** Jeśli K1 nie działa w offscreen albo nie zachowuje poprawnej semantyki, sprawdzić Enhanced Input injection na istniejących akcjach z mapowań AST. Wartości i typy akcji odczytać z assetów/bindingów (nie zakładać nazwy IA_Move ani rodzaju osi). Triggery i modifiers mogą różnić się od fizycznego FKey, a continuous injection wymaga jawnego stop/release. Weryfikować realne zdarzenia i zachowanie. K2 nie dowodzi poprawności FKey -> InputAction, konfliktów kontekstów, fizycznych hotkey, Slate czy systemowego inputu; oznaczenie ACTION_INJECTED. Nie mieszać K1 i K2 w jednej akcji. Jeżeli oba działają, preferować wcześniejszy punkt prawidłowej ścieżki wejścia, bez nadmiernej komplikacji.

**K3 — jawne polecenia fixture/diagnostyki**, tylko do setupu, capture, resetu kontrolowanego przez harness i sprawdzenia gotowości. Dozwolone wyłącznie przy precyzyjnie rozgraniczonej fazie i dowodach. Nie przedstawiać wywołania funkcji skoku, ustawienia velocity, teleportu, bezpośredniego server RPC mechaniki lub spreparowanego oracle jako testu gameplayu. Istniejące F9/F10 diagnostyczne nie muszą korzystać z InputAction; zachować ich autorytet i znaczenie.

**Rozwiązania odrzucone jako domyślne:** PostMessage/SendMessage do obcego HWND (nie dowodzi routingu Raw Input/Enhanced Input), globalne SendInput podczas pracy użytkownika, wymuszanie SetForegroundWindow, wirtualny pulpit Windows jako gwarancja izolacji, minimalizacja z założeniem poprawnego ticku, VM/RDP z niepotwierdzonym GPU i licencjami, drugi pełny projekt, zmiana silnika, od razu migracja do Gauntlet. Gauntlet można rozważyć dopiero przy wykazaniu konkretnej przewagi; sam nie rozwiązuje wejścia. Nie instalować sterowników wirtualnych urządzeń, hooków systemowych ani usług bez odrębnej decyzji.

## 5. Docelowy podział odpowiedzialności

```text
Zwykły ChatGPT -> ReMCP -> lokalny Python supervisor (istniejący GP-010)
                         |   walidacja proof, guard, Job Object, oracle
                         +-> host: odrębny bridge -> natywny adapter -> AST
                         +-> client: odrębny bridge -> natywny adapter -> AST
                         <- fresh state + input trace + capture + lifecycle
                         -> result / index / raport do GitHub
Pulpit użytkownika: niezależny, bez globalnego wejścia i przejęcia okien.
```

Nie budować drugiego launchera. Preferować rozszerzenie aktualnego B2Run i istniejącego natywnego bridge w AST_PWGv3. Zachować stare ścieżki, testy offline oraz fizyczny kontrakt bez cichych zmian. Zmiana shared AST, produkcyjnych assetów, engine source lub globalnych ustawień tylko po osobnej akceptacji. Rozważany moduł testowy/komponent w izolowanym pluginie, z minimalną delegacją z SandboxController; konkretne API i pliki do ustalenia po prototypie.

Rozdzielić niezależne osie config:
- input_backend: physical_win32 | native_key | native_action;
- display_profile: istniejące observable/benchmark oraz proponowane offscreen_rendered / headless_logic; porównywalny benchmark offscreen wyłącznie jako nowa konfiguracja;
- evidence_backend: desktop_crop | game_viewport | none (tylko headless i wąski zakres);
- game_mode: istniejące standalone/MP, profile ephemeral/persistence pozostają niezależne.
Walidator dopuszcza tylko świadomie zatwierdzone kombinacje. Dla background nie wywołuje notice_launch, focus/layout, idle check, desktop capture lub fizycznych klawiszy. Zastępuje *okienne* warunki gotowości równoważnymi dowodami natywnymi, ale nie usuwa gate/guard, peer, writer, epoch i proof. Brak właściwego dowodu kończy run. Nie wpisywać fikcyjnego HWND ani automatycznego PASS. Dla physical utrzymać dotychczasowe wymagania.

### 5.1. Bezpieczeństwo procesu i transport

- Wyłącznie lokalne pliki kontrolne w dotychczasowym świeżym root per run/role/attempt, bez nowego publicznego portu, HTTP serwera lub dostępu z Internetu. Osobny katalog test commands/acks; nie mieszać z prywatnym brokerem D2. Zachować istniejące reparse-point i path validation oraz uprawnienia; nonce to powiązanie sesji, nie pełne zabezpieczenie przed innym procesem tego samego użytkownika.
- Opt-in osobnym parametrem startowym, dokładna mapa, world type, tryb development/test, build i potwierdzony run proof. Domyślnie inertny poza Sandbox; brak aktywacji na PWG v2, produkcyjnym świecie, w nieautoryzowanym PIE i shipping. Nie dodawać ogólnej konsoli, eval, dowolnego RPC lub poleceń plikowych.
- Wymagania dla komendy: schema/version, run_id, role, attempt, PID, session nonce, seq monotoniczny, expected phase, player/pawn ID, ready_epoch/pawn_epoch, typ z allowlisty, ograniczony TTL, parametry o kontrolowanych zakresach. Zapis atomowy; konsumowanie raz, osobny immutable ack i trace. Odrzucić stale, replay, wrong-role, unknown command, malformed, zły epoch/phase, utratę readiness lub authority. ACK przyjęcia nie oznacza PASS mechaniki.
- Przetwarzanie tylko na game thread w kolejności względem PlayerInput; tick i rzeczywista chwila zdarzenia udokumentowane. Press/hold/release, axis, chord (po udowodnieniu) zachowują semantykę. Czas przytrzymania ograniczony; log rzeczywistego czasu i liczby ticków. W teście nie wymuszać stałego delta time po cichu.
- Native adapter śledzi wyłącznie własne przytrzymane wejścia. TTL, bounded lease/watchdog, cancel, utrata possessa/ready, reset/load/reconnect, stale heartbeat i zamknięcie zwalniają je; żadnych fizycznych key-up. Nie przenosić held input do nowego Pawn. Supervisor zamyka tylko własne Popen/Job Object; nie adoptuje cudzego PID, nie zabija po nazwie. Brak kolejnego press po błędzie; stop musi być bezpieczny nawet jeśli nie ma kolejnego turnu chatu.
- Dotychczasowy heartbeat może się opóźniać podczas pełnego guarda (B2b ObservationFix); nie używać pasywnego wyjątku jako autoryzacji komend. Zaprojektować rozdzielne, ograniczone czasowo lease wykonania/odczytu z mierzoną latencją. Nigdy nie osłabiać fail-closed, żeby test przeszedł. Przedłużenie tylko dla potwierdzonego żywego supervisora i prawidłowej sesji.
- Fizyczne wejście użytkownika nie może trafić do roli background. Gdy testowy proces przypadkiem otrzyma fokus lub pojawi się modalne okno, run nie powinien konsumować klawiszy użytkownika; sprawdzić strategię izolacji i bezpiecznego zatrzymania. Nie odzyskiwać fokusu automatycznie, nie przełączać okien użytkownika. Nie uruchamiać foreground fallback bez odrębnego uprawnienia.

### 5.2. Obraz i progres bez fokusu

Pierwszy kandydat: istniejący standalone game launch (UnrealEditor -game) z zatwierdzonymi flagami izolacji, D3D12 i RenderOffScreen, określoną rozdzielczością, bez audio i interaktywnych modalnych okien. Zweryfikować flagi/obsługę konkretnego buildu; nie zakładać, że brak konsoli oznacza brak HWND albo że offscreen na D3D12 działa zawsze. Nie wymuszać globalnych zmian systemowych. Monitorować od startu rzeczywisty foreground, pojawienie się widocznego okna i jego własność; nie odczytywać treści obcych okien ani wpisywanego tekstu.

Natywny capture: FScreenshotRequest / odczyt rzeczywistego game viewportu, po weryfikacji gotowości viewport/RHI, z prawdziwej kamery gracza. Zrzut z SceneCapture2D dopuszczalny tylko jako osobny typ dowodu, nie dowód finalnego postprocess/HUD, jeśli ich nie zawiera. Sprawdzić UI, tonemapping i faktyczne wymiary, asynchroniczną publikację, flush i zakończenie pliku. Zrzut pusty/czarny/nieświeży, źle oznaczony lub wyłącznie z innej kamery nie zalicza wymaganej obserwacji. Nie przechwytywać ekranu użytkownika.

Każda klatka: run/role/attempt/PID, seq, frame/timestamp, camera/viewport, rozdzielczość, RHI, actual render profile, path i SHA256. Klatki before/during/after wiązać z faktycznymi zdarzeniami i stanem; nie deklarować tego samego frame bez dowodu. Testować świeżość i zmianę treści na kontrolowanej zmianie sceny, nie tylko odrzucać czarne PNG (ciemne lokacje mogą być prawidłowe). Wydajność capture mierzona oddzielnie; preferować zrzuty na żądanie.

Background throttling, ticki unfocused, pauza, asset/shader loading, audio focus, anim graph i ewentualny brak Slate: lokalna weryfikacja. Zmierzyć rzeczywistą kadencję frame/physics/state i czasy. Jeśli potrzebna zmiana ustawień, ograniczyć do procesu/test profile, bez globalnej modyfikacji preferencji użytkownika. NullRHI jest osobną, opcjonalną ścieżką logiki; nie wymagać obrazu, nie zaliczać testów wizualnych. Nie udawać, że prawidłowe logi oznaczają renderowany gameplay.

### 5.3. Panel, persistence i rzeczywisty multiplayer

Panel F8 obecnie przełącza tryb gameplay/menu, a klik pobiera GetMousePosition i dispatchuje hitbox HUD. To zależność także poza Enhanced Input. Minimalny pilot może używać istniejącego bezpiecznego setupu fixture tylko gdy nie jest on badanym gameplayem, z dowodem rzeczywistego full-ready i bez obchodzenia D2. Jeśli początkowy fixture/bootstrap nadal wymaga panelu, trzeba wykonać wąski adapter już w pilocie albo wykazać dopuszczony równoważny setup; nie wpisywać ready ręcznie.

Docelowy pointer ma współrzędne w faktycznym viewport/canvas, walidację położenia i fazy, korzysta z istniejącego routingu hitboxa/dispatchu (lub innej udowodnionej ścieżki). Nie przesuwa systemowego kursora. Zachować F3 letterbox/scale przy odpowiednim profilu i potwierdzić faktyczne położenie. Test panelowej akcji nie może wywołać ruchu w gameplayu. Rozdzielić test domenowy Save/Load od testu fizycznego kliknięcia UI/Slate; obydwa nie są równoważne.

MP pozostaje rzeczywistym listen server + oddzielny client z normalnym possession, local input, prediction/replay, autorytetem, replikacją, odrębnymi rootami i nonce. Nie wstrzykiwać ruchu klienta na hosta; oracle obu ról sprawdza skutki i peer identity. Jeden host może obsłużyć podstawowe testy przed dołączeniem klienta tylko jeżeli aktualne bramki na to pozwalają; wynik nie jest standalone. Jeśli oba role muszą mieć full-ready, uruchomić obie. Nie przepisywać harnessu tylko w celu tej optymalizacji.

Zachować D2 prywatny broker, authority-only zapis, istniejące denial paths, writer observations, identity/epoch, preprobes, protected hash i realny load/reset lifecycle. Osobny test odrzucenia próby nieuprawnionego zapisu klienta, sprawdzenie hash i separacji. Brak fallbacku do produkcyjnego SaveGame. Jeżeli obecna bramka wymaga fizycznego okna, zaprojektować dowód równoważny w nowym kontrakcie, nie usuwać zabezpieczenia.

## 6. Plan etapów i bramki decyzji (propozycja, nie delegacja)

### P0 — weryfikacja projektu i warunków bez slotu
1. Odczyt aktualnego main, AGENTS/CONDUCTORS, kontraktów B/E/F/D i stanu GP-020. Zidentyfikować zależności foreground w launcherze, input, guards, status/proof, evidence, benchmarku, bootstrapie i testach.
2. Przygotować mapę realnych bindingów i ścieżek InputKey/Enhanced Input/AST, rozróżnić zwykły gameplay, F8/panel, F9/F10/diagnostykę. Brak dostępu do assetów z GitHub oznacza późniejszy lokalny odczyt po przydziale; nie zgadywać.
3. Potwierdzić dostępność ReMCP, możliwość zwykłego startu/odczytu procesu, Python, UE CL i toolchain, faktyczne zasoby sprzętowe, tryb sesji Windows i lokalne nagłówki/API po uzyskaniu odpowiedniego dostępu. Nie wykonywać tych czynności kosztem C.
4. Uzgodnić minimalny zestaw dowodów, granice ryzyka i dopiero potem autoryzować prototyp. Oczekiwany output: inwentaryzacja, decyzja o kandydatach, własność plików i plan rollback; bez PASS runtime.

### P1 — ograniczony pilot feasibility, bez przebudowy supervisora
Po zwolnieniu slotu przez C i odrębnej zgodzie na próby. Zastosować istniejące mechanizmy izolacji, proof i guards. Minimalny kod próbny pod opt-in; jeżeli bez niego nie można bezpiecznie uruchomić, ograniczyć implementację do niezbędnego adaptera.
- P1a: start rzeczywistej gry offscreen, readiness, progres, capture. Sprawdzić także moment startu/wyjścia. Jeśli focus zostanie przejęty choć raz, NO PASS dla background; nie zaliczać po samym późniejszym oddaniu okna.
- P1b: na tej samej sesji w miarę zgodności warunków sprawdzić K1: ruch w lewo/prawo, stop i skok z rzeczywistego wejścia. Zarejestrować akcje, stan Mover, XYZ i kontakty. Porównać z obowiązującymi parametrami AST/FIX-001; nie zaliczać samej obecności ruchu. K2 próbować tylko w razie potrzeby lub konkretnej niejasności.
- P1c: test cancel/expiry i zablokowanego/starego polecenia w tym samym pilocie; obraz podczas ruchu. Opcjonalny headless logic dopiero gdy istotny.
- Bramka: co najmniej jeden sprawdzony punkt wejścia, realne działanie i obraz bez fokusu, zachowana izolacja. Jeżeli fail: przyczyna, dowody, jedna uzasadniona alternatywa w ramach zakresu; w przeciwnym razie BLOCKED, nie dalsza wielka przebudowa. Nie uzależniać GP-020 od sukcesu pilota. Nie zakładać, że K1 albo offscreen zadziała.

### P2 — integracja profilu background z istniejącym harness
Po P1 i zaakceptowaniu wyników. Proponowane obszary zmian: Tools/GP-010-B/core.py, harness.py, b2_runtime.py, b2_bridge.py i osobny backend/adapter + testy; AST_PWGv3 native test-only code; aktualizacja kontraktu w osobnym dokumencie. win.py pozostaje fizycznym backendem. Konkretna lista po inspekcji diffu i uzgodnieniu własności, bez samowolnej modyfikacji shared code.
- Wspólny runner/scenariusze/oracle, profile-specific launch/readiness/input/capture/stop. Wszystkie etapy życia roli, również restart/reconnect, niezależne od fizycznego okna.
- Zatwierdzony proof per run obejmuje backend/profil, rozdzielczość, artefakty builda, mapę, seed, role, port, bindings i zakres dowodów. Domyślnie bez nowych uprawnień.
- Offline unit tests dla kontraktu i negatywów, bez pełnego powtarzania starych GP-010. Wykorzystać istniejące testy regresji dotkniętych seamów. GitHub Actions tylko tam gdzie faktycznie dostępne narzędzia; lokalna kompilacja dokładnego UE obowiązkowa.
- Uzupełnić brakujące elementy bootstrapu/panelu i bezpieczny persistence zgodnie z §5.3, jeśli niezbędne do codziennego profilu. Rozdzielić rdzeń gameplay i dodatkowy coverage UI. Nie wymagać pełnego menu/Slate w P1.
- Bramka: brak regresji starego trybu na adekwatnej próbce, izolacja, kontrolowany lifecycle. Wszystkie niezrealizowane elementy jawnie opisane; dopuszczalne etapowe wdrożenie scoped po decyzji.

### P3 — rzeczywisty zintegrowany test MP i współbieżność użytkownika
Jedna sesja host/client dla zestawu poniżej, jeśli scenariusze i bramki są zgodne. Jedna wcześniej uzgodniona próba porównawcza physical tylko gdy nie ma dostatecznych dowodów dla dokładnego buildu/semantyki; fizyczny slot i powiadomienia nadal obowiązują. Nie przenosić PASS ze starego buildu. Brak interwencji użytkownika w czasie background jest wymaganiem, nie opcjonalnym bonusem.
- Host i client rzeczywiście full-ready, właściwa rola, peer identity i świeży state.
- Host porusza się w obie strony i skacze, klient widzi faktyczny skutek; analogicznie klient, host widzi skutek i pozostaje autorytetem. Kontakt z przeszkodą, zatrzymanie, brak dryfu Y. Zgodność Mover i referencyjnych prędkości w porównywalnych warunkach, nie arbitralne progi. Oddzielić input delay od symulacji i sieci.
- O ile fixture i bramki pozwalają: nakładające się w czasie niezależne ruchy obu ról, dowód przypisania wejścia do właściwego procesu, brak niezamierzonego sterowania drugą rolą.
- Reset/Load/reconnect (tylko zakres faktycznie objęty nowym backendem): poprzednie wejścia nie przechodzą na nowy epoch; rzeczywiste lifecycle/denial i ochrona zapisów.
- Próba awarii podczas hold: odcięcie poleceń, cancel/wygaśnięcie lease, czyszczenie stanu. Bez wysłania globalnych key-up.
- Przez cały start, grę i zamknięcie użytkownik korzysta z przeglądarki/edytora tekstu lub innej niekonfliktowej aplikacji (dobrowolna próba uzgodniona z użytkownikiem, nie wymuszać). Test użytkownika ma potwierdzić brak zakłóceń, nie zastępuje automatycznego oracle. Automat sprawdza foreground tylko na poziomie identyfikatora procesu/okna, bez zbierania klawiszy/treści ekranu; zmiany między aplikacjami użytkownika są normalne. Rejestrować zdarzenia foreground WinEvent lub równoważny mechanizm plus kontrolne odczyty, nie twierdzić, że rzadki polling dowodzi braku krótkich przejęć. Zero własnych aktywacji/fizycznego inputu/capture desktopu, zero zaobserwowanych przejść na testowe okna, zero próśb o fokus.
- Finalny test i surowy log, indeks dowodów, realny exit, owned_remaining, before/after hashes. Jeśli użytkownik nie może uczestniczyć w próbie, część współbieżna NOT_RUN; automatyczny test nadal ma swoją wartość.
- Bramka: BACKGROUND_GAMEPLAY_VERIFIED_SCOPED dla dokładnego buildu i zbadanych funkcji, tylko po przejściu wymaganych pozytywnych i negatywnych prób. Nie deklarować wszystkich przyszłych mechanik jako zaliczonych.

### P4 — decyzja użytkownika/Dyrygenta i rollout
Porównać wyniki, koszt i braki. Po akceptacji proponowana aktualizacja AGENTS §14/19/20, CONDUCTORS §9/10 i kontraktu harnessu: background-first dla kwalifikujących się testów, bez osłabienia jakości dowodów. Do czasu akceptacji stare zasady pozostają nadrzędne. Rollback do physical poprzez config, nie poprzez ukryty fallback. Udokumentować przykład użycia, zakres supported/unsupported, profil i sposób diagnozy. Nie zamieniać FIX-002 w kolejny pełny etap PWG.

## 7. Minimalna macierz akceptacyjna

Każdy wiersz ma własny status PASS/FAIL/BLOCKED/NOT_RUN/N/A z uzasadnieniem; N/A tylko dla jawnie nieobsługiwanej klasy, nie dla obowiązkowej bramki. Wyniki funkcjonalne muszą korzystać z rzeczywistej postaci/assetów, nie zastępczej Pawn. Progi i porównania ilościowe ustalić po P0 na podstawie istniejącego kontraktu, konfiguracji AST i dowodów FIX-001; nie dopasowywać po wyniku.

| ID | Sprawdzana rzecz | Kryterium |
|---|---|---|
| BG-01 | Launch/ownership | Właściwe PID/role/nonce/build, świeże rooty; brak przejęcia fokusu i widocznych modalnych okien podczas pełnego lifecycle |
| BG-02 | Native readiness | Progres rzeczywistego world/viewport, full-ready z writer/peer i zgodnymi epoch; nie wymyślony HWND |
| BG-03 | Input semantics | Normalny binding i faktyczne action/AST/Mover; rozróżnione press, hold, release/stop, kierunki i skok |
| BG-04 | Gameplay/oracle | Realny ruch i prędkość w spodziewanym zakresie, Z skoku/grounded, kolizja blokuje, Y zgodne z aktualnym 2D kontraktem |
| BG-05 | Obraz | Rzeczywiste, świeże klatki z kamery roli, przed/w trakcie/po, wiarygodna korelacja ze stanem; brak desktop capture |
| BG-06 | MP | Obie role normalnie sterowane lokalnie i obserwowane z drugiej, poprawna authority/replication; izolacja wejścia |
| BG-07 | Negatywy | Zły run/role/nonce/epoch/replay/TTL, niedozwolona faza, utrata gotowości -> brak skutku; cancel/watchdog zwalniają własne wejścia |
| BG-08 | Izolacja | Realne preprobes, before/after protected hashes, odrębne zapisy, denial klienta w persistence, brak nowych nieznanych writerów |
| BG-09 | Pulpit | Zero działań globalnych, brak foreground testowych okien i przejęcia myszy/klawiatury, normalna współbieżna praca użytkownika |
| BG-10 | Cleanup | Kontrolowane zakończenie własnych procesów, brak held input/stale ready, wynik i indeks po stop |
| BG-11 | Regresja physical | Backend nadal działa w swoim kontrakcie, adekwatne dotknięte testy, brak cichej zmiany uprawnień |
| BG-12 | Panel/persistence lifecycle | Jeśli zakres obejmuje panel: rzeczywiste F8/hitbox lub jawnie sklasyfikowany adapter, actual reset/save/load, fresh epochs, brak bypassu; inaczej oddzielny status i physical fallback |
| BG-13 | Zasoby | Profil nie powoduje nieakceptowalnej utraty responsywności i nie maskuje problemów wydajności; wyniki i ograniczenia jawne |

Minimalne ukończenie rdzenia: BG-01–10, odpowiedni BG-11 i raport BG-13; BG-12 musi być zaliczony przed deklaracją pełnej migracji aktualnych scenariuszy panel/persistence. W BG-08 zachować wszystkie obowiązujące guardy; denial persistence wymagany dla tego profilu. Dopuszczalny węższy wynik ephemeral/gameplay po akceptacji, bez claimu migracji persistence. Jeżeli BG-01/09 FAIL, rozwiązanie nie spełnia głównego celu nawet przy poprawnym gameplayu.

## 8. Wydajność i równoległość — co realnie zyskamy

Nie obiecywać szybszego startupu, identycznych FPS ani pracy dowolnej liczby procesów. Offscreen render nadal może obciążać GPU; NullRHI może ograniczyć koszt renderingu w zgodnym zakresie, ale nie zawsze czas ładowania assetów. Oddzielić wall-time start->full-ready, guard, input/capture, tick/physics/frame, CPU/RAM/private commit/VRAM, hitch i network od czasu oczekiwania na użytkownika/turn GPT. Zapisać actual settings, RHI, viewport, fps cap, background throttling, build, seed, role; p50/p95/p99/n zgodnie z istniejącą metodą.

Proponowane profile: funkcjonalny background o umiarkowanym i jawnie zatwierdzonym cap/res (np. 30 FPS i 800x600 jako kandydaci, nie ustalone wartości; fizyka może wymagać 60 FPS), oddzielny matched benchmark z niezmienionym workloadem i kontrolowanym obciążeniem. Nie obniżać częstotliwości fizyki ani jakości, jeśli to zmienia wynik badanego testu. Benchmark podczas pracy użytkownika oznaczać concurrent/uncontrolled, nie porównywać bezpośrednio z idle baseline. Odnotować rzeczywiste obciążenie i ustalić bezpieczny budżet po pomiarach. Nie zmieniać priorytetów globalnie ani ograniczać procesów użytkownika.

Grupować zgodne testy w jednej sesji, bez restartu między każdą akcją; nie reużywać rootów wbrew kontraktowi, restartować przy zmianie buildu albo gdy wymaga tego scenariusz. Nie utrzymywać dwóch ciężkich instancji na zapas przed kompilacją; proces uruchomiony przed zmianą DLL nie dowodzi testowania nowego kodu. Nie optymalizować kosztem writer/hash/guard. W razie nieakceptowalnego obciążenia: zmniejszyć rozdzielczość/cap w zgodnym profilu, ograniczyć capture, testować grupami, a jeśli nadal jest źle, zawęzić zakres i uzgodnić tryb. Nie zakładać z góry, że da się równocześnie pracować nad tym samym AST_V1_18. Gdy użytkownik zmienia plik chroniony albo zapis podczas runu, guard może poprawnie zatrzymać test — nie wyłączać go.

## 9. Klasy dowodów i późniejsze użycie w GP

- PHYSICAL_OS: Windows -> normalny UE input -> gameplay; jedyny dowód fizycznych klawiszy/fokusu/systemowego pointera.
- NATIVE_KEY_VIEWPORT / NATIVE_KEY_CONTROLLER: zdarzenie FKey wewnątrz silnika, z jawnym punktem wejścia i zakresem pominiętych warstw. Gameplay może być rzeczywisty, nie jest to test OS/Slate.
- NATIVE_ACTION: istniejąca InputAction i gameplay, bez dowodu poprawnego fizycznego mappingu.
- FIXTURE_COMMAND: setup/diagnostyka/domain operation, nigdy samodzielny dowód wykonania akcji gracza.
- HEADLESS_LOGIC: tylko udowodniony zakres bez renderu.
- RENDERED_VIEWPORT / SCENE_CAPTURE / DESKTOP_CROP: różne typy obrazu, bez fałszywej równoważności.

Każdy przyszły GP może użyć background tylko w zakresie, który rzeczywiście pokrywa (np. parkour wymaga pełnej akcji i animacji, nie samego wykrycia krawędzi; ragdoll wymaga wejścia i odzyskania kontroli, nie ustawienia flagi; destrukcja wymaga właściwej akcji i realnej modyfikacji świata). UI, remapping, rzeczywisty input Windows, focus, interakcje kursorem i finalny odbiór wizualny nadal mogą wymagać trybu physical lub specjalnego adaptera. Weryfikacja pełnego projektu nie jest celem FIX-002.

## 10. Ryzyka, rollback, raport

| Ryzyko | Reakcja |
|---|---|
| Brak offscreen D3D12 / modal / kradzież fokusu | Odrzucić profil w tej formie; ograniczona alternatywa po dowodach, bez ukrytego physical fallback |
| K1 ignorowany przez viewport lub AST | Sprawdzić routing i lokalny device ID, wariant controller/K2, zachować klasy dowodów |
| K2 pomija mapping/hotkey/chord | Nie deklarować ich PASS, fizyczny test albo uzasadniony adapter |
| Brak klatek / nieprawidłowy render | Ustalić rzeczywistą metodę capture, oddzielić headless, nie zaliczać wizualnego testu |
| Reset/load/respawn zostawia input | Lease i epoch fail-closed, negatyw przed akceptacją |
| Native bridge zagrożeniem dla produkcji | Opt-in, allowlist, minimalne API, no shipping/no v2, test negatywny bramki |
| RAM/GPU/CPU zajęte, użytkownik pracuje na chronionych plikach | Przerwać własny run, nie zabijać cudzych procesów, nie zmniejszać ochrony |
| Za szeroki refactor / konflikt GP-020 | Mały prototyp, osobna gałąź po autoryzacji, jeden slot, brak merge bez review |
| Chat przestaje odpowiadać | Ograniczony lokalny scenariusz, watchdog i trwały status; nie oczekiwać kolejnego turnu ani nieograniczonego inputu |

Przewidywany rollback: domyślny fizyczny backend pozostaje nietknięty semantycznie; nowy profil opt-in. Cofnięcie zmian testowych przez uzgodnioną gałąź/diff, backup tylko dotkniętych plików, żadnej drugiej pełnej kopii ani operacji na backupie użytkownika. Po zakończeniu lokalna kontrola własnych procesów, guardów i hashy.

Przewidywany pakiet dostawy po ewentualnej realizacji: Assignment po autoryzacji, zwięzły Contract/IntegrationNotes, FinalDelivery.md, Manifest.json i TestResults.md (lub równoważne istniejące dokumenty); actual base/tested/delivery commits, build hash, run ID i role, local evidence paths/index SHA, wyniki i proweniencja, jawne limitations i koszty, status slotu. Nie publikować prywatnych danych, surowych sekretów/nonce D2, licencjonowanych assetów, obrazu pulpitu ani zbędnych binariów. Zachować FAIL i dowody; nie raportować samego COMPLETE jako gameplay PASS.

## 11. Zalecana decyzja przed wykonaniem

Najpierw niezależna weryfikacja P0: czy projekt umożliwia K1/K2, bezpieczne offscreen i capture w konkretnym buildzie oraz czy istniejące constraints dają się zachować. Po przeglądzie Dyrygent/użytkownik wybiera zakres pilota, właściciela, slot i ewentualnie zatwierdza ograniczone odstępstwo od obecnego wymagania physical input **wyłącznie dla oznaczonego eksperymentu**. Do pilota nie potrzeba nowego Dyrygenta wieloetapowego; sugerowany jeden wykonawca z ograniczonym celem, a następnie decyzja go/no-go. Jeżeli pilot potwierdzi podstawę, integrować bez blanket rerun GP-010 i bez uzależniania GP-020-C od nowej infrastruktury. Jeżeli pilot nie potwierdzi celu, pozostawić physical i raportować rzeczywisty bloker.

**To jest plan i propozycja techniczna, a nie instrukcje dla agentów, polecenie rozpoczęcia prac, zmiana AGENTS.md/CONDUCTORS.md ani zgoda na przejęcie slotu, zmianę projektu lub uruchomienie Unreal Engine. Plan należy najpierw zweryfikować na podstawie aktualnego repozytorium, lokalnego UE 5.8.1, rzeczywistych możliwości ReMCP i dostępnego sprzętu. Dopiero po weryfikacji i akceptacji użytkownika/Dyrygenta może zostać przekształcony w odrębne zadanie. Wszystkie hipotezy runtime pozostają NOT_RUN; żadna z nich nie jest gwarancją wykonalności.**
