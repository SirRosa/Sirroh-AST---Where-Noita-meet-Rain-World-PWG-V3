# GP-060: status integracji jaskini z PWG

Stan o 16:16 CET, 16.12.2026. Gałąź robocza `work/gp-060-clementine`; kod nie jest scalony do `main`.

## Co da się ocenić

| Zakres | Wynik i granica dowodu |
|---|---|
| Kształt | Zaakceptowana przez Pawła sylwetka, seed 3367, 128/10, hash `bad74e9eb43756ef`. Bez rozbudowy zakresu, podmiany geometrii czy łaty lądowiska. |
| Natywna kolizja | `da516016`: w Unreal zachowana kolizja pod wejściem (341 odcinków, bez podniesienia limitu 512), start postaci na podłożu i zgodność obrazu z polem. |
| Ręczne przejście | `a80afdb4`, sesja `GP060-ManualCave-3367-128-192039f2`: realny ruch gracza, zejście >8 m, postój i ruch w obu kierunkach na dole. Nie potwierdzono powrotu. Próba solo nie włączała istniejących chwytów AST. Kucnięcie 86→60 cm wywołało `GP020D32_STANCE_UNALIGNED` i zamknięcie gry przez silnik, choć zewnętrzny program odczytał 0. Zapisów nie zmieniono. Nie oznaczać jako odbioru rozgrywki. |
| Wspólne źródło terenu | `0445e667`: istniejące host i klient 040 otrzymują tę samą procedurę wyboru danych terenu; brak drugiego właściciela fizyki, animacji lub replikacji. Pierwsze otwarcie pary dało gotowe mapowania wejścia, ale **nie aktywowało terenu** przed natywną kontrolą bez zapisu. |
| Chwyty i zmiany terenu poza Unreal | `b4f49cef`, `682baa4d`: niezależnie przygotowane pola zgadzają się. Istniejące zapytanie o geometrię zwraca 59 zgodnych kandydatów na wypukłe krawędzie pod ziemią. Kodek zapisu 050 przenosi zmianę jednej komórki; odrzuca zły seed i uszkodzony rekord. To nie jest rzeczywisty chwyt ani zapis/odczyt sesji w grze. |
| Para po poprawce rozruchu | `682baa4d`: wspólny build skompilowany; istniejąca natywna próba no-save jest użyta również dla pary 060. Logi obu ról potwierdziły kontrolę bez zapisu. F9 rzeczywiście wykonano na hoście; silnik odmówił przed publikacją. Domyślna scena MP wskazywała stary wzorzec, więc launcher został ustawiony na wspólny renderer z generowaną geometrią. Próba nie zaliczyła chwytów. |

## Foundation First (DEC-060-004)

- Kolejność: mechaniki AST na zatwierdzonej geometrii, kucanie, żywe dane krawędzi i sesja Pawła. Potem destrukcja, synchronizacja, trwałość w przyjętym zakresie 050. Bez dodatkowych zmian geometrii.
- W sesji `ae86d17b` silnik opublikował zatwierdzony teren, ale odrzucił stare pozycje startowe. W `1fab072d` postacie pojawiły się we właściwych miejscach, ale stary reset odmówił. W `36d551ce` instancja odtworzyła prawdziwą postać AST z oczekiwanym położeniem; kolejna kontrola w panelu porównała ją z dawnym startem. Próby zamknięto, nie oznaczono jako rozgrywki.
- `d2e4af5d`: rzeczywisty build Unreal Developer (133 s), sześć zmienionych plików lokalnych zgodnych z commitem. Samotna sesja bez zapisu używa dotychczasowego rozmiaru kapsuły w kroku fizyki terenu. Nie jest to jeszcze potwierdzenie kucania w grze, pod przeszkodą ani w MP.
- Dalsza poprawka sprawdza **rzeczywisty** transform względem tego samego wyliczonego startu w całej transakcji. Stara scena i przywracanie z zapisu nie zmieniają ścieżki; nie pomijamy kolizji, tożsamości ani gotowości. Do sprawdzenia na parze.

- Próba solo `bb1b7575`: natywne `C` rzeczywiście zmieniło 86→60 cm i zachowało położenie stóp. Następna klatka odebrała natywny stan pozycji, ale oczekiwała potwierdzenia sieciowego, którego tryb solo celowo nie produkuje. Gra zażądała wyjścia 43, bez zmiany zapisów. Zmiana zapisuje wyłącznie dowód z autentycznej poprzedniej klatki lokalnej w bieżącym właścicielu postaci, a nie fikcyjne potwierdzenie MP. Nieuzasadniona zmiana nadal jest odrzucana.

## Pierwszy natywny wynik pary AST — 15:37

- Build `4a54a786`, sesja `GP060-PairedFoundation-3367-7f2f1b5c`. Potwierdzone oba no-save, zgodny hash jaskini 3367, 341 odcinków, ten sam widok pola i rzeczywiste podparcie postaci. Host odebrał instalację TX1 o 15:37:05.023, klient potwierdził natywne wyrównanie klatki o 15:37:06.077 i wykonał własne klatki rozgrywki. Termin od uruchomienia pola: 346.7 s. Oryginalne zapisy niezmienione.
- Katalog AST odczytany przez rzeczywiste silnikowe komponenty: 12 definicji na postać, 24/24 identyczne wpisy po obu stronach. To dowód katalogu i gotowości wspólnej ścieżki, nie dowód ręcznego łapania konkretnej krawędzi. W tym celu następna próba odczyta kandydatów z aktywnego pola autorytetu i sprawdzi, czy przypisano im rzeczywiste krawędzie fizyki.
- Do P1 dopisano czas dojścia klienta do pierwszej możliwej rozgrywki. `c63f112c` zbudowany, stosuje już istniejącą kompresję po dokładnej zgodności opt-in i wersji danych; nadal bez zmiany limitów lub walidacji. Pomiar tej wersji w parze jeszcze otwarty.

## Kucanie solo — usunięto zgłoszony crash

Build `c63f112c`, sesja `GP060-ManualCave-3367-128-08c2a6ab`, ta sama jaskinia. Rzeczywiste C: 86→60 cm (klatka 990), kolejne C: 60→86 cm (1632), zero ruchu stóp na podporze (środek z95.993→69.993→95.993). Silnik kontynuował normalną symulację. Zamknięcie Esc, wynik `engineFault=false`, oryginalne zapisy bez zmian. Nie oznacza odbioru kucania w MP ani pod niskim sklepieniem.

## Potwierdzone ładowanie i rzeczywiste krawędzie na parze

- Build `eed58ef5`, sesja `GP060-PairedFoundation-3367-e13aab3e`: ten sam seed, odcinki i hash. Od aktywacji pola do rzeczywistego wyrównania klienta 44,0 s zamiast 346,7 s (prawie 8×); mediana archiwów NP9 5 444 zamiast 14 389 bajtów. Wczytanie oryginalnego procesu silnika jest osobnym kosztem. Nie ekstrapolować z wycinka na cały świat.
- Na aktywnym polu natywny odczyt AST wykazał 59 punktów na rzeczywistych, związanych krawędziach terenowych pod ziemią (TX1); obie role zachowały te same 24 definicje animacji. Nie wywołano wspinania.
- Nagranie ruchu ani odbiór grywalności nie były częścią próby. Naciśnięcie C **po** zgodnym starcie ujawniło osobny błąd MP: natywna kapsuła zmieniła się 86→60 cm, lecz stała deklaracja uczestnika nadal oczekiwała 86 cm. Silnik wybrał ochronne zamknięcie (kod 43, próba FAIL dla kucania MP). Tryb solo zaliczony osobno. Nie wyłączono walidacji ani nie oznaczono połączonej sesji jako bezwarunkowo stabilnej.
- Ręczne sterowanie opcjonalnie używa istniejącej kamery śledzącej i Esc także w parze, po potwierdzeniu gotowości. Bez automatycznego limitu dla gracza. To przygotowanie do wskazanego przez Pawła zakresu, nie obejście błędu MP.

## Próba destrukcji i ograniczenie zapisu

- `c706b927`, ten sam native MP build `eed58ef5` z istniejącym narzędziem GP-050: prawdziwe F10 na dokładnym brzegu komórki odrzucone przez supercover (kontakt z sąsiednią pełną komórką). Po realnym drobnym ruchu, zwykłe F10 przyjęte przez niezmienioną ścieżkę: gracz 256, TX1, komórka 88,0 w sekcji -1,0. Walidacja właściciela, widoczności i pola rzeczywiście działa. Nie opublikowano mutacji, bo bez zapisu normalny produkt nie zatwierdza transakcji; wynik przyjęcia nie jest TX2 ani restartem.
- Następne podłączenie świeżego, proceduralnego pola do **istniejącej** autoryzacji Developer i natywnego F5. Te same piny receptury, rzeczywiste uprawnienie sesji, odbiór zapisu w dozwolonej lokalizacji; żadne nowe obejście, usługa ani przeniesienie zwykłych zapisów. Brak wyniku uruchomienia trwałego produktu, powrotu do świata po restarcie i R4.
- Bazowy CP233/816c0995 odrzucał zmianę kapsuły w każdym aktywnym `Joint`; błąd MP C nie jest nową regresją geometrii 060. Osobnego rozszerzenia protokołu postawy MP nie oznaczono jako dostarczonego.

## Techniczna wspinaczka i działające wskazanie cell

Paweł 15:59 zezwolił na techniczne testy wspinaczki; końcowa ocena pozostaje ręczna. `8976966b`: partner z przodu fizycznie zablokował trasę hosta przed uskokiem (322 natywne klatki kontaktu), bez ważnego testu docelowej krawędzi. `a7fa4e53`, `021b0f78`: klient przebył ziemię od x=-220 do x=639, zawrócił w locie i zszedł 8,5 m. Oryginalny składnik AST zapisał na kliencie wejście air=1; serwer nie zarejestrował sprawdzenia chwytu tej postaci. Brak potwierdzonego chwytu, animacji lub wyjścia z jaskini. Następna porównawcza próba prowadzi tego samego docelowego gracza technicznego od przedniego, prawidłowego startu przez lokalnego hosta, nie zmieniając terenu ani kolizji.

W `a7fa4e53` prawdziwe F10 już z postoju x=-400 przyjęte w komórce (-1,0)/88,0 bez omijania supercover (tylko precyzyjniejszy punkt wewnątrz komórki). Tryb bez zapisu nie opublikował TX2; nie oznaczać jako trwała destrukcja. Normalny Developer + F5 dla tej receptury zbudowany (`a1a333db`), bez wykonania trwałej próby; dostępne narzędzie wydawania uprawnień jest w tym katalogu wyłącznie weryfikatorem testowym, nie potwierdzonym operatorem sesji.

W ręcznym trybie potwierdzone gotowość obu kamer po publikacji oraz bezpieczne Esc (`4b435c18`, widok obu stron, kod 0, oryginalne zapisy bez zmian). Nie uruchomiono tej próby za Pawła i nie zaliczono końcowej oceny.

## Potwierdzony chwyt i zwis hosta

Build `c03e1065` (29.40 s), prawdziwy Unreal MP `f2a9b646`. Zwykłe sterowanie z rzeczywistej przedniej pozycji hosta na niezmienionym seedzie 3367. Autorytet wybrał generowaną krawędź x=910 cm, z=-570 cm. W sekwencji 2 fizyka osiągnęła i utrzymała zwis (faza 1; od klatek 3765 do 3945 stała pozycja x=952.321 cm, z=-637.860 cm, błąd około 0.34 cm). Host i klient odtworzyli tę samą fazę animacji z aktywnym IK. Inne próby chwytu w tej sesji odpadły; nie zaliczamy niezawodności wszystkich chwytów. Pełne podciągnięcie, zwykła gra klienta jako chwytającego i wizualna ocena Pawła nadal otwarte. Wrapper po zamknięciu 0, bez błędu silnika i bez zmiany zapisów użytkownika.

## Jak zweryfikować

- Porównanie gałęzi z `main`: przede wszystkim `G6TerrainSource.h`, użycie w `Runtime32.inl` i dokładny zakres decyzji w `J3ScaledFixtureUE.h`. Bez zmiany opcji zwykłe 040/050 działa po starej ścieżce.
- Kod do odtworzenia: `Tools/GP-060/GuidedFoundationContractProbe.cpp` (C++20 i katalog Public wtyczki) oraz `Tools/GP-060/PairedFoundationProbe.py` (natywny Unreal, wyłącznie lokalny host i klient). Natywny test: odczytać potwierdzenia obu ról, aktywować teren na hoście i wymagać zgodnego pola/obrazu oraz rzeczywistych wpisów katalogu AST. Nie uruchamiać prób wspinania zamiast Pawła.
- Dowody natywne: `UE.log` obu ról, nazwa sesji zapisana przez launcher i `result.json`. Nie wystarczy wyjście procesu 0, otwarte okno ani brak czerwonego komunikatu. Nie publikować prywatnych danych logowania.

## Otwarte do faktycznego odbioru

1. Obie strony przyjmują dokładnie ten sam teren i istniejące mechaniki AST. Faktyczną grywalność i wspinaczkę ocenia Paweł.
2. Poprawić kucanie na wspólnej ścieżce fizyki, bez wyłączania kontroli postawy.
3. Natywna mutacja i zapis/odczyt jaskini w dotychczasowym formacie. Ponowne dołączanie odłożone do 070 nie jest zaliczone przez te próby.

### 16:45 CET — multiplayer client catch isolated to missing input at authority

Native run `GP060-PairedFoundation-3367-04564edf` (source `14bd0f44c46d7cefc282d630776443af98b2510f`, Development build 87.80 s): client produced genuine `GP040_AST_MOVER_INPUT air=1`; host handled player 257 with direction, airborne state and otherwise eligible ownership. Twelve bounded authority samples, including the turn toward the ledge, lacked the entire AST command (`present=0`), not just an inactive flag. No positive air command, catch request or catch for player 257. This isolates what is missing at authority, not the exact stage that removes it. Seed/hash and both catalogues matched; session ended normally and protected saves were unchanged. No new geometry test.

A second build adds a bounded, opt-in observation in the existing serializer (same two wire bits, unchanged gameplay). It distinguishes no serialization, serialization without receiver, and receipt followed by removal before catch dispatch. Hang-to-mantle and MP crouch still open.

### 16:52 CET — remote wire observation and native mantle integration

Run `c0896ee4` at `9fe1c716b4a8235e8d227c8ae986d27450af968d` (build 20.72 s) reproduced the missing remote input. The client producer logged a positive real air check, but no positive write appeared in the existing command serializer on the client and no positive read appeared on the host. Twelve server samples again lacked the entry while accepting native movement. Both views/owners valid, original saves unchanged, both windows closed. Do not retry the same route as a transport diagnostic. Next transport check is producer order/final NP input content after every producer; do not make a substitute RPC or alter authority. Independent candidate wires the old AST mantle into the bounded GP060 Developer no-save profile without placing the old artificial ledge. Real contact, admitted look-up, landing clearance, validated animation and owner acknowledgement are unchanged. Manifest/compilation do not count as a full climb.

### 17:00 CET — true mantle command reaches authority; tested step cannot be used as-is

Run `f745295e` on source `5747e6b65c6831ca8d8cc705ee0ea51d839f75cb` (Unreal Development 80.97 s). Same seed/hash, both views and 16 original AST definitions per player on both sides. Host held x910,z-570 and native `GP040_AST_BPC_HANG`/`GP040_HANG_REQUEST` were observed; authority refused landing, no admitted offer or completed mantle. No engine fault, original saves unchanged. Exact bound-field read of the accepted terrain linked this ledge to the adjacent contour break x900: only 10 cm of level top, not a 60–150 cm verified shelf; no geometry changed. The same check identified six candidate corners on three wider shelves (-430/-340, -150/-30, 30/100). Reachable physical route and actual landing still unproven for these. This is not a blanket claim that all generated ledges fail.

Live trace also showed one Space press dispatching the native hang request twice in adjacent simulation substeps of an engine frame. Narrow integrated-profile correction deduplicates the actual key edge, preserving the original fixture and all clearance/owner checks. Client command serialization, multiplayer crouch, live destruction and restart still open.

Development build of the one-press correction succeeded in 94.79 s (`fe6357a17bd1ade1023748425d7db7ad249ae047`); no new runtime claim for that exact build. A cross-section of the same installed procedural field confirmed that the approach below the west shelf is **unknown/unloaded** for the relevant capsule, while the two central wide shelf groups are above only shallow 10–30 cm relief at sampled approach positions. Do not send automation off the known field or reuse the rejected 10 cm bottom shelf as a mantle acceptance route. Preserve the existing native pathway and next pick a fully loaded valid approach; remote client input remains a separate transport problem.

### 17:14 CET — AP command is lost before network serialization

Live a9cf1f96 on `c932ff1a69b18b8305c42b93d9a34ffc26fd7d23` (Development build 20.60 s): authentic producer sets air=1, but the AP's final native `GenerateMove` receives movement and no AST struct in eight samples. Two producers at runtime: AST adapter index zero. Neutral AST type serializes successfully from host and reads on client, so the existing codec can carry it. Native movement and both world views remained aligned; original saves unchanged. Candidate: on the exact GP060 integrated no-save profile, place our existing AP input extension last before input production. Preserve other producers, their relative order, bit layout, original BP and engine, original BPC/identity/authority/landing gates. Do not count as a fix until the real AP output reaches live authority.

### 17:20 CET — client input now reaches native host authority

Run `4af82757`, build `28a6b6150f1a1676dc7eecfc41ce2a6f1982945c` (Development 91.07 s): AP order 0→1 with both producers intact. Actual positive AirCheck written by client and decoded by host, then >50 native `GP040_AST_AUTH_INPUT player=257 local=0` with actual direction. No authorized catch on this route. The previous automated Space burst took the pawn to an edge with incomplete field (`x≈1308`); host refused `field`, then controlled `dynamic_resolve_failed` exit43, wrapper4. Original saves unchanged, both windows closed. Do not treat this as successful gameplay. Next route only changes technical input, removes the extra jump, brakes earlier and caps the excursion well inside the previously accepted field. The production terrain, solver and authority are unchanged.

### 17:25 CET — client's authentic catch starts and is visible on both sides

Bounded run `b69a78f1`, source `55dc3d38734a82280392e028edd369afeabbdcac` (Development 37.19 s): actual host-native selector accepted client 257 on generated anchor (550,-130), sequence 1. Both host and the controlling client presented the actual clip at native tick 3089, phase 0, weight 1, IK valid. The body entered at x651.702, z-189.837 with vx154.296/vz−532.868 cm/s. Authority cancelled at tick 3099, reason `step_or_clearance`; this is not a held grab or full climb. One focused technical comparison brakes earlier using existing authored A/D input and unchanged no-jump/edge limits. Do not waive clearance or platform limits.

### 17:30 CET — earlier brake did not restore hold; test actual start delay instead

Run `029c39ed` (`72d739398df245d50917b334d846107634726652`, Development 30.70 s): same fully loaded target (550,-130); the earlier turn at x490 reduced horizontal arrival speed from 154 to 111 cm/s but falling speed at the scheduled start was −580 cm/s. Native catch animation on both sides, authority abort at tick2769 (`step_or_clearance`), no held phase. Wrapper0 with protected saves unchanged. Rather than retune the same approach, compare 6 versus 12 simulation ticks from accepted offer to start on the exact local opt-in profile. The native definition, exact ACK, validation, owner binding and clearance still apply, and default remains 12. This is a local experiment, not evidence about internet latency or a production default.

### 17:37 CET — shorter local lead extended approach but did not solve clearance

`24677a4a`, source `fab79a532e6c1e0df8f2d1694980524375f89430` (Development 86.68 s), real AP offer player 257 tick2804→2810 exactly six ticks. Original catch authority and ACK gates passed, montage seen on both sides. At start falling velocity was −482 cm/s; by tick2820 the existing motor brought it to −195 cm/s, but the motion aborted tick2828 with `step_or_clearance` before phase 1. This was an 18-tick approach versus 3 ticks in 029c39ed, not a held grab. Normal lead remains unchanged; do not make six ticks a default or repeat this approach. Next tackle actual sustained clearance in a complete loaded region and the still-open MP stance; do not wait on polish or edit approved geometry. Client input/selection/initial visual are confirmed, host earlier held evidence unchanged. Baseline user playability test not marked ready or accepted.

### DEC-060-005, 17:44 CET — complete the playable valley first

Direct priority from Paweł: complete the approved Gnijące Doliny terrain, reuse GP-030–050 and G4, do not tune movement to incomplete geometry or require full MP for first gameplay. Draft multiplayer stance adapter deferred locally and removed from the candidate sources; no C17 or live MP rerun. The approved seed/profile/fingerprint remain 3367/128/10/bad74e9eb43756ef. Existing active set exposed 341 runs across three owners. The alternate east owner (1,-1) contains 147 already generated runs; together the four owners prepare at 488 within the unchanged 512 cap. The west-both/deep alternatives exceeded the existing budget. Technical standalone `PWGv3GP060EastOwners` uses the ordinary existing material/contour owner and refuses partial fallback; does not change generator or normal launch.

Reusing the G4 exact-capsule sweeps on these four owners: the previous curved-air path to the native interior floor remains covered. The independent return query starting from the verified floor sampled 99 supported centers, reached 12 via step and 18 via step/optimistic jump; no return to surface found in the sampled graph. This is coverage/geometry evidence, not playable completion, and excludes unsupported locomotion as proof. Next independently verify real standalone publication and find a valid route on admitted geometry before any limited repair; preserve art/shape decision for Paweł.

### 17:58 CET — expanded field verified in the game; playable area not ready

Exact source `9f89c2c26d608793243608f40f38f84fc9a93dba`; project Development build succeeded in 137.48 s. Solo Developer no-save `c993d5f1`, existing normal-input walk fixture: real renderer viewport observed 1280×720 and spawn supported, field `bad74e9eb43756ef`, 4 owners / 488 runs. The pawn moved from x=-400 to -969.55 on the first leg; after leaving loaded support it fell to z=-9525.77 cm (native frame 438); D32's ownership gate stopped the attempt at frame 444, diagnostic status 43, irrespective of Windows process exit 0. No protected saves changed. Verdict: publication/viewport PASS; continuous playable area FAIL; return/native parkour NOT_RUN. Do not mask the abort or tune the pawn for this gap. Logs and launch pin retained under Saved/ChatGPT/PWGv3/GP-010/GP060-DEC005-EastWalk-3367-128-c993d5f1.

Exact connected-air analysis from the G4 interior landing isolated two genuine omissions: (-1,-1) west aspect, (0,-2) central deep (71 and 113 open boundary cells respectively). Exact per-owner contour work in the canonical field: existing 488; west lower +355; central deep +334. This immediate footprint alone is 6 owners / 1177 runs, above the old static 4-owner/512-contour envelope; whether the basin needs farther owners is a separate check. This census is topology evidence, not navigation proof. Preserve the approved mask, strict ownership, normal execution, and the original AST systems. Seek a bounded route/publication strategy before another live run; do not check earlier-stage crouch or MP as a substitute.

### Exact signed boundaries, 18:02 CET

Optimized MSVC 14.44 reproduced a wrong quotient at exact negative 128-cell boundaries using the old canonical address helper: −256→owner −3/local 0 and −128→owner −2/local 0. The unsigned low-bit remainder plus exact division maps them to −2/0 and −1/0, also preserving signed extrema. Confirmed in a single-file MSVC reproduction and 163840 optimized integer cases; added `PWGv3.GP060.SignedChunkBoundary` for direct, adjacent and extreme address cases. With the corrected helper, the approved procedural fingerprint and four-owner 488-run count remain identical. This is not a fix for omitted sectors: even an 8-owner hypothesis leaves two real lower basin openings. No coordinate redefinition, collision loosening, change to AST, increase of shared caps, or playability claim.

### Bounded G4 clearance at full basin scale, 18:08 CET

Signed seam fix verified in a Development build (146.69 s) and the dedicated UE automation test `PWGv3.GP060.SignedChunkBoundary` (Success). The complete connected underground footprint on seed 3367 takes 10 owners and 2512 canonical contours. All ten were admitted individually with original owner caps, and canonical FieldStore composition with matching halo/material hashes produced exactly 2512 contours in a portable offline probe; not a native physics publication or a new runtime budget.

G4 returned unavailable for the interior standing point because it previously counted every contour in the entire field toward a local 1024-edge limit. Added an exact search-local clearance view: include closed-box intersecting edges, leave original coverage/interior authority intact, retain the 1024-edge cap locally and fail on missing coverage. Existing small fixture inputs use the unchanged path. Added `PWGv3.GP060.LocalSpawnBudget` to cover distant edges, real descent, absence of ownership, and an over-budget local query.

On the exact composed field, the fixed local query restores the supported interior landing at x 930, z -713.95 cm. The original curved geometric descent remains; 408 sampled stands, 18 reachable with walk+jump from the interior start, 10 successful jump arcs, no sampled path to the surface and zero local query budget failures. Native AST climb return, full playable scene and multiplayer are still NOT_RUN or unaccepted. Next: use current native AST capabilities to assess an actual return and keep the exact world while selecting a supported publication profile. Do not mask partial coverage, weaken collision/ownership guards, or add a new 070 scheduler.

### 18:30 CET — exact complete basin genuinely displayed and moving solo

Source `31e871221b986d10f38b3ee8b3e67b8d25e5ab38`; target only explicit Developer/no-save standalone seed 3367, 128/10, field `bad74e9eb43756ef`. Admitted owner set 10, halo/residents 28, canonical native contours 2512. The ordinary 4/512 field and 2048 physical records, multiplayer wire and save authorization are unchanged. Existing styled pixels are byte-identical per owner to original rasterization (163840 texels, 655360 bytes, within previous pixel cap), exact view still needs real viewport observation. Native local post-step proof checks exact records, clock and real local pawn; no replica packet or substitute frame.

Evidence `a1eb160a`: all ten owners, real 1280×720 viewport receipt, ordinary input carries the capsule from x−400 to a grounded stop at x−955 / z12.578 cm, with no physics ownership error. This previously failed as a fall into unloaded terrain. Rightward return reported no expected motion from that stop, not an accepted walk round trip (protected saves unchanged). Native geometry installation PASS; west forward movement PASS; return FAIL/needs appropriate original AST; not a playable release. Current measured ~29 simulation frames/s during the fixture; no performance acceptance. On exact full G4, 408 supported samples and 6910 walk/jump candidate edges; no sampled roofed gallery that can be reached and returned to the original spawn by walking/jumping alone. Native authored traversal remains material, not optional. Next actual proof `4b814712` tests the approved central descent and records costs. Do not edit the approved mask or substitute new climbing.

### 18:37 CET — descent on the full basin, measured cost, original AST query

Native solo entrance runs `4b814712` and `810f65d0` showed normal controlled descent and a stable actual underground stop at x 1050.17 and 1076.24, respectively, both z -694.01 cm, with zero velocity. First run was in contact with canonical native support 1899 (13.08 Ns, 2 points); the declared scripted destination x930 was still missed and its result is FAIL, not reclassified or retargeted. Re-running G4 from the actual lower support still found no sampled walk/jump route to the surface. It does not answer authored climbing.

`de3c12dfa8fb82e81889142dcb46e21fe07f8838`: for the exact local basin, keep the current physical support contact diagnostic rather than testing all 2512 static contour pairs on all four microsteps. It is not a collider, locomotion, ownership or action change. Same controlled entrance, seed, field, renderer/readback and protected saves. Measured domain-step median/p95/max **32.710/34.239/55.522 ms** over 809 steps → **1.096/2.416/51.663 ms** over 916 steps. Scope is solver-domain timing, not a render FPS guarantee; rare spike still exists.

`03572fc1ee225154cf96862258de23d021c991d9`: standalone opt-in projects the same complete canonical contour into the existing AST query-only collision channel, with existing game-world cooking and no changes to movement or owner/saves. Native proof `76c5b12a`: 2512 runs, one cooked trimesh, component and world line traces hit the **exact** component with 0 cm error, real viewport/standing and clean exit, protected saves unchanged. This tests query plumbing, not original AST selection, mantle, return, destruction or final player acceptance. Existing authored producer is still gated to the networked J3 profile. The next local technical step is the original AST capability/selection on the actual landing, with a separate legitimate solo owner check and the original movement/clearance contracts. No fabricated ACK, new movement or new geometry. All builds above are on work/gp-060-clementine; main unchanged.

### 18:57 CET — the original grip actually holds in standalone

- `7804ff474b8b0ed6af31f5e73ea92eddd334e3d8`: actual solo AST catalogue contains 16 real definitions. Once the redundant ordinary whole-field bound was replaced only for the verified local projection, native sample `5bdd3844` found the authentic Free grip (type 95) twice at the same lip (x550, z−130, native support 1736). The original query/clearance budget remains 512 local contours, using exact canonical owner ordinals, live frame stamps and no change to rendering or physical geometry. Bottom (x1076.43, z−694.01) had no immediate air ledge from that stand; jumping and other parkour there were not tested.
- `3f0417b669b33e6365ecbd38c845c15cb1ad068f`: native local run `8ff94abb` accepted genuine original Blueprint/NP air intent from ordinary A/D input, started original airborne catch at tick473 and reached the attached motor at tick498. Matching authored montage was displayed; the physically held capsule settled at x602.32/z−207.86 with ~0.34 cm error, retained over four seconds. Protected saves unchanged. Its actual Space press entered the original HangUp path at tick499 but correctly refused the terminal landing. No shallow shelf return or deep exit is claimed.
- Targeted G4 terminal recheck used the same field fingerprint and measured AST capsule. The caught lip has 30 cm of top before higher stone; actual Free terminal needs about 73.77 cm, and its capsule sweep at (506.23,−43.98) is blocked. Neighboring x470/z−110 fails grip capsule clearance. Zero geometrically admissible simple HangUp endpoints under the existing measurements in the sampled bounded area; this is not an exhaustive search over all authored hops, vertical runs and returns. Do not silently flatten geometry or change the authored motion. Initial surface support and ordinary descent continue to work.
- Separate backlog for loading: in controlled native sample `5bdd3844`, game mode selection to first confirmed viewport took 29.50 s; the interval from scene-isolated marker to initial canonical field publication was only 0.289 s, with query-collision construction 25.8 ms. Do not confuse initial asset/scene work with terrain publication or solver timings.

### 19:09 CET — one real cut of the complete basin, solo no-save

Source `6db07b2b0d425619c713faede9ffda031177b8d1`, actual case `4ebd06b8`. Original F10 cut 18 canonical solid cells under the live pawn (actual top span −430 to −340 cm). Existing terrain owner advanced to Tx2, the trace-only AST collision was rebuilt, and the 1280×720 viewport independently observed Tx2. Old physical support 1291 was retired; native support 3706 caught the player at z75.998 instead of z95.993 (19.995 cm lower). Original saves were byte-identical and the owned process closed cleanly. The baseline seed/fingerprint did not change. Scoped proof of a real cut, not persistence, broad tooling, effects on attached grips, multiplayer, or completion of GP-060. The original grip can hold, but a usable ascent and player acceptance remain open.
