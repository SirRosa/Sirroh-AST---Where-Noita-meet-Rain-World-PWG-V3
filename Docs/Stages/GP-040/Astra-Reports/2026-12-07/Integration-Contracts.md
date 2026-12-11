# Kontrakty integracyjne 040/050

> **Aktualizacja GP-050, 2026-12-11:** obowiązuje [aktualny plan](GP-050-DetailedPlan.md), w szczególności D50-AUTH-DEV w §7 oraz karty §9–11. Użytkownik zatwierdził kontrolowane sesje Developer z lokalnymi grantami serwera. Produkcyjne auth NOT_IMPLEMENTED poza odbiorem 050; nie oczekiwać decyzji providera ani Steam/EOS. Wymagania rzeczywistego join/reconnect, jednej reservation i barrier pozostają. Historyczne instrukcje sprzeczne z tym zakresem są zastąpione.


2026-12-07. **KONTRAKT — wszystkie sekcje poniżej.** Uzupełniają istniejące A-001…009, nie tworzą nowych właścicieli. Typy opisowe nie są gotowym ABI. Wykonawca mapuje je na obecne typy i wersjonuje tylko konieczne rozszerzenie.

## K40-A — komenda akcji i stan w historii

Podmiot komendy: autorytatywnie związany principal/connection incarnation/pawn generation, world/domain epoch. ActionId = generacja pawna + server command sequence. PredictedRequestId jest odrębnym kluczem mapowanym na ActionId przy akceptacji. Zmiana treści pod tym samym requestem jest odrzucana.

`AcceptedAction` zawiera: ActionId, start tick, definition ID/revision, asset ID/revision, profile version, wybrany section/start time/play rate, maski ról/faz wynikające z zaufanej definicji, max lifetime, wymagane target descriptors. Definicję/siły/capsule dobiera serwer; klient proponuje intencję i ewentualny target, nie definicję motoru.

Wire target terrain: world/field epoch, ChunkKey, przyjęty Content/Activation identity (lub bounded dictionary ID mapowane do niego), FeatureKey z pełną zależnością halo i deskryptor Run. Feature ordinal `i+1` ma sens tylko w tej samej immutable kolekcji. Wire target body: EntityId/generation/shape revision + feature-local descriptor + parametr. POI: przydzielony stabilny ID/generation/definition revision. Origin jest częścią view/mapping, nie zastępuje tożsamości świata. Pointer, UObject index, b2BodyId i lokalne ownerToken/bundleToken nie są wire identity.

Parametr punktu na run: znormalizowany i kanonicznie kwantyzowany przed lokalnym przewidywaniem oraz wysłaniem. Proponowany Q0.32 z osobnym kodem dokładnego końca; implementacja musi określić endpoint i dowieść błędu mniejszego od tolerancji profilu. Nie wysyłać float client anchor jako drugiego źródła prawdy. Server rekonstruuje pozycję z descriptor+parametr i własnej geometrii.

`ActionState` przechowuje przyjęte ID/revision, fazę, source/target bindings, clip position/section/cycle, status aktywny/suspended/recovering i last tick. Przy rollback przywraca się je atomowo ze stanem domeny. Immutable descriptor może być w bounded command history, a klatki wskazywać ID; retencja musi pokryć historię NP. Jeśli wpis został usunięty, potrzebny checkpoint/resync, nie fallback do najbliższego targetu. Nie serializować pełnego halo i katalogu animacji co klatkę; full descriptor przy start/rebind/checkpoint, bieżące ID/phase/time w istniejącym payload NP, z wymuszonym odbiorem zależności przed użyciem.

Predicted start może być skorygowany przez inny wybór serwera. Korekta obejmuje cały ActionState, motor, owned root source i prezentację, a nie tylko transform. Zdarzenie gameplay ma stabilny klucz `(domainEpoch,pawnGeneration,ActionId,tick,eventType,eventOrdinal)`. Dispatcher efektów nie jest cofany jak symulacja; deduplikuje potwierdzony efekt. Notify może być wskazówką kosmetyczną, nie drugim autorytetem fazy.

Zegar klipu: dokładny domain dt, nie `16ms == 1/60s`. Przedział [oldClip,newClip] dzielić na ciągłe sekcje/loop ranges. No-motion seek jest jawny i daje zero displacement; zwykły loop wymagający ruchu sumuje zakres końca i początku. Nie zgubić części root motion przy skoku section. Phase transition jest komendą tickową, nie niezależnym anim callback.

Selection/Blueprint/PoseSearch wykonuje się w obsługiwanym GT kontekście. Worker nie dereferencjonuje mutowalnego UObject ani aktualnego AnimInstance. Native evaluator Mover pracuje tylko w swoim wspieranym kontekście, z historycznym scratch/blackboard należącym wyłącznie do danego callbacku i przywracanym po wyjściu. Przy braku bezpiecznej ścieżki thread ownership przenieść capture niezbędnych danych przed callback, nie wyłączyć kontroli.

## K40-B — fizyczny drive i podpora

Wejście motoru = DriveCommand oraz rzeczywisty stan body/support w tym samym ticku i origin. Tryby Free/Supported/Grip nie mogą współistnieć z legacy root-motion writer dla tej akcji.

Jednostki helpera: cm, s, kg. Box2D boundary: metres, seconds, kg. Impuls kg·cm/s dzielić przez 100 przed ApplyImpulse; torque i inertia przeliczać konsekwentnie. Nie kopiować inverse inertia SI do macierzy z ramieniem w cm bez przeliczenia.

Dla kontaktu punktowego `K = (invMassPawn + invMassSupport) I + invInertiaSupport * [[rz²,-rx*rz],[-rx*rz,rx²]]`, plus analogiczny składnik pawna, jeśli obrót nie jest zablokowany i impuls działa poza środkiem. `r` jest wektorem od środka masy podpory do uchwytu. Static/kinematic support ma odpowiednio zerową odpowiedź dynamiczną; jej point velocity nadal jest odczytywana. K jest symmetric positive definite dla dopuszczonego układu; osobliwy/niepoprawny układ odrzucić.

`vRel = vPawnAtGrip - (vSupportCOM + omega × r)`; obliczyć żądaną zmianę i `J = inverse(K)*dv`. Dla Grip błąd położenia daje ograniczony bias zgodnie z obecnym solveDrive, nie teleport/projection. Clamp długości J do pozostającego budżetu i `maxForce*substepDt`. Odjąć spent od budżetu całego ticku. Na podporę dynamiczną zastosować `-J` w punkcie, z momentem, w tym samym solver step. Nie dodawać osobno tarcia/motoru locomotion dla tej samej osi. Zwykłe pasywne kontakty pozostają.

Root velocity World vs SupportRelative jest jawna. World→relative odejmuje raz point velocity. Based carry i detach velocity mają jednego właściciela. Jeżeli światowa prędkość kapsuły już zawiera ruch podpory, release jej nie dodaje drugi raz. Dla obracającej się podpory sprawdzić orientację lokalnego grip offsetu; nie przenosić stałego world offsetu jako body-local.

Zbyt duży grip error lub nieosiągalna trajektoria kończy/zmienia akcję zgodnie z AST. Nie wydłużać ramienia/nieskończonej siły, by dogonić montaż. Kapsuła musi móc zostać zablokowana ciężkim obiektem. Animacja może wejść w recovery, nie przeprowadzić fizyki przez przeszkodę.

## K40-C — continuation podczas mutacji

Wejście: stary i nowy przyjęty bundle, tx/tick aktywacji, stary target descriptor i point parameter, definicja akcji/fazy, aktualny historyczny pose. Właściciel przygotowuje dowód razem z nową geometrią; po CAS nie wykonuje fallible globalnego wyszukiwania jako warunku ważności commit.

Algorytm terrain:
1. Ustalić stary punkt w chunk-local rational coordinates, bez globalnego float. Stary descriptor musi rozwiązywać się dokładnie w starym bundle.
2. W nowym owner/halo znaleźć **dokładnie jeden** collinear run o tej samej orientacji/wolnej stronie, zawierający ten sam fizyczny punkt i cały wymagany przedział dłoni/clearance. Współrzędne punktu nie przesuwają się do najbliższego run. Brak lub kilka dopasowań = Abort.
3. Porównać solid-side occupancy oraz właściwości materiałowe w footprint wymaganym przez akcję; zniszczenie pod dłonią, utrata wymaganej długości lub zmiana lokalnego narożnika/ghost wpływająca na chwyt odrzuca continuation. Zmiana odległego końca run może być dopuszczona, gdy nie narusza footprint i drogi następnego kroku. Seam bez zmiany fizycznej rozwiązuje się przez kanonicznego ownera, nie duplikat.
4. Sprawdzić capsule/path/landing dla nowego ticku i pozostałe wymagane role. Nie wnioskować o całej trajektorii z niezmienionego punktu dłoni. Wyczerpany budget = brak dowodu, bez automatycznego rebind.
5. Zbudować nowy descriptor/parametr oraz dowód old identity → new identity, exact activation tick, action/role/profile. Cały zestaw wymaganych ról zmienia się atomowo. Dowód trafia do istniejącej command/history, nie jest wytwarzany przez klienta.

Przy replay przed tickiem mutacji obowiązuje stary target; na ticku commit nowy dowód albo release. Nie unieważniać globalnie starego descriptoru. Origin-only rebase zachowuje semantic feature i aktualizuje lokalną reprezentację w ramach tego samego historycznego mapping; nie nazywać go destrukcją. Body shape replacement wymaga analogicznego dokładnego dowodu lokalnej cechy; sama bliskość nowego kształtu nie wystarcza.

## K50-A — commit, ACK i crash

Stany requestu:
`Received → Validated → Preparing → Sealed → Durable → Active → Acknowledged`;
przed Durable możliwy terminalny Reject/NoChange/Expired. ACK przyjęcia do kolejki musi być nazwany Pending, nie Success.

Przed Sealed: wszystkie owner/halo/config/epoch stamps nadal pasują; kompletne field/physics/render/traversal preparation i określony activation tick. Sealed jest rezerwacją istniejącego wspólnego coordinatora, nie aktywacją. Przed Durable wolno anulować i oddać zasoby. Kolejka dyskowa asynchroniczna; krok domeny polluje gotowość.

Jeżeli IO nie zdążyło do zarezerwowanego ticku, nie stosować wyniku w późniejszym ticku z dawnym stamp. Przed trwałym zapisem wolno ponownie związać przygotowaną treść po walidacji; gdy zapis już trwa i wynik może być durable, nie ma bezpiecznego Cancelled. Obecny F5 fail/poison i kontrolowane recovery jest poprawnym zachowaniem bezpieczeństwa. Ulepszanie wydajności nie może usunąć tego rozróżnienia.

Trwały zapis to punkt bez odwrotu dla tej transakcji. Po nim błąd CAS/instalacji oznacza zatrzymanie admission mutacji/domeny i odtworzenie committed head, nie powrót do starej geometrii z nowym journal. Dopiero zgodność Published receipt + durable receipt + aktywnego root/topology pozwala na Success. Opóźniony ACK nie zmienia Tx ani kosztu. Klient transport ACK części nie jest durability ACK.

Crash outcomes:

| Miejsce | Wymagane odzyskanie |
|---|---|
| przed durable / urwany niezatwierdzony ogon | stary committed head; request może być ponowiony wg ledger |
| durable, przed native publication | odtworzyć nowy committed head; nie zgłaszać utraty zaakceptowanej mutacji |
| publication, przed ACK | ten sam head i outcome dla duplikatu |
| ACK, przed compaction | zachować head/ledger; restart nie może cofnąć potwierdzonego Tx |
| checksum error w zatwierdzonym środku | fail-closed, osobna diagnostyka/naprawa; nie truncate do wygodnego stanu |

Ledger dedup jest częścią checkpoint/recovery. Bounded cache przechowuje szczegóły ostatnich wyników; monotonic watermark blokuje ponowne wykonanie starszych. Wypchnięty wynik daje Expired/QueryCheckpoint, a nie domniemane niepowodzenie poprzedniego requestu. Przeniesienie reconnect na nową connection generation nie odświeża starego requestu jako nowej mutacji.

## K50-B — catch-up bez niespójnego świata

1. Po zaufanej rezerwacji wybrać immutable checkpoint `C=(session,regionEpoch,subscriptionGeneration,baseTx,baseHash,ownerClosure)`. Retain root przez istniejący lease. Równocześnie rozpocząć bounded tail **od baseTx+1**, bez szczeliny między wyborem root i rejestracją ogona (jedna operacja ownera).
2. Wysyłać C małymi fragmentami. Host nadal symuluje i przyjmuje mutacje. Każdy tail record ma poprzedni/nowy hash oraz pełny commit manifest. Duplikaty i stare generation ignorowane bez usuwania obecnego stage.
3. Klient buduje C i kolejne Tx w nieaktywnym staging ownerze istniejącej repliki. Gotowość geometrii nie daje input-ready. Kontury/topology receipts muszą odpowiadać exact head.
4. Gdy klient dogoni znany head H, host przygotowuje transakcję membership na przyszły tick T oraz domenowy checkpoint w spójnym stanie. W najprostszej wersji wprowadza **krótką, ograniczoną rezerwację commit nowych mutacji terenu** na czas końcowego barrier; ruch hosta nie jest zatrzymywany. Długość ograniczona timeoutem. Nie blokować hosta przez cały transfer snapshotu.
5. Istniejący owner publikuje roster/body topology i action states w jednym T. Checkpoint obejmuje terrain head H, roster/generation, bodies/joints/constraints i stany akcji na tej samej granicy, origin i exact NP frame mapping. Wcześniejszy stan ciał z chwili rozpoczęcia snapshotu nie jest używany do nowego join.
6. Klient odbiera i instaluje checkpoint jako nowy autorytatywny anchor NP. Jeśli T jest już w przeszłości lokalnie, używa obsługiwanej ścieżki authoritative reset/catch-up; **nie przypisuje starego T do bieżącej klatki bez mapping**. Komendy po T i kolejne mutacje są uporządkowanym ogonem. Nie próbuje rewind lokalnego świata, którego nigdy nie posiadał.
7. Admission input obowiązuje od przyjętego ticku/rosteru, a nie od spawn/OnPossess. Zwolnić rezerwację terenu po sukcesie lub bounded abort. Przy zerwaniu po autorytatywnej aktywacji wykonać zwykłą transakcję usunięcia członka; nie cofać hosta do wcześniejszego rosteru.

Tail overflow albo brak historii T: zakończyć stage, wybrać nowszy C i zwiększyć serial/generation. Po ograniczonej liczbie prób odmówić join; aktywna sesja działa dalej. Ścisłe dopasowanie receipts pozwala odróżnić gotowe pole od zainstalowanej fizyki. Hash sam nie zastępuje authority; READY klienta nie jest pozwoleniem do tworzenia body.

## K50-C — cold recovery i mapowanie osi czasu

**Fakt z bieżącego kodu:** J3 `rootHash` zawiera transaction **i tick**; F5/BoundView wiąże activation/nativeOutputFrame; zwykły codec oczekuje nextTx z mutacji. Nie można ustawić tick=1 lub nowego native frame w starym obiekcie i zachować stary hash. To nie jest brakujący `if`, lecz jawnie inna operacja bootstrap.

Docelowe rozwiązanie zachowuje monotoniczną trwałą historię pola. Odzyskany snapshot zachowuje WorldId/RegionEpoch/ChunkRevision/transaction/archived field tick i jego hash. Nowa domena otrzymuje świeży domain/session epoch. Pierwszy domain tick jest większy od archived field tick; nie wymaga odtwarzania wszystkich pustych kroków od zera.

Wersjonowany `FrameMap` posiada dwa anchory: `domainBase:uint64` i `nativeBase:int32` oraz session/domain epoch. Mapowanie: `native = nativeBase + (domainTick-domainBase)` po sprawdzeniu domainTick>=domainBase i różnicy mieszczącej się w native range. Inwersja analogiczna. Nie używać ujemnego/sfałszowanego starego nativeOrigin i nie rzutować uint64 na int32. Przed wyczerpaniem zakresu native klatek obowiązuje istniejący kontrolowany reset epoki, nie wrap.

Nowa operacja `CheckpointActivation` (osobny kind/version, nie RemoveCell): verified durable content + fresh domain identity + new FrameMap + nowa gotowość native/render/traversal + aktualny roster/spawn. Reużywa canonical snapshot i przygotowuje derived dla bieżącego origin. Nie inkrementuje trwałego Tx tylko za restart i nie tworzy sink. Przechowuje odrębnie `archivedContentStamp` i `liveActivationStamp`. Zwykły BoundView/J3 ma dziś silniejsze equality tick/tx: dodać jawny checked bootstrap variant i adapter w istniejącym ownerze, zamiast osłabić walidację zwykłych mutacji.

Warunek admission checkpointu: poprawna recovery provenance/hash/config/epoch, exact przygotowana fizyka i resources, znany nowy mapping i bezpieczny spawn. History lookup przed nowym domainBase = Unavailable. Stare ActionId/ticket/connection generation nie przechodzą do nowej sesji. Nowa mutacja ma baseTx=odzyskany Tx i nextTx=baseTx+1, nowy field activation tick >archived tick; zwykłe CAS/delta/durable reguły pozostają.

Dla join do **tej samej** żywej sesji FrameMap i domain epoch pochodzą z aktywnego hosta; nie tworzyć nowej domeny tylko dla dołączającego klienta. Dla restartu całego serwera tworzy się nową domenę. Te dwa przypadki używają wspólnego content staging, lecz innej procedury ustanowienia osi czasu.

Codec checkpointu ma exact serialized content digest i osobny digest live activation envelope. Nie zmieniać funkcji starego rootHash w miejscu: legacy bytes/archiwalne WAL nadal muszą się weryfikować. Format nowy ma wersję i migrator/odmowę; test złego session mapping obowiązkowy. Jest to rozszerzenie obecnego F5/J3, nie drugi persistent store.
