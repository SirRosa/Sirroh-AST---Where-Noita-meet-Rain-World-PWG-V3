# GP-040 — plan kontynuacji po GP-030

2026-12-07, rewizja 2. Zastępuje kolejność wykonawczą planu 2026-12-01; zachowuje T1 i dotychczasowe adaptery. Baza materiałów: lokalny kod 040 `%USERPROFILE%/.codex/worktrees/gp040-technical`, raport a4e3ff0abde88d5cbe054d5e79adabb6713582f2; aktualna integracja 020/030 w `D:/PWG`. Hashe odczytanych źródeł: Evidence. Historyczny PASS ma tylko historyczny zakres.

## 1. Cel i stan wejściowy

Oryginalny Pawn AST wykonuje parkour na terenie i podporach dynamicznych, zachowując chooser/PoseSearch, animacje, input i semantykę StateManager. Kapsuła porusza się w istniejącym solverze 2D; root motion nie teleportuje jej. Proceduralny świat nie tworzy Actorów per edge.

Gotowe do ponownego użycia: TargetTicket, FeatureProvider, FieldTraversalView, CapsuleClearance, TraversalDrive, ActionRuntime, MontageTimeline, HistoricalWarp oraz natywne adaptery warpu/montażu/akcji. **Nie powtarzać T1.** Te pliki pozostają w oddzielnym checkoutcie, nie są automatycznie podłączone do D:/PWG. NativeStandingSupport32 w GP-030 to odczyt rzeczywistego kontaktu stojącej kapsuły, nie implementacja chwytu ani ogólny provider akcji.

Pozostałe ryzyko nie leży w kolejnym helperze: trzeba połączyć selekcję AST, historię NP, napęd i prezentację w jednej prawdziwej akcji. Pierwszy pionowy wycinek to **air grab → hang → release**, wykorzystujący rzeczywisty wynik Find Air Montage. Jeśli profil obecnej postaci nie posiada tej akcji, wybrać istniejący mantle z udokumentowanym wynikiem selekcji; nie dopisywać zastępczej animacji.

## 2. Wiążące decyzje

**R40-01 — trzy fazy integracji.** Selection (GT, jeden raz dla requestu) → Simulation (stały tick, replayable) → Presentation (GT, tylko końcowy przyjęty stan). Żadna z faz nie może potajemnie uruchamiać pozostałych. Oryginalny chooser nadal wybiera animację; odtwarzanie NP używa zapisanego wyboru. Serwer zatwierdza własny wynik, klient może przewidzieć swój i otrzymać korektę.

**R40-02 — jeden napęd.** TraversalDrive jest wejściem istniejącego właściciela fizyki. Dla aktywnej akcji zastępuje odpowiedni locomotion/root-motion drive, nie sumuje się z nim. Kontakty, grawitacja i fizyczne ograniczenia nadal działają. Actor/Mover transform otrzymuje wynik solvera. Szczegóły: kontrakt K40-B.

**R40-03 — jedna historia.** ActionState, przyjęte komendy, wymagany zestaw celów i zegar klipu są częścią istniejącego snapshotu/history domeny. Nie są stanem samego AnimInstance ani osobnego component Tick. Local token/pointer nie jest tożsamością sieciową; konwersja określona w K40-A.

**R40-04 — geometria historyczna.** Query, start, zmiana fazy i root evaluator korzystają ze spójnego widoku danego ticku. `root.tick <= tick` nie dowodzi zgodności. Wymagany jest historyczny BoundLease i odpowiadający mu stan solvera przyjęty przez właściciela. Dzisiejszy tombstone nie unieważnia chwytu w odtwarzanej przeszłości.

**R40-05 — kontynuacja cechy.** Domyślne Stale kończy zależny chwyt. Dla normalnej destrukcji w innym miejscu tego samego chunku wdrożyć ContinuationProof według K40-C; jest to celowy następca konserwatywnego D03, nie zmiana tożsamości przez podobieństwo. Pozostawienie globalnego abort po każdej edycji chunka jest bezpieczną wersją przejściową, lecz nie docelowym odbiorem jakości 040+050.

**R40-06 — skończona przestrzeń akcji.** Zdolności i ograniczenia mają jedno źródło: aktualne AST + wersjonowana definicja akcji. Kapsuła, skala, montage windows, siły, grip offset i maski faz nie pochodzą z przykładowych wartości testów. Zakaz osłabiania kolizji, warping guards i uprawnień materiałowych dla uzyskania PASS.

**R40-07 — granica 050.** 040 obsługuje przyjęty commit terenu, invalidację i korektę przez zmianę geometrii. Używa istniejącego narzędzia seam do testów. Produktowa destrukcja, AOI/snapshot/delta, late join i restart serwera należą do 050; nie są warunkiem implementacji pierwszej akcji 040. GP-060 dostaje profil i skierowany graf, nie nowy generator.

## 3. Docelowy przepływ jednego ticku

1. Właściciel domeny przyjmuje gotowy commit terenu/topologii przed krokiem fizyki. Roster/origin i historyczny frame mapping są określone.
2. Odzyskuje ActionState oraz komendy dla ticku; tworzy wspólny query view terenu, ciał i POI. Brak danych oznacza Await/resync, a nie NoTarget.
3. Przetwarza cancel/rebind/start/phase zgodnie z sekwencją komend. Nowy start po mutacji waliduje już nowy widok. Wszystkie wymagane role pochodzą z jednej decyzji.
4. Sprawdza cel, path clearance, materiał i fazę. Utrata wymaganej podpory usuwa motor/grip przed solverem. Brak geometrii nie tworzy niewidzialnego chwytu.
5. Oblicza root displacement dla dokładnego przedziału klipu i ticku, przelicza na żądanie prędkości we właściwej przestrzeni. Przy replay nie uruchamia chooser, timera ani RPC.
6. W istniejącym kroku solvera stosuje ograniczony impuls i reakcję. Wynik kontaktów/pozycji jest jedyną pozycją fizyczną postaci.
7. Zapisuje wynik akcji wraz z wynikiem domeny. Po zakończeniu całego replay publikuje jeden finalny montage/warp/IK. Zdarzenia gameplay idempotentne; cosmetics nie uruchamiają transakcji.

Stan Await nie zamraża kapsuły przez wymyślony grip: traversal nie wydaje napędu. Jeśli potrzebnej geometrii fizycznej nie ma, stosuje się istniejące zawieszenie/resync całej domeny, bez symulowania przez nieznany teren.

## 4. Pakiety wykonawcze i kolejność

### W40-1 — rzeczywista selekcja AST i jeden start (najpierw)

Źródła: NativeBoundary z poprzedniego raportu; `PWGPlayerController.cpp`, oryginalny BPC_ParkourSystem i BP_SirrohCharacter tylko używane grafy. W D:/PWG sprawdzić aktualność konkretnych assetów, nie eksportować całego AST. NeoStack 01-blueprint/03-mover/04-animation dostępny opcjonalnie.

Wydzielić funkcję selekcji **przed pierwszym zapisem gameplayowym**, nie tylko przed końcowym PerformTraversalAction_Server. Znany graf Find Air Montage zawiera Set Parkour Result, local PerformTraversalAction i RPC, a inne ścieżki także InteractionTransform/Actor/Spline. Nowa opt-in ścieżka zwraca value result: ActionDefinitionId/revision, MontageId/revision, section, start position, play rate, required target roles, wybrany wariant. Katalog assetów lokalny i stabilny, w sieci ID/hash, nigdy UObject pointer.

Zachować oryginalny entry point dla v2/POI nieobjętych opt-in. Nie wywoływać oryginalnej funkcji skutków z symulacji. Wykonawca zapisuje małą mapę: input → selector → value capture → command ingress → simulation → presentation. Wynik: jeden rzeczywisty request przyjęty przez właściciela, choć pełna akcja wymaga W40-2/3. Test: ponowienie requestu i replay nie zwiększa liczby wywołań selection/Perform/RPC.

### W40-2 — integracja historii i motoru (równolegle logicznie, wspólne pliki seryjnie)

Pliki: obecne Runtime32.inl, stan NP w PWGv3PlanarMode, właściciel solvera oraz istniejące TraversalDrive/ActionRuntime. Czytać konkretną ścieżkę update/restore/capture; nie przepisywać GP-020. Implementować K40-A/B. Input i komendy należą do istniejącego kanału gracza. Replay odtwarza wynik zatwierdzonego wyboru; brak wpisu nie odpala ponownie chooser.

Ustalić jeden switch napędu None/Locomotion/Traversal. Dla Grip kapsuła nie jest podpinana scene transformem do skały. Reakcja na dynamiczne ciało obejmuje torque. Dla static terrain reakcja idzie do statycznej podpory. Na release nie dodawać drugi raz prędkości, którą solver już zawiera. Budżet liczony raz na tick, dzielony po rzeczywistych substepach. To jest konieczna zmiana granicy solvera; sam header solveDrive jej nie wykonuje.

Odbiór: native test dwóch mas i obracającej się podpory; skończona siła; brak motoru po abort; replay przez start/release odtwarza identyczny stan akcji i zgodny wynik w tolerancji istniejącego NP. Dwa działające systemy ruchu równocześnie są FAIL.

### W40-3 — prezentacja i pełny pionowy wycinek

Przenieść istniejące Public/Traversal i Private/Traversal z lokalnego checkpointu jako delty. Dopisać dependency MotionWarping w aktualnym Build.cs/uplugin, nie kopiować starych całych plików. Uzgodnić wersję source i compile realnego projektu. NativeActionAdapter otrzymuje przywrócony stan, nie stan poprzedniej klatki renderu.

Audit wyłącznie montaży wybranych przez pierwszą akcję: flagi warp rotation/IgnoreZ/feet target/provider/speed clamp/zero-translation i section jumps. Wrapper dziś odmawia nieobsługiwanych wariantów. Dla potrzebnej flagi albo poprawnie rozszerzyć historyczny evaluator z testem równoważności native AST, albo użyć istniejącego obsługiwanego wariantu tej samej rzeczywistej akcji, jeśli wybiera go AST. Nie zmieniać montażu tylko po to, aby minąć guard.

MontagePresentation zarządza własną konkretną instancją. AnimBP konsumuje FPresentedIK i blenduje utratę uchwytu; nie przywraca fizycznego chwytu. Finalna korekta może cofnąć clip time, lecz presentation serial rośnie. Sygnały końca montażu nie kończą samodzielnie domenowej akcji. W40-1/2/3 wspólnie kończą T2 dopiero po input→wybór→solver→animacja→release host/client.

### W40-4 — provider aktualnego GP-030, query i clearance

Zachować FieldTraversalView; napisać cienki builder z **zainstalowanego BoundLease i exact frame** oraz mapę tokenów do pełnych FeatureKey/halo/Run. Nie uznawać bool coherent od dowolnego callera za dowód. Scope/profile/tokeny przydziela lokalny właściciel przyjętego widoku. Użyć dokładnych ownerów ActiveSet; halo nie staje się automatycznie aktywnym terenem. Ujemne współrzędne i rational cm→cell korzystają z obecnej funkcji adresowania, nie globalnego float.

Indeks immutable per geometry bundle: segment AABB + sorted/bucket spans. Query ogranicza obszar zasięgiem akcji; ranking: spełniony typ/intencja, koszt, stabilny pełny klucz. Unknown/BudgetExceeded to Incomplete, nie autorytatywne NoTarget. Capability na długiej krawędzi nie może nadawać grip wszystkim materiałom przez kolor jednego końca; obecne przecięcie capability jest bezpieczne, opcjonalne podziały semantyczne nie zmieniają collidera.

Clearance obejmuje kapsułę w całej trajektorii i jej wnętrze, nie tylko dwa endpointy. Dla krzywej błąd aproksymacji powiększa promień; krok adaptacyjny ma limit, wyczerpanie = Unknown. Ruchome przeszkody wymagają relative sweep obwiedni ruchu przez tick; dla obrotu bound R·|deltaAngle|, dzielenie przedziału do tolerancji profilu. Ostateczne kontakty nadal solver. Brak motion bound = Await/reject, nie sprawdzanie wyłącznie pozycji startowej.

Body provider wiąże EntityId+generation+shape revision i lokalny parametr, historyczne transformy oraz v+omega×r. POI provider zachowuje funkcje ręcznych obiektów poprzez value adapter; żadnego Actor per edge. NativeStandingSupport służy wyłącznie dowodom stojącej podpory/recovery, nie zastępuje pełnego sweep/hang.

### W40-5 — destrukcja, continuation i reconciliation

Wdrożyć K40-C. Testować usunięcie pod dłonią, przecięcie run daleko od dłoni, zmianę ghost na narożniku, zmianę materiału, zniknięcie landing podczas vault i mutację halo. Przyjęty dowód jest w komendach historii. Root i kontakty starego ticku nie są kasowane wskutek nowego commit, dopóki istniejąca retencja ich potrzebuje.

MP: klient przewiduje wyłącznie akcję na przyjętej geometrii. Serwer sprawdza capsule/profile/range/trajectory i stan akcji. Odrzucenie predicted start koryguje także clip/source/IK. Replay przez zniszczenie nie powiela release, narzędzia, VFX ani kosztu. Late join test przekazywany do 050; zwykły host/client i korekta obowiązują teraz.

### W40-6 — pozostałe mechaniki i graf zdolności

Tabela migracji musi obejmować każdą faktycznie dostępną akcję: shimmy/corner, vault/mantle, hop/drop/backhop, air grab, vertical run, narrow/beam. Przy każdej: input, źródło/cele, wymagane maski faz, transform space, clip discontinuities, recovery i obecni Actor/Spline consumers. Mechanicznie rozszerzać sprawdzony adapter; nie dopisywać osobnego motoru.

Graf lokalny jest skierowany i wersjonowany profilem oraz dependency bundle. Węzły = przedziały stand/hang/POI, krawędzie = konkretna akcja z envelope i warunkami landing/powrotu. Geometry-only kandydat ≠ potwierdzona krawędź. Dirty granica unieważnia tylko zależne węzły/krawędzie i sąsiadujące połączenia; query runtime zawsze ponownie weryfikuje. Generator 060 może używać tej samej funkcji oceny, bez Pawn/AnimInstance na workerze; parametry/costs wyprowadzone z pomiaru AST.

## 5. Zasady przekazywania i zakres domknięcia

Pierwszy wykonawca integracji posiada wspólnie W40-1/2/3; rozdzielenie tych trzech między niezależne zespoły przed pierwszym pionowym wycinkiem grozi trzema niezgodnymi API. Po jego zamknięciu query, continuation i tabela akcji są odrębne zadania. Współdzielone Runtime32/PlanarMode zmienia jeden integrator; pozostali dostarczają małe delty.

Każdy handoff: dokładne pliki/hash, nazwa realnego callsite, wynik kompilacji, co jest nadal niepodłączone, 1 następny krok. Nie pisać „pozostały testy”, jeśli brakuje inputu lub konsumenta. Wymagania odbioru w Acceptance.md; nie powtarzać przy każdej zmianie pełnego GP-030. Zachować limity aktualnego ActiveSet; wydajność mierzyć przy tym samym terenie/profilu, nie sztucznie zmniejszonej liczbie krawędzi.
