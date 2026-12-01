# GP-040 — traversal AST na zmiennym świecie
2026-12-01. Status: PLAN DO WYKONANIA / etap otwarty. Autor: Astra, samodzielnie.
Baza main: f2a00c667570369f1deb2d7e55e7e0f51e50c54e. Gałąź: work/gp-040-astra.
Użytkownik uruchomił planowanie i implementację oraz upoważnił Astrę do zmiany starszych decyzji. Ta rewizja **nie zmienia A-001–009**; rozstrzyga ich implementację dla traversal. Starszy zakaz uruchomienia GP-040 jest zastąpiony tym zleceniem. Nie przyznaje slotu UE/BUILD ani własności plików J3.

## 1. Cel i granica odbioru
Rzeczywisty Pawn AST wykonuje istniejące akcje na danych świata, bez Actor/Spline na każdą krawędź. Zachować chooser, animacje, input, StateManager, Mover i ownership FIX-001. Query i ticket ważności nie są nowym kontrolerem parkouru. Dopiero rzeczywisty input→akcja→animacja→ruch→MP zamyka etap; portable PASS jest dowodem wyłącznie kontraktu.

Bez ponownego audytu. Punkty wejścia historyczne: Docs/Stages/GP-000/Tasks/GP-000-B/AST-Contracts.md §§3–5; przy adaptacji potwierdzić dokładnie używane aktualne funkcje/grafy, nie eksportować całego AST. Znane ryzyko: Actor/Spline używa wiele konsumentów, nie tylko FindParkourLocation. Ruchome podpory już mają relative warp targets, Mover based movement i point velocity; nie usuwać tych mechanizmów na podstawie starej tezy o zamrażaniu podpory.

## 2. Zależności i własność
- GP-030-A: kanoniczne pole, contour/render, content leases, wszystkie halo stamps, J3 codec/install. GP-040 niczego z tego nie implementuje drugi raz.
- GP-020/D5: domena solvera, tick, origin, fizyczne podpory, NP/history/transport i admission. J3 aktualnie offline MP foundation; J2 zaakceptowane scoped standalone, nie traversal/MP.
- GP-040: odczytowy provider cech, zapytania/clearance, ticket celów akcji, adapter konsumentów AST, profil zdolności/graf osiągalności.
- GP-050: autorytatywna mutacja i protokół/zapis. GP-040 konsumuje dokładny commit+invalidations; testowa destrukcja podpory może użyć istniejącego J3 seam, bez uruchamiania pełnego GP-050.
- Prace wyłącznie na work/gp-040-astra; nowe ścieżki Public/Traversal, Tools/GP-040, Docs/Stages/GP-040 i root plan/progress. Nie zmieniać WorldField, Physics2D, J3 transport, żywych BP ani shared AST. Adapter do ich finalnych interfejsów dopiero po odczycie konkretnego przypiętego kontraktu i uzgodnieniu własności.
- Dokumenty J3: GP022-D5-J2-Acceptance-J3.md oraz GP-030-A/Decision-J3-FieldTransport.md na bazowym main. Nie kopiować ich zmiennych struct layoutów jako nowego protokołu.
- Runtime wymaga osobnego skoordynowanego slotu; przygotowanie portable/CI jest niezależne. Żadnego automatycznego main merge.

## 3. Decyzje implementacyjne GP040-D01–D08
D01: Provider łączy trzy źródła: terrain, dynamic body i ręczny POI. Każde zwraca ten sam niemutowalny descriptor; fizyka nadal ma jednego właściciela. Legacy Actor jest opcjonalną referencją prezentacji, nie tożsamością sieciową.
D02: Tożsamość cechy to world/domain epoch, stabilny owner (chunk+region epoch lub EntityId+generation), geometry/shape revision, pełna zależność halo/config oraz feature-local key. Rozdzielić **semantyczny anchor** od **lease konkretnego widoku**. Runtime shared_ptr/FeatureRef GP-030 nie trafia do RPC. Adapter mapuje bounded token na zweryfikowany pełny bundle; hash sam nie zastępuje walidacji.
D03: Zmiana rewizji nie pozwala automatycznie znaleźć najbliższej krawędzi. W pierwszym wdrożeniu zmiana wymaganej cechy przerywa ticket. Docelowe utrzymanie niezmienionego chwytu przy lokalnej destrukcji wymaga serwerowego ContinuationProof: stary/nowy bundle, ten sam owner i lokalna cecha, zgodność punktu/normalnej/topologii i ponowne clearance. Proof jest komendą tickową zapisaną w historii; nigdy client-authored. Bez proof bezpieczne przerwanie, nie skok do innego uchwytu.
D04: Akcja ma mały pakiet ról: Front/Back/Landing/Support (początkowy limit4, rozszerzenie schematu gdy konkretna akcja potrzebuje więcej). Każda faza AST określa wymagane role. Wszystkie cele danej decyzji pochodzą z jednego coherent view/tick i jednego profilu zdolności. Vault nie może używać Front z tx1 i BackFloor z tx2.
D05: Rozróżnić Removed/RevisionMismatch, MissingHistory/NotReady oraz InvalidInput. Potwierdzone usunięcie = anulowanie akcji w tym samym ticku przed motor/warp. Brak danych = żądanie resync i brak dalszego spekulacyjnego napędu traversal, NIE przyklejenie kapsuły w powietrzu ani fikcyjna informacja, że skała zniknęła. Zwykła fizyka pozostaje pod kontrolą D5.
D06: Ticket ważności jest rollback state (ID akcji, owner/pawn epoch, tick start/ostatni, faza, role, target refs, expiry, profil). Nie opiera się na czasie ściennym, wskaźnikach lub licznikach poza historią. Zdarzenie release ma stabilny ID (akcja+tick+rodzaj); potwierdzony dispatcher D5 deduplikuje skutki. Portable replay odtwarza intencję, nie odtwarza dźwięku/loot/RPC drugi raz.
D07: Motion Warping i IK są konsumentami zaakceptowanego celu, nie autorami fizycznej pozycji. Root motion jest żądaniem ograniczonego ruchu dla Mover/solvera; przeszkoda może zatrzymać akcję. Nie wyłączać kolizji dla PASS. Cel body lokalny, aktualizowany przez historyczny transform w tym samym ticku; velocity punktu v+omega×r. Based movement/detach velocity liczone raz.
D08: Indeks query jest origin-independent w chunk-local coordinates; lokalna transformacja dopiero po wybraniu ograniczonego sąsiedztwa. Unknown nie jest pustką. Bounded query przy wyczerpaniu limitu zwraca Incomplete, nie autorytatywne NoTarget. Nie używać odległego globalnego float.

## 4. API i kolejność ticku
ProviderView = lease spójnego canonical geometry + physics readiness + world/domain/pawn identity + tick + origin + capabilityProfileVersion. To nie nowa kopia świata ani drugi revision codec.
Query(profile, intent, view) → candidates + Complete/Incomplete/Unavailable.
Resolve(targetRef, view) → Valid(local anchor/normal/support velocity) | Removed | Stale | Unavailable. Clearance(profile, action, all targets, view) → Valid/Blocked/Unavailable.
Begin ticket dopiero po obu krokach. Każdy punkt aktywacji warpu/chwytu/zmiany fazy ponownie waliduje role wymagane w fazie docelowej. Zmiana fazy supplied przez istniejącą logikę AST jest replayable command, nie event z niezależnego ticku AnimBP.
Tick: J3 commit geometrii i body topology → coherent view → invalidacja/rebind ticketów → przygotowanie targetów i root-motion intent → solver → Mover output → anim/IK/presentation. Po CAS nie wykonywać fallible rebuild jako warunku ważności celu.
History lookup musi zwracać widok dokładnie dla żądanego ticku. Jeżeli nie ma go w retencji, zwrócić Unavailable/resync. Stary snapshot może prawidłowo zawierać chwyt zniszczony później. Nie unieważniać go globalnym „latest revision”.
Phase matrix dostarczana przez adapter akcji:
- approach: Front + planowane Landing/Back według akcji;
- attached/hang: Front/Support; swobodny lot nie ma domyślnego niewidzialnego grip;
- transfer/vault: źródło wymagane tylko do momentu puszczenia, cel/landing według okna;
- recovery/finish: sprawdzenie capsule placement i rzeczywistego podłoża, dopiero potem oryginalny tryb AST.
Phase masks i maksymalny czas ticketu pochodzą z wersjonowanej definicji konkretnej akcji, nie arbitralnych liczb w bibliotece.

## 5. Query i przechodniość — algorytm
Per published chunk: immutable segment AABBs + bucket grid / sorted spans, budowany razem z jego derived bundle. Współdzielić collinear runs GP-030, nie skanować wszystkich komórek co klatkę. Body/POI mają analogiczne małe indeksy lokalne. Zapytanie najpierw ogranicza chunki/owners przez fizyczny zasięg i bounding envelope.
Kandydat: najbliższy punkt na przedziale segmentu przyciętym o margines dłoni/kapsuły, z interpretacją narożnika i ghost edges. Deduplikacja seam przez właściciela/topologię; diagonalny styk nie tworzy przejścia. Ranking stabilny: zgodność intencji/akcji, koszt ruchu, identyfikator; tie-break nie zależy od kolejności mapy/Actorów.
Broadphase nie decyduje o wykonalności. Narrowphase: capsule sweep podejścia i trajektorii, headroom, braced/free test, landing clearance, slope, droga powrotu gdy wymaga tego profil. Próbkowanie trajektorii ma błąd ograniczony geometrią i prędkością; nie same końce skoku. Traces na dokładnej geometrii z view; cel klienta podlega ponownej walidacji serwera.
Profil odczytać z aktualnego AST: skalowana kapsuła, gait/accel, jump, chwyt/margines, montage windows/root motion, zestaw zdolności. Historyczne literals R35/HH120 itp. nie są pomiarem. Cache profilu ma version/hash i unieważnienie po zmianie kapsuły/zdolności.
Graf osiągalności skierowany, per capability profile, tworzony z zatwierdzonych akcji między lokalnymi regionami. Proceduralny graf jest heurystyką do generacji; reprezentatywne krawędzie potwierdza runtime. Zniszczenie oznacza dirty fragment grafu, nie globalne przeliczenie.

## 6. Adapter AST — konkretny plan podłączenia
W T2 odczytać jedynie bieżące aktywne call sites poniższej tabeli. Dla każdej pozycji zapisać asset/class hash, rzeczywistą sygnaturę, właściciela, odbiorcę, tryb/rola oraz status. Nazwy pochodzą z wcześniejszego audytu, aktualność runtime nie jest jeszcze potwierdzona.
| Konsument | Adapter / zachowane zachowanie |
|---|---|
| Find Parkour Location / FindParkourLocation, CheckLedgeDirection | provider query + ten sam rezultat selekcji chooser; wejście X/Z |
| GetSpline/GetLedgeInfo, LedgeActor, Current/ReachLedgeTransform | value interface EvaluateFeature(u), GetRange, GetFrame; migracja wszystkich dereferencji, nie tylko pierwszego trace |
| LedgeMovement/shimmy/corners, Hop/Drop/BackHop | historyczny lokalny frame i ciągły parametr; osobne źródło/cel podczas transferu |
| AirPredictPath, VerticalRun, NarrowPassage/Beam | trace adapter + phase role mask; zachować oryginalne montage/mode transitions |
| SetWarpTargets FrontLedge/BackLedge/VaultLedge/BackFloor | aktualizacja nazwanych targetów z jednego ticketu; BackFloor nie domyślnie przyczepiony do innego body |
| POIMovingTraversalComponent OnPreUpdate/OnPostMovement | zachować istniejące relative transforms/based motion; zastąpić geometry provider i dokładnie raz dodać point velocity |
| IK/AnimBP/notifies | presentation ticket, blend-out utraconego IK; notify nie daje nieodwracalnego serwerowego skutku podczas replay |
| PerformTraversalAction_Server/Clients i replicated climb fields | klient wysyła intencję+request identity; serwer sprawdza właściciela/range/profile/bundle; nie ufa gotowemu trace result |
Docelowy interfejs value-based. Do JEDNEJ próby wykonalności można użyć ograniczonego pool proxy per aktywny ticket/postać, nigdy per edge; pool ma generation i nie może zostać ponownie użyty, gdy callback/history go trzyma. Nie traktować tego jako docelowej migracji. Jeśli istniejący BP nie może konsumować value interface bez zmiany shared, przygotować mały konkretny patch i zgodę zgodnie z ochroną repo; nie przepisywać BP systemu.

## 7. Multiplayer i prezentacja
RequestId=(connection/pawn epoch, sequence), action intent i lokalny parametr celu; kompletny kontekst wersji zapewnia istniejący J3 transport. Serwer odrzuca złą tożsamość, odległość, capability, tick poza oknem i niezgodną geometrię. Brak widoku klienta → resync, nie nowy protokół terenowy GP-040.
Autonomous proxy przewiduje wyłącznie przy obecnym coherent view i playback history. Acceptance/rejection akcji jest częścią reconciliation. Simulated proxy prezentuje autorytatywną akcję i interpolowany frame; nie wykonuje dodatkowego fizycznego chwytu.
Rollback odtwarza ticket+AST mode/root-motion source/time; nie zakładać, że rewind Mover automatycznie cofa montage. Adapter posiada mapping action tick→montage position/section, koryguje prezentację i deduplikuje notifies. IK może blendować po render-time, ale fizyczny support zmienia się dokładnie przy sim tick.
Przy abort: usuń owned warp targets, przerwij owned source/montage zgodnie z AST, zwolnij uchwyty/IK, przejdź do istniejącego falling/recovery. Nie usuwaj targetów należących do innej nowszej akcji. Release velocity z punktu podparcia pobrana z tego samego historycznego ticku, jeden raz; przy brakującej historii użyj recovery D5, nie zerowej „znanej” prędkości.
Dostęp do starego bundle podczas akcji/replay jest lease z limitem retencji D5/A; unload nie niszczy aktywnego callbacku. Przekroczenie budżetu oznacza jawny abort/resync, bez use-after-free.

## 8. Zadania, kolejność i przekazanie
| Zadanie | Wynik / właściciel ścieżek | Bramka i zależności |
|---|---|---|
| T1 — ticket i polityka ważności | portable Public/Traversal + Tools/GP-040; Astra teraz | testy faz, multi-target atomicity, unknown≠removed, rollback i identity; niezależne od J3 |
| T2 — jedna prawdziwa akcja AST | adapter opt-in + wąski consumer map; wykonawca integracji po slocie | actual hang→release albo mantle na ręcznym descriptorze, istniejące animacje/input; brak proxy per terrain edge. Najwyższe ryzyko UE, przed rozbudową query |
| T3 — provider/query nad zaakceptowanym A/J3 | adapter full bundle + bounded index, clearance i capability profile | seam/diagonal/negative coords, stable ranking, moving frame; żadnego nowego field/physics codec |
| T4 — destrukcja i MP/replay | ticket/AST lifecycle do jednego D5 clock | exact commit tick usunięcia chwytu; host+client, korekta przez zmianę geometrii, late join/resync, dwie role i body |
| T5 — reszta akcji/profil/graf/perf | mechaniczne rozszerzenia konsumentów i pomiary | pełna tabela funkcji, realny input obu kierunków, performance i v2 scoped regression |

T2 rozpoczyna się zanim T3 urośnie w pełny system; czysty core nie dowodzi wykonalności adaptera. T1 i przygotowanie T2 mogą postępować podczas J3 bez jego modyfikacji. Nie delegować automatycznie ani tworzyć zespołu. Nowy wykonawca czyta tylko plan, progress, handoff i odpowiedni test/kontrakt. Przy zmianie ownera zapisać tested/delivery SHA, zakres plików, sloty, znane FAIL/NOT_RUN i następny krok. Nie cherry-pick całych gałęzi A/D5.

## 9. Macierz odbioru i ryzyka
Portable: brak/zmiana dowolnej wymaganej roli, nieużywana rola usunięta, nieznany bundle, błędna epoka gracza/domeny, powtórzony tick/command, expiry/overflow, zmiana profilu, phase transition i rollback do starej geometrii, identyczny event ID po replay, brak częściowo opublikowanych celów.
Geometry: negative seam, cienka półka, otwór, diagonalny styk, brak halo, długi segment i mały grip range, capsule scale, daleki origin, duplikaty seam, limit query → Incomplete.
Runtime MP: rzeczywisty AST hang/shimmy/vault/mantle/hop/drop/backhop/air grab/vertical run/narrow/beam w zakresie faktycznie dostępnych mechanik. Każda akcja obecna = własny wiersz PASS/FAIL/NOT_RUN; niedostępna = dowód niedostępności, nie milczące pominięcie. Host/client oraz representative peer views, brak/odrzucenie celu, rotating support, destroy przed startem/w trakcie attach/transfer/landing, ponowna korekta, reconnect/epoch reset.
Anim: brak re-triggerów notifies, owned warp cleanup, brak wiszących IK, montage phase po correction, collision-blocked root motion. Współdzielone zmiany wymagają celowanej regresji v2 i ręcznych POI.
Perf: query count/visited segments, p95/p99 query i revalidation, bytes retained/history, jobs backlog, actors/components vs liczba edges, 8 graczy jako docelowy profil produktu, nie deklaracja osiągnięcia. Budżety wyznaczyć pomiarem na tym samym świecie i konfiguracji; nie używać pojedynczego headless czasu jako gameplay SLA.
Największe ryzyka: ukryty consumer Actor/Spline (T2 map), root-motion ownership (T2), history geometry (T4), fałszywy rebind (D03), niezależny zegar animacji (T4), bezterminowe leases (T3/T4). Wszystkie mają konkretny test powyżej, nie wymagają ponownego wyboru architektury przez przyszłego wykonawcę.

## 10. Ukończenie i ograniczenia
Etap wymaga wszystkich właściwych runtime gates, pomiarów, zgodnej geometrii/MP oraz aktualnego handoff. Nie wymaga pełnej proceduralnej generacji GP-060 ani całej destrukcji GP-050. Zmiany tylko portable nie wymagają nowego świata/restartu gry, bo nie są jeszcze wdrożone do gameplayu; scenariusze integracyjne użyją izolowanego świeżego Sandboxu, bez produkcyjnych zapisów.
Decyzja użytkownika w kontynuacji 2026-12-01: nie kończyć odpowiedzi z powodu 15 minut; utrwalać istotne fragmenty. Użytkownik bezpośrednio upoważnił Astrę do potrzebnych lokalnych zmian/build/testów, bez dodatkowego uzyskiwania slotu; zachować cudze procesy i zmiany. nie ma dostępnego wiarygodnego odczytu pozostałej kwoty modelu, więc nie podawać fikcyjnych procentów.


## 11. T2 — doprecyzowanie po odczycie rzeczywistych konsumentów
Patrz [NativeBoundary](Docs/Stages/GP-040/NativeBoundary.md). Potwierdzone hashe czterech lokalnych assetów zgodne z X2; nie wykonywano nowego eksportu.
Find Air Montage zawiera lokalny PerformTraversalAction następnie PerformTraversalAction_Server. Check Parkour Drop ma timer Reset Drop Effect 0.01s. **Nie wywoływać tych grafów wewnątrz replay NP.**
Zachować chooser i animacje, ale wydzielić wybór wyniku przed uruchomieniem skutków; zapisany wybór/phase/time/root-motion intent należą do historii. Physics/mode/support obsługuje tickowy adapter D5; końcowa prezentacja korzysta z osobnej lease i monotonicznego serialu publikacji, niezależnego od cofniętego ticku symulacji. Timery i RPC starego grafu nie są mechanizmem odtwarzania.
Nowy FNativeWarpTargets jest implementacją wyłącznie warstwy publikacji celów. Nie uruchamia akcji, RPC, montage, solvera ani Mover. Brak podłączenia do aktywnego Pawn jest jawny.
Zmiana AST_PWGv3.Build.cs dodaje tylko prywatną zależność MotionWarping; integrator przenosi tę deltę, nigdy nie nadpisuje nowszego pliku J3.
