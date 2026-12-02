# GP-040 — raport Astry do przekazania wykonawcom
Data: 2026-12-02. Stan: **etap NIEZAMKNIĘTY; dostarczony i częściowo zweryfikowany kod integracyjny**.

## Najważniejsze
Kod znajduje się w osobnym checkoutcie `<LOCAL_GP040_WORKTREE>`, gałąź `work/gp-040-astra`.
**Najnowszy lokalny commit kodu: a4e3ff0abde88d5cbe054d5e79adabb6713582f2. Nie został wysłany na GitHub.**
Ostatni opublikowany commit: `98d7965e5821a6a2711d07148cf16214d30085bb`; wcześniejszy checkpoint `3a4ffbfcfdbde664e839ff389805f750ec3685d3`.
Raport i pakiet lokalny powstają na wyraźne polecenie użytkownika zamiast kosztownych operacji konektora. Brak publikacji nie oznacza utraty kodu: jest lokalny commit, patch i bundle.

**Nie można uczciwie przekazać tego jako „pozostały tylko testy”.** Nadal nie ma kompletnego podłączenia do rzeczywistej selekcji, inputu, trybów i wszystkich konsumentów AST ani transportu stanu akcji w istniejącym właścicielu domeny. Nie ingerowano w aktywne implementacje GP020/030.

## Dostarczony kod i zastosowanie
Ścieżki poniżej względem `Plugins/AST_PWGv3/Source/AST_PWGv3/`:

| Element | Stan i kontrakt |
|---|---|
| Public/Traversal/TargetTicket.h | Wcześniejszy ticket; dodany znormalizowany parametr punktu cechy. Tożsamość cechy i parametr są odrębne. Nie zmieniono protokołu sieciowego. |
| Public/Traversal/FeatureProvider.h | Niemutowalny bounded indeks Terrain/Body/POI, coverage, profile, exact tick/receipt. Niepełny query nie jest NoTarget. Usunięcie stwierdzane wyłącznie na podstawie tombstone/kompletnej inwentaryzacji ownera; zmiana bundle oznacza Stale. |
| Public/Traversal/FieldTraversalView.h | Rzeczywisty adapter istniejących GP030 Snapshot/ConsumerA1, bez kopii kanonicznego świata. Retencja root, floor-addressing, pełne halo, ograniczone kontury/odczyty materiałów, material capabilities jako konserwatywne przecięcie wzdłuż run. Wymaga jawnego callbacku istniejącego gameplay admission i mapy materiał->zdolności. |
| Public/Traversal/CapsuleClearance.h | Sweep pionowej kapsuły po odcinkach, także przeszkoda pomiędzy wolnymi endpointami. Dla krzywej caller musi podać potwierdzony błąd aproksymacji; radius jest o niego powiększony. Sprawdza wnętrze solidu i kompletność coverage. |
| Public/Traversal/TraversalDrive.h | Komenda Free/Supported/Grip i obliczenie impulsu z efektywnej masy2x2, ograniczonej siły/budżetu oraz dopuszczalnego błędu chwytu. Nie zmienia transformów, nie tworzy solvera. Właściciel fizyki stosuje reakcję na podporę i odejmuje budżet między substepami. |
| Public/Traversal/ActionRuntime.h | Replayable stan akcji i transakcja kroku: capture chooser result, walidacja ticketu, root intent, drive. Brak danych zawiesza dalszy ruch do korekty/resync. Jawny no-motion seek; skoki sekcji/loop bez jawnego kontraktu nie gubią cicho root motion. |
| NativeRootMotion.h + Private/Traversal/NativeRootMotion.cpp | Wywołuje rzeczywisty evaluator Mover przez historyczny seam. Kontroluje zgodność modifiera i wymagane cele. UScriptStruct/FStructOnScope rozwiązuje brak eksportu konstruktora/vtable SimDriven bez patchowania UE. |
| NativeMontagePresentation.h/.cpp | Własna konkretna instancja montażu w native AnimInstance, pauzowana i sterowana finalnym snapshotem. Nie używa Montage_Play/Stop, native notify dispatch ani root-motion extraction. Chroni cudzy slot i ID; obsługuje korektę, generację, teardown. |
| NativeActionAdapter.h/.cpp | Łączy action transaction z natywnym root evaluator oraz finalną publikacją montage/warp/IK. Brak automatycznego attach do Pawna; to jawny punkt integracji. |
| HistoricalWarp.h | Clock ma dodatkowe DomainStepSeconds. NativeRootMotion odzyskuje displacement z Mover velocity i dzieli przez rzeczywisty krok domeny. **16 ms nie jest 1/60 s.** |
| NativeWarpTargets.h/.cpp | Dodany ResetOwned do synchronicznego unieważnienia konkretnej lease bez wymyślania następnego serialu podczas cleanup. |

## Wykonane sprawdzenia — dokładny zakres
Na kodzie a4e3ff0abde88d5cbe054d5e79adabb6713582f2, Windows/MSVC14.44, ostrzeżenia portable jako błędy:
- `Tools/GP-040/RuntimeTests.cpp`: **41 kontroli PASS**. Drive/budżet, grip loss, registry/query, sweep/interior, rollback/action suspension.
- `Tools/GP-040/FieldAdapterTests.cpp`: **35 kontroli PASS**. Rzeczywisty GP030 field fixture, ujemne współrzędne/seam, brak ownera/coverage, uprawnienia materiałowe i budget. Zależność przypięta do `fa3f40ec7bab8ee9200e014634b6b08ac270903f`; nie użyto ruchomego main.
- `Tools/GP-040/TicketTests.cpp`: **45 kontroli PASS** po zmianie Ref.
- Native adaptery: **kompilacja i linkowanie UE5.8.1 PASS** w małym izolowanym projekcie kompilacyjnym. Końcowy log `.local-build/native-build07.log`; wcześniejszy build03 obejmuje pozostałe adaptery. Nie jest to build pełnego projektu z aktualnym GP020/030.
- UE automation `PWGv3.GP040.OwnedPoseLifecycle`: **1/1 PASS**, `.local-build/pose-report03/index.json`, log `.local-build/pose-test03.log`. Synthetic skeleton/montage; tworzenie, brak niezależnego czasu, root motion disabled, explicit weight, correction, obcy slot, release, reinit. **Nie jest dowodem wizualnej jakości AST ani gameplay/MP.**
- Test headless zwrócił exit0 także w poprzednich FAIL: wynik weryfikowano z JSON/logów, nie z samego procesu.

Rozwiązane problemy podczas weryfikacji:
1. Linker: HasValidSlotSetup i OnStart_Async nie są eksportowane. Walidacja slotów korzysta z publicznych danych/API; konstrukcja evaluatora przez engine-owned struct ops.
2. Test-fixture montażu początkowo dublował DefaultSlot, który tworzy konstruktor UE. Kontrola własności poprawnie odmówiła. Fixture poprawiony; zachowane logi prób01/02 FAIL i03 PASS.
3. Native fixture używa własnego transient pakietu /Temp/GP040OwnedPoseTest z długością cooked. Żaden asset nie jest zapisywany. Nie przenosić tej konstrukcji do produkcyjnego wyboru montażu.

Starsze dowody: source2b8c9b5adb04f42f486dc3892bee4a505cbc27a6 miał3/3 testy UE helperów; sourcebcb99a100b4d4f8137dade4bce278515c8fa5864 miał45+35 portable/OS. Nie rozszerzać tych historycznych wyników na dzisiejszy pełny runtime.

## Pozostałe zadania do realnego domknięcia040
1. **Native selekcja AST i konsumenci — praca040, nie zadanie Testera.** Wydzielić selekcję Find Air Montage przed efektami, zachować chooser/PoseSearch i capture wybranego assetu/rewizji/phase/time. Oryginał ma także Set_InteractionTransform, actor/spline, zapisy zmiennych i RPC. Samo odcięcie ostatniego RPC nie wystarcza. Przenieść odczyty Actor/Spline do value provider dla wszystkich aktualnie wspieranych mechanik. Szczegóły pinów/GUID są w Docs/Stages/GP-040/NativeBoundary.md; brak potrzeby ponownego audytu.
2. **Profil i admission.** ActionDefinition/QueryProfile/CapsuleProfile muszą pochodzić z rzeczywistej postaci i wybranej akcji, nie przykładowych wartości testów. Dla startu i faz powiązać pełny capsule/path clearance, landing i podpory. Field adapter przyjmuje pełny snapshot przyjęty przez istniejący gate, a nie samo root->tick<=requestedTick. Dołożyć body/POI record builders z historycznym transformem i v+omega×r.
3. **Zgodność Motion Warping.** Installed Mover GenerateMove_Async nie implementuje wszystkich flag native modifiera. Wrapper jawnie odrzuca m.in. rotation warp, IgnoreZ, feet target, warp-point provider, speed clamp, zero-translation window. Najpierw sprawdzić używane montaże. Dla potrzebnych nieobsługiwanych konfiguracji zaimplementować zgodną ścieżkę historyczną; nie wyłączać guardów ani nie zmieniać animacji tylko dla PASS. Pętle/skoki sekcji wymagające ruchu: jawne rozbicie na ciągłe przedziały; obecny API pozwala na no-motion transition, nie udaje pełnej obsługi takiej trajektorii.
4. **Granica020 — uzgodniony hook, nie przejmowanie020.** D5 na ae4436d8bbc5233af616e599ed76ca94599eb45f ma locomotion/jump gate, nie pełny traversal drive. Właściciel020 ma przyjąć DriveCommand, zapisać go w istniejących pending/history/transport, zastosować impulsy i reakcję jeden raz, zapewnić correct frame mapping oraz recovery. RootVelocitySpace musi być jawny: SupportRelative nie dodaje drugi raz carry; World odejmuje historyczną prędkość podpory przed przekazaniem do względnego motoru. Nie podrabiać bHasDirIntent. Ten hook jest zależnością integracji040, nie powodem przebudowy020 przez Astrę.
5. **Podłączenie Pawna/anim/IK/MP.** Callsite sim używa AdvanceNativeAction na przywróconym ActionState. Finalny render używa FNativeActionPresentation, nigdy pośrednich klatek replay. IK output jest gotowy jako dane; AnimBP jeszcze go nie konsumuje. Serwer waliduje request/registry/profile/range; istniejący transport przenosi identyfikatory i stan, nie runtime pointery/tokeny jako samodzielny dowód uprawnienia. Bez dodatkowego RPC świata.
6. **Odbiór etapowy.** Najpierw jedna prawdziwa akcja AST: input->wybór->ruch->animacja->destrukcja/correction host+client. Następnie tabela istniejących akcji (hang, shimmy, vault/mantle, hop/drop/backhop, air grab, vertical run, narrow/beam), retry/resync, moving support, v2 regression i budżety wydajności. Brak konkretnej mechaniki = jawny NOT_RUN/BLOCKED z dowodem, nie ogólny PASS.

Nie utworzono READY_FOR_RUNTIME dla pełnego etapu: brak implementacji callsite nie jest brakującym testem. Po wykonaniu powyższych punktów zgłoszenie Testera powinno przypinać konkretny integration SHA i manifest źródeł, nie całą gałąź040 jako zamiennik nowszego modułu020/030.

## Zasoby, dowody i przekazanie
Współdzielony projekt `<SHARED_UE_PROJECT>` i jego binaria/assety/zapisy nie były zmieniane w tej kontynuacji. Nie potrzeba restore projektu po tych testach.
Izolowany host: `.local-build/nativehost/GP040Compile.uproject`; własny UserDir `.local-build/native-user`. To mały host kodu, nie kopia gry. Silnik uruchamiano wyłącznie headless/nullrhi dla własnego synthetic testu. Build z -NoEngineChanges, maksymalnie2 actions. Procesy testów zakończone.
Wszystkie ścieżki dowodów są względne do checkoutu:
- `.local-build/runtime-result.txt`, `field-result.txt`, `ticket-result.txt`;
- `.local-build/native-build01` NIE istnieje jako taka nazwa: pierwszy nieudany log to `native-build.log`; kolejne `native-build02.log`…`native-build07.log`;
- `.local-build/pose-report03/index.json`, `pose-test03.log` — końcowy PASS;
- `.local-build/gp040-evidence.json` — hashe źródeł i dowodów;
- `.local-build/GP040-local-code.patch` — nieopublikowany commit kodu względem98d7965;
- `.local-build/GP040-local-code.bundle` — lokalne commity od3a4ffbf, z bazą jako prerequisite.

Integrator: odczytać bieżące zasady main, ten raport i tylko właściwe sekcje planu/NativeBoundary. Włączyć delty traversal do swojej gałęzi integracyjnej. Zależność MotionWarping w Build.cs/uplugin jest już na gałęzi040; przenieść sam wpis, nie nadpisywać całego nowszego pliku. FieldTraversalView kompilować dopiero z przypiętym GP030 public-header tree. W CMake służy do tego PWG040_FIELD_INCLUDE; bez tego testy portable nie pobierają zależności z sieci.

Raport zabezpiecza faktyczny postęp przed limitem. Nie istnieje wiarygodny odczyt procentu limitu; nie deklarowano fikcyjnego stanu12%. Najważniejszy następny krok to rzeczywista native selekcja/callsite, a nie kolejna rozbudowa helperów.