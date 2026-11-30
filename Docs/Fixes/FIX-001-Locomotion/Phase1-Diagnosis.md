# FIX-001 — Locomotion — Faza 1: diagnoza i plan testów

Data: 2026-11-30. Status: STATIC/EVIDENCE VERIFIED_SCOPED; ROOT CAUSE CANDIDATE; runtime naprawy NOT_RUN. Zadanie niezależne od GP-010, bez przydziału slotu UE.

## 1. Wniosek dla Dyrygenta

Potwierdzono rzeczywisty limit prędkości w dotychczasowym Sandboxie: trzy dłuższe próby F2, przy pełnym kierunkowym wejściu X, mają 55 unikalnych późnych próbek prędkości Movera równych 165 cm/s (w granicach błędu floating point). To dokładnie skonfigurowany WalkSpeed AST, a nie RunSpeed 375 ani SprintSpeed 585. W 35/55 próbkach sweep w kierunku +X nie wykrywa przeszkody do 100 cm. B2b potwierdza pełne wejście i niską prędkość w pojedynczej krótkiej próbie. Użytkownik obserwuje animację truchtu/sprintu nieproporcjonalną do translacji.

Najsilniejszy kandydat na przyczynę: niespójny stan gait w AST po possession. PWG v2 zawiera celowy RefreshASTPossession, który wywołuje Set Local Controlled na komponencie StateManager po zmianie kontrolera, ponieważ AST zapamiętuje lokalne ownership w BeginPlay. Sandbox v3 nie wykonuje odpowiednika w swoich OnPossess/AcknowledgePossession/OnUnPossess. WalkingAST pobiera prędkość z Get Gait State StateManagera. Zbieżność brakującego kontraktu lifecycle i dokładnego WalkSpeed jest mocnym dowodem na kierunek diagnozy, ale **nie dowodzi jeszcze, że cache local-controlled pozostaje false ani że właśnie on powoduje niepoprawny gait**. Nie utożsamiać trybu ruchu Walking z enum gait Walk. Nie oznaczać FIXED. Nie zwiększać prędkości ani nie wymuszać stanu Run.

## 2. Zakres i provenance

- Main odczytany na 56d06240d8507d093dc557975926aa5048fbbe8c; pełne drzewo 276 wpisów, nieobcięte.
- Historyczny snapshot PWG v2: ca14293490b0e331a1e52a6b321c9ac983123d85, nie zakładam zgodności z aktualnym dyskiem.
- B2b: 463bb7e7f622392f0c9e5766e6c8c577e1f9f880, DLL 8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d, UE 5.8.1 CL 56057345.
- F2: build 96de5b5a5b202a3faa3135ef658abb02e9fdd34e, DLL d9c1018543e6f80067707dc30060a7a7914f68dfb5864012f9781b3387c3aaa2.
- Użyto GitHub oraz wyłącznie odczytu zamkniętych dowodów na Google Drive; obliczenia wykonano w odizolowanym środowisku asystenta. Nie użyto ReMCP, pulpitu, UE, UBT ani lokalnego projektu. Nie ingerowano w G; nie zmieniono kodu, assetów, configów ani zapisów. Brak nowej weryfikacji aktualnego stanu lokalnego projektu, zgodnie z ograniczeniem fazy.

## 3. AST: parametry i graf wyboru prędkości

Świeży eksport X2 z 2026-11-28:
`/AST_StateManager/Blueprints/MovementModes/BP_MovementMode_WalkingAST.BP_MovementMode_WalkingAST`, parent SmoothWalkingMode. Plik 88cd1f83a8f2fd269333.json, SHA256 1029730f2449a96107c9fbf2d81570a00ed941df1ede636fbfb254fbcfb83468, przeliczony i zgodny z X2 export-index-private.json. [Prywatny eksport](https://drive.google.com/file/d/1i2o5D_YP0GL53-qPZonapajRLwBE6sfN/view). Są to wartości CDO eksportu, a nie odczyt aktualnej instancji mode.

| Parametr | Wartość |
|---|---:|
| WalkSpeed | 165 cm/s |
| RunSpeed | 375 cm/s |
| SprintSpeed | 585 cm/s |
| CrouchSpeed | 200 cm/s |
| WalkAcceleration | 500 |
| RunAcceleration | 800 |
| SprintAcceleration | 300 |
| GaitChangeDeceleration | 300 |
| StoppingDeceleration | 1000 |
| SlopeRelativeVelocity | false |

Prześledzono połączenia, nie tylko nazwy:
- GenerateWalkMove: Get Gait State 133489C948BB93C2091861BF9D68F8AD -> Select 1724F4B74A12EC0E0CD39493A03FC1A5 (NewEnumerator0 = WalkSpeed, 1 = RunSpeed, 2 = SprintSpeed) -> Select ABF34F73481C7605C764FEB919E7AEB1 (crouch) -> SelectFloat B1264A82407D32FAB1C0A3B5963AACE5 (backpack enum, alternatywa 0) -> Set MaxSpeedOverride BE7709C3432ABFAAC39B94B9220A8046.
- Graf ma odrębną ścieżkę Override DesiredVelocity przy root-motion montage (02DBB7544E4E8EFE9520599991D0AC12: InOutVelocity, 9F008FCC435769484C8A7893510427AA: DesiredVelocity); opcjonalne slope-relative rotation; parent Generate Simple Walk Move D6FDAB3F49FA4177B56F2288DAE5F3CD otrzymuje OverridenDesiredVelocity. Root motion nie jest wykluczony bez pomiaru aktywnych montage/layered moves.
- Nie znaleziono w SandboxGameMode.cpp jawnego skalowania prędkości ani ustawiania gait. Fallback MaxSpeed 600 z kodu v2 dotyczy lane move, nie jest dowodem RunSpeed. Mode name Walking nie identyfikuje gait.

## 4. Dowody runtime już istniejące (bez nowego uruchomienia)

### F2, attempt 12, Control, seed 848

Źródło: Saved/ChatGPT/PWGv3/GP-010/20261129-GP010F2-01/GP-010-F/sp-ephemeral-12/; [katalog prywatny](https://drive.google.com/drive/folders/1VGnDtAHCnX_kIADOYgbQdQp5yj41rd6d).
Metoda: deduplikacja po native seq osobno w każdym pliku; filtr runner key_down=true, native key_d=true, mover_world_input.x > 0.99 i runner t >= 1.0 s. Wszystkie próbki miały Y=0 i IA_Walk=IA_Sprint=0 w obserwacji. Brak telemetrii faktycznego enum gait. t to czas próby runnera, nie Mover sim time. Odczyt prędkości z Mover GetVelocity, nie z kamery.

| Plik | Wszystkie / unikalne | Późne pełne D | vX min/med/max cm/s | +X sweep clear 100cm |
|---|---:|---:|---:|---:|
| control-1-gameplay-d-samples.json | 41/41 | 17 | 165/165/165 | 10 |
| control-2-gameplay-d-samples.json | 44/43 | 19 | 165/165/165 | 12 |
| control-3-gameplay-d-samples.json | 42/41 | 19 | 165/165/165 | 13 |
| Razem | 127/125 | 55 | 165/165/165 | 35 |

SHA256 samodzielnie obliczone z pobranych plików (nie deklaruję pełnej ponownej walidacji indeksu dowodów F2):
- control-1: 55461584d950ef2f2ee9ca04ec9d0c6112e6994815fab9563a83dcba04d9e70e
- control-2: 1c40817c06f32b498722fa0ed2bf819f476135f8a1a1dbb2d933621d4535a410
- control-3: 839d96f15f36319c42d3f232dc06d7c767b227ab828fe23ecab44428be856d6b

Stałe 165 wskazuje na limit zbieżny z WalkSpeed; brak dowodu, że enum Get Gait State rzeczywiście był Walk, że badany mode używał dokładnie tych CDO lub że każdy test F2 odtwarzał wizualny błąd. Sweep clear nie jest pomiarem wszystkich rzeczywistych kontaktów Movera, ale osłabia hipotezę stałej przeszkody X. Nie wyklucza tarcia, depenetracji, innych normalnych i kontaktów podłoża.

### B2b, SP-P02, P02-move-D

Saved/ChatGPT/PWGv3/GP-010/20261129-GP010B2b-SP-P02/GP-010-B/tests/P02-move-D/; [katalog prywatny](https://drive.google.com/drive/folders/1Aeb5iY6x2427Q8oP-3HiNAluSQxb4Qeh).
Fizyczne D down/up 0.613142 s wg UTC (0.607 s wg monotonicznych zdarzeń). Przed: X=-960, Z115, vX0; podczas: X=-946.652728, Z88.149996, vX126.866352, grounded true, movement_state Walking, native key D true, IA_Move=1, mover input/world (1,0,0), yaw=-90, obie osie X clear 100 cm, +Y ściana 92.945 cm, brak start penetration; IA_Walk/Sprint 0. Po: X=-861.449221, vX0.194270, Y0. Przemieszczenie całkowite +98.550779 cm (obejmuje rozruch i hamowanie); krótka próba nie mierzy prędkości ustalonej. Realny BP_SirrohCharacter_C, anim instance /Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C.

Oracle MATCH, ale jego warunki to delta X 15..500 i Y ±0.01; nawet chód zamiast biegu przechodzi ten test. Dotychczasowy PASS nie był testem gait ani zgodności wizualnej.
SHA256 during.json af1b53505d41f8a686f4f4aca4577dbbfba9159c2d98650f998b50ff84e8fb1c; before.json 8b3900a9b45158703a98893d123f9b797d991123bd2e7c636024a2234278c1c2; after.json 2e19f83adbef14c3a76d9638d8ed88cedfab702a9aabb9d249f20cbeae00e68e.

### V2 baseline

GP-000-E/RealInput.md: SP2 D/A po 10s; camera X -648.203 -> -4299.48 -> -651.669, druga para -651.669 -> -4326.194 -> -681.946. Skala przemieszczenia kamery ~365 cm/s, zgodna rzędem wielkości z RunSpeed 375. To NIE jest bezpośrednia prędkość kapsuły, warunki nie są matched, nie obliczać dokładnego procentu regresji z kamery. MP v2 nie dostarcza pełnego baseline gameplayu.

## 5. Różnice ścieżek v2/v3 i kolejność hipotez

### H1 — brak odświeżenia AST ownership/gait po possession (priorytet najwyższy)
Snapshot v2:
- Source/Sirroh_Reimagineg_v3/Private/PWG/PWGPlayerController.cpp:68–77: RefreshASTPossession, komentarz o cache lokalnego ownership ustawianym w BeginPlay przed possession, tag StateManager, FindFunction("Set Local Controlled"), ProcessEvent.
- :349–368 wywołuje w OnPossess i AcknowledgePossession; :375–390 także na starym Pawn po UnPossess.
- v3 Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp:326–364: Super, ConstrainPawn, identity/readiness, camera, fixed yaw, brak takiego refreshu. Brak wywołania Set Local Controlled/RefreshASTPossession/Gait/InputProducer w tym pliku. Zbadać BP/komponent lifecycle przed uznaniem, że inne ścieżki nie wykonują odpowiednika.
- WalkingAST wybiera MaxSpeedOverride ze StateManager, więc cache/enum jest konkretnym punktem pomiaru. Sprawdzić stan lokalny i autorytatywny, a także czy zmiana ownership aktualizuje gait i czy animacja używa tej samej wartości.
- Nie zakładać, że istniejący v2 kod jest bezbłędny lub że wywołanie reflection bez weryfikacji sygnatury jest bezpieczne.

### H2 — różnica producenta inputu i custom danych AST
V2 PWGGameMode.cpp:236–264 (spawn), PWGSidescrollerInputComponent.cpp:34–54 (wiąże InputProducer), :64–79 (wywołuje oryginalny BP ProduceInput), :198–217 (fizyczne A/D, pełny signed X, DirectionalIntent, OrientationIntent), :218–240 (specjalne stany combat). Zachowuje custom input AST i zastępuje zwykły kierunek. V3 używa Super::SpawnDefaultPawnAtTransform i plane, nie tworzy v2 adaptera (GameMode.cpp:1008–1013), aktywne oba oryginalne IMC (:646–665). V2 SyncASTInputContexts (:646–701) duplikuje/filtruje konteksty i zachowuje IA_Walk/Sprint. Należy zmierzyć faktycznego producenta, typ inputu, custom data, action triggers/priorities; nie kopiować v2 komponentu z lane, combat i traversal. Pełne X w danych F2/B2b osłabia prostą hipotezę analog scale/normalizacji, ale nie rozstrzyga custom gait ani desired velocity.

### H3 — plane i orientacja, kolizje/parametry floor
V3 ConstrainPawn :215–224 ustawia normal +Y i origin zero; :316–325 oraz :613–619 wymusza yaw -90. F2 stary błąd yaw 0/180 kierował input w Y, powodując zero X; poprawka F2 przywróciła ±X. Obecny obserwowany pełny X nie traci długości przez samą projekcję na X/Z. Sprawdzić actual desired velocity/facing i projected displacement oraz contact normals. Nie wyłączać plane w finalnej naprawie. V2 ConfigureSidescrollerPawn :414–431 ustawia slope, floor sweep, step, friction i flat base, czego sam ConstrainPawn v3 nie robi. Test na otwartym płaskim odcinku i porównanie pre/post velocity/sweep/slide/floor. Nie usuwać ścian produkcyjnie.

### H4 — root motion / animacja / stride i sieć
WalkingAST ma ścieżkę montage velocity; ABP może wybierać animację z desired gait zamiast effective speed, stride/play rate, motion matching/chooser, root offsets mogą maskować problem. B2b potwierdza AnimClass, nie zawiera faktycznego play rate, aktywnego clipu, RM mode, gait ani stanu montage. Sprawdzić visual root i stopy względem kapsuły i rzeczywisty delta transform; odróżnić deformację animacji od fizycznego ograniczenia. SP F2 pokazuje limit, więc MP smoothing nie jest konieczną przyczyną. Nie wyłączać globalnie root motion, nie skalować animacji przed ustaleniem rzeczywistej przyczyny.

## 6. Plan fazy 2 — ograniczony, po zwolnieniu slotu przez G i decyzji Dyrygenta

### FIX-001-T0 — preflight i minimalna instrumentacja
- Potwierdzić aktualny SHA, source/asset/DLL hashes, opt-in, unikalny UserDir, izolację writerów i trzy produkcyjne save hashes. Nie używać starych autoryzacji B2b. Brak potrzeby powtarzania pełnych GP-010 macierzy.
- Najpierw odczyt istniejących BP eksportów StateActorComponent/BPC_StateManager, BP_SirrohCharacter, MoverBase/Player/Ragdoll, aktywny Mover ABP; zweryfikować package hash i sygnaturę Set Local Controlled. Pięć pełnych eksportów (MoverBase/Player/Ragdoll, ABP, BP_SirrohCharacter) z indeksu nie zostało odnalezionych po dokładnej nazwie przez Drive w fazie 1; można odczytać z istniejących zamkniętych lokalnych dowodów dopiero po uzgodnieniu slotu. Nie trzeba generować nowego eksportu, jeśli istniejący jest aktualny.
- Próbki po natywnych etapach Mover (pre-sim/post-finalize), nie tylko tick PC 75ms: timestamp sim/wall dt, role/epoch, key and signed action components, resolved IMC/priorities/modifiers/triggers, actual InputProducer, raw+world MoveInput/type, custom inputs, effective gait enum i źródło, local-controlled cache, actual IsLocallyControlled, walking mode class, resolved speed/accel/MaxSpeedOverride, shared settings, desired/proposed/final velocity, sync position, actual actor/capsule position. Anim: instance, requested/actual gait, active clip/chooser if available, playback rate, RM mode/montage/layered effects, mesh root delta i foot world motion. Collision: actual blocking hits, normals, slide, floor/base, depenetration, plane normal/origin, signed yaw. Ograniczony zapis do prywatnego katalogu; bez zmiany mechaniki. Brak pola oznaczyć N/A, nie zgadywać.

### FIX-001-T1 — reprodukcja i matched baseline
- SP, aktualny Sandbox, długi płaski korytarz z potwierdzoną wolną przestrzenią (dostosowana testowa fixture, nie produkcyjna mapa); trzy gait: jawny walk, domyślny run, sprint, oba kierunki, co najmniej trzy próby. Fizyczne klawisze ustalić z resolved IMC (nie zgadywać). Rozpędzić do plateau, zwykle 3–5 s w zależności od miejsca; próba minimum 1 s ustalonego vX przy pełnym input i bez kontaktu. Przed każdą próbą pełne grounded/ready, brak combat/crouch/backpack/traversal, release input. Nie testować z chwilą spadania po reset.
- Jeżeli baseline v2 dopuszczony i writer isolation rzeczywiście udowodniona, osobny izolowany SP z tym samym Pawn/assetami, równym terenem, matched input/gait i tymi samymi ustawieniami timing/render. Nie otwierać oryginalnego zapisu użytkownika. Jeśli izolacja v2 nie jest możliwa, oznaczyć porównanie BLOCKED, nie omijać bramki; zachować CDO i F2 jako referencje.
- Uchwycić kilka cykli animacji i mierzyć przesuw stopy w fazie kontaktu oraz prędkość kapsuły. Oddzielić chód/bieg/sprint na podstawie stanu, nie wyglądu.

### FIX-001-T2 — jedna zmienna A/B, priorytet H1
- A: nienaprawiony sandbox, zmierzyć cache local-controlled vs rzeczywisty controller, gait w StateManager/animacji i speed override. B: jeżeli cache nieprawidłowy i podpis funkcji zweryfikowany, wyłącznie scoped odświeżenie AST state lifecycle przy OnPossess, AcknowledgePossession i po OnUnPossess; po Super, kontrola rzeczywistego Pawn, world gate, poprawne role, idempotencja. Nie zmieniać speed, animacji ani shared AST. Test A/B na tym samym buildzie z testową flagą lub przypiętych buildach z wyłącznie tym diffem. Ustalić, czy brakujący refresh powoduje nieprawidłowy gait, czy też jest niezależnym kontraktem.
- Jeżeli cache/gait już poprawny, nie wdrażać H1 na ślepo. Dalsze różnicowanie wg pierwszego odchylenia: input/custom gait -> effective override -> desired/proposed -> collision/actual -> anim.
- Jeżeli pełny gait i speed poprawne, a desired/proposed niskie: zmierzyć wpływ settings, producenta i facing; oddzielne A/B bez kopiowania całego v2 adaptera. Jeżeli proposed poprawne, actual wolne, analizować rzeczywiste kontakty i floor. Jeżeli actual poprawne, a visual slip nadmierny, analizować stride/root/motion matching. Każdy fix tylko w ustalonym miejscu, bez arbitralnego mnożnika i bez maskowania błędu.
- Jeżeli konieczna zmiana shared AST/engine/asset, przerwać przed wdrożeniem, uzgodnić zakres z Dyrygentem; DEC-014 wymaga celowanego backupu i rzeczywistej regresji v2.

### FIX-001-T3 — kryteria akceptacji po potwierdzonej naprawie
- SP: jawny gait Walk/Run/Sprint zgodny z efektywnym override; przy pełnym input na płaskiej wolnej przestrzeni median plateau prędkości i rzeczywisty dx/dt w granicach ±5% względem ustalonego kontraktu instancji (proponowana tolerancja diagnostyczna, do zaakceptowania przez Dyrygenta; nie zmieniać jej po wyniku). Jeżeli effective settings zgodne z CDO: 165/375/585 cm/s. Wymagać monotoniczności walk < run < sprint oraz brak regresji w A/D i hamowaniu.
- Animacja: clip/gait i aktualna prędkość spójne; porównanie before/after kilku cykli, brak widocznego truchtania w miejscu w nieblokowanym biegu; pomiar stance foot slip względem v2/matched reference, bez dowolnego absolutnego progu przed ustaleniem baseline.
- SP reset/respawn, W/S, Y constraint ±0.01cm, jump/fall/landing, rzeczywiste zatrzymanie o ścianę; zero drift i bez przechodzenia kapsuły przez przeszkodę. Gdy fix dotyczy lifecycle, test po re-possession, reset oraz po stronie client acknowledgment jest obowiązkowy.
- MP loopback: host + autonomiczny klient, minimum po jednej powtórzonej próbie walk/run/sprint A/D na każdej roli, obserwacja authority/peer, reset/reconnect, brak nieprawidłowej zmiany gait przez serwer i brak dryfu Y. Skala testów celowana; nie powtarzać benchmarków GP-010.
- Zakończyć z realnymi logami i hashami, przed/po source i saves, rollback minimalnego diffu, zachowane oryginalne dowody. Status FIXED wyłącznie po przyczynowym A/B i regresjach. Jeżeli błąd nieodtworzony lub brak wystarczającej telemetrii: PARTIAL/NOT_REPRODUCED, nie fikcyjny PASS.

## 7. Referencje repo (przypięte)

- [v2 PWGPlayerController.cpp](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/ca14293490b0e331a1e52a6b321c9ac983123d85/Source/Sirroh_Reimagineg_v3/Private/PWG/PWGPlayerController.cpp#L68-L77)
- [v2 PWGSidescrollerInputComponent.cpp](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/ca14293490b0e331a1e52a6b321c9ac983123d85/Source/Sirroh_Reimagineg_v3/Private/PWG/PWGSidescrollerInputComponent.cpp#L64-L79)
- [v3 SandboxGameMode.cpp](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/56d06240d8507d093dc557975926aa5048fbbe8c/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp#L326-L364)
- Docs/Stages/GP-010/Tasks/GP-010-F/F2/{Checkpoint.md,TestResults.md,Manifest.json}; C/C2/{Report.md,TestResults.md}; B/B2b/{FinalDelivery.md,Live-Checkpoint-06.md,Live-Checkpoint-08.md}; E/E2/FinalDelivery.md (oddzielna obserwacja użytkownika, brak naprawy).
- Docs/Stages/GP-000/Tasks/GP-000-B/{AST-Contracts.md,Y-Audit.md}; GP-000-X/ExportIndex.md; GP-000-E/RealInput.md.
- Zasady AGENTS.md i CONDUCTORS.md, zwłaszcza DEC-014, §4, §8–9.

## 8. Handoff

STATIC/EVIDENCE VERIFIED_SCOPED. Potwierdzony symptom fizyczny: plateau 165 cm/s na pełnym wejściu X. Najsilniejsza przyczynowa hipoteza: brak refreshu AST StateManager po possession; wymaga zmierzenia i A/B. Parametry instance, gait enum, sprint plateau, root-motion/anim sync i rzeczywista przyczyna NOT_RUN/UNCONFIRMED. Nie było zmian lokalnych ani kodu. GP-010-Progress.md, main i GP-020 nietknięte. Dyrygent: przydzielić niezależny slot po zakończeniu G; autoryzować T0/T1/T2 i celowaną naprawę zależnie od dowodu, bez przesuwania głównego planu.
