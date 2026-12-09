# GP-030–050 — wspólny fundament świata

A-005–009. §1–6: **SPEC — WIĄŻĄCE**, poza akapitami wyraźnie oznaczonymi „Kandydat” lub „Zalecenie”. §7: plan wykonania. Nie implementować trzech odrębnych światów dla renderingu, fizyki i traversal.

## 1. SPEC — WIĄŻĄCE: adres, jednostki, schemat

WorldId identyfikuje zapis/świat, RegionId obszar zarządzania, RegionEpoch jego rzeczywistą generację, ChunkKey=(int64 x,int64 z) lokalizację. ChunkRevision jest monotoniczna w ramach epoki. EntityId jest stabilne w cyklu życia obiektu, z generacją zapobiegającą aliasowaniu po usunięciu. Numer UObject/BodyId/pointer nie trafia do protokołu trwałego.

Chunk ma ograniczony lokalny indeks komórki; pole fizycznie używa X/Z. Dzielenie dla ujemnych współrzędnych to floor division: dla N komórek w osi adres globalnej komórki -1 to chunk -1, local N-1, a nie chunk 0 i local -1. Nie mnożyć bez sprawdzenia int64 chunk*N przy obliczaniu bardzo dalekiego adresu; operować parą chunk+local i kontrolowanymi różnicami w zasięgu zainteresowania.

Rozmiar komórki jest parametrem świata w jednostkach fizycznych, zapisanym bez niejawnej zależności od skali renderu. Konwersja do lokalnej domeny solvera następuje po odjęciu pobliskiego origin. OriginId/rewizja jest składnikiem historii predykcji i pracy asynchronicznej. Rebase zmienia reprezentację, nie WorldId/ChunkKey/EntityId.

Minimalny nagłówek danych: SchemaVersion, WorldId, GeneratorVersion, GeneratorConfigHash, MaterialRegistryHash, RegionEpoch, ChunkKey, Revision. Wersja generatora i wersja serializacji mają różne znaczenie. Zmiana kompresji nie wymaga nowej geometrii; zmiana generatora nie może cicho zmienić wczytanego świata.

Kandydat do pomiaru: chunk 128 lub 256 komórek, dirty microtile 16 lub 32. To nie zamrożony wybór. Rozdzielczość dobrać do najcieńszej istotnej podpory, clearance kapsuły, destrukcji i odczytu obrazu; porównać pamięć, liczbę konturów, czas odbudowy i koszt delty na tym samym seedzie. Nie wybierać „piksel=1cm” wyłącznie z nazwy pixel physics.

## 2. SPEC — WIĄŻĄCE: Material Field i mutacja

Stan kanoniczny jest danymi, niezależnymi od Actorów. Oddzielić wolnozmienne ID materiału/occupancy od aktywnych pól (np. fill, entalpia, wilgotność) i od cache. Render mesh, kontur, graf lokalny i cache zapytań zawsze wskazują tę samą zaakceptowaną rewizję lub jawnie deklarują, że nie są gotowe do gameplayu.

Rejestr materiałów ma trwałe ID, wersję/hash oraz właściwości: rodzina/faza, gęstość, cechy kolizyjne, odporność/warunki destrukcji, znaczniki traversal i odnośniki do reakcji. Nie utożsamiać koloru z typem ani kolejności tablicy z ID trwałym. Istniejące ID nie zmienia znaczenia po sortowaniu DataAsset. Nie zakładać pełnych tablic temperatury/prędkości dla każdej nieaktywnej skały.

Miejsce może zawierać szkielet stały i pojemność porów, jeśli model wyraźnie przewiduje porowatość. W przeciwnym wypadku solid wyklucza zajętość wolnej fazy. Nie dać każdej z warstw „100% komórki” bez rozdzielenia objętości. Reguły transferu w Matter.

Kontrakt mutacji:
- Request: RequestId, autor, tick intencji, World/Epoch, obszar, narzędzie/akcja i parametry zweryfikowane przez serwer.
- Prepared: TxId, lista oldRevision→newRevision, delta kanoniczna, zależne kontury/indeksy i checksumy, źródła/ujścia materii, zdarzenia podpór.
- Commit: jeden tick aktywacji; publikacja spójnego widoku dla wszystkich czytelników. Jeden writer koordynuje stykające się transakcje, nie nadpisuje wyniku konkurenta.
- Reject/retry: zmieniona baza, stara epoka, brak zasobu, brak uprawnienia, niegotowa geometria. Idempotentna odpowiedź dla ponowionego RequestId.

Przygotowanie nie zmienia aktywnej geometrii. Gotowość do commit obejmuje kolizję, invalidację traversal/anchorów i zapis transakcyjny według wymaganej trwałości. Mała mutacja przekraczająca seam jest jednym commit obejmującym oba chunki. Wielka eksplozja może być jawnie podzielona na ograniczone transakcje, z określoną kolejnością i gameplayową semantyką etapów; nie udawać atomowości całej eksplozji.

Po usunięciu podłoża solver dostaje nowy kontur przed kontaktem ticku. Dodawanie solidu wymaga polityki wypierania faz oraz sprawdzenia graczy/brył; nie dopuszczać ich zakleszczenia jako metody rozwiązywania konfliktu. Efekt wizualny może wyprzedzić commit wyłącznie jako czytelna spekulacja; otwór przechodni ma odpowiadać zaakceptowanej kolizji.

## 3. SPEC — WIĄŻĄCE: geometria kolizji i traversal

Ekstrakcja konturu jest funkcją kanonicznych komórek, konfiguracji oraz halo sąsiadów. Wynik ma jednoznaczną orientację pętli, otworów, politykę połączeń diagonalnych i właściciela seam. Użycie marching squares wymaga rozstrzygnięcia przypadków siodłowych; użycie krawędzi occupancy wymaga świadomej reprezentacji schodków. Obie metody są dozwolone, o ile spełniają identyczne testy topologii i kontaktów.

Kontur izolowany per chunk bez ghost/neighbor vertices tworzy sztuczne naroża i zaczepy. Przy chain shapes sprawdzić jednostronność i orientację względem wolnej przestrzeni. Nie zakładać, że linia brzegowa wykryje ciało utworzone już wewnątrz solidu: spawn/teleport i zmiana occupancy wymagają dodatkowego testu wnętrza. Nie tworzyć collidera per piksel. Dopuszczalne są granice i ograniczone fragmenty geometrii; dobór dekompozycji zależy od solvera i liczby zmian.

Simplification musi zachować topologię, minimalną grubość podpór i wymagany clearance. Sam limit błędu odległości nie gwarantuje pozostawienia przejścia. Wąska szczelina, cienki most i diagonalny styk są testami obowiązkowymi. Nie upraszczać kolizji według dalekiego LOD wizualnego w aktywnym gameplayu.

TraversalQuery przyjmuje profil możliwości AST, obszar/kierunek, bieżący tryb, tick i rewizję. Zwraca ograniczoną listę kandydatów: FeatureHandle, lokalny punkt/normalną, zakres ważności, typ akcji, dane podejścia/wyjścia i warunki clearance. Indeks geometryczny jest cache, nie autorem mechaniki. Profil zawiera zmierzone rozmiary, zasięgi, prędkości i zdolności postaci; nie kopię niezależnej konfiguracji, która rozjedzie się z AST.

FeatureHandle wiąże epoch/chunk/revision+cechę albo EntityId+lokalną cechę bryły. ValidateHandle przed startem i w istotnych fazach akcji. Usunięcie uchwytu w trakcie montażu daje określone przerwanie/przejście do spadania/utrzymanie innego chwytu zgodnie z AST; nie odwołanie do usuniętego Actor. Po zmianie rewizji można jawnie odszukać semantycznie tę samą cechę, ale nie uznać dowolnej najbliższej krawędzi za dawny uchwyt.

Miejsce styku z AST ustalić przez audyt konsumentów: trace/hit, target transform, montage/root motion, IK, movement mode i zdarzenia animacji. Zachować ręczne POI legacy poprzez wspólny interfejs feature; docelowy system POI v3 powstaje od podstaw w GP-130, bez wymogu migracji wszystkich Blueprintów. Adapter query-only nie może sam naliczać ruchu po solverze.

Przechodniość to skierowany graf akcji dla profilu zdolności. Połączenie geometryczne nie wystarcza dla jednokierunkowego spadku, skoku pod prąd lub powrotu. Walidować reprezentatywne krawędzie faktycznym AST runtime i multiplayerem. Po destrukcji aktualizować dirty część; globalny graf bazowy nie udaje aktualnej dostępności zniszczonej drogi.

## 4. SPEC — WIĄŻĄCE: jobs i gotowość

ChunkLifecycle: Absent → Requested → DataReady → DerivedReady → Active → Retiring → Persisted/Absent. Możliwe stany błędu/retry są jawne. DataReady nie oznacza gotowości do wejścia gracza. PhysicsReady obejmuje sąsiedztwo potrzebne do kontaktów i kotwic, nie sam render mesh.

JobInput zawiera niemutowalne dane oraz DependencyStamp:
WorldId, RegionEpoch, ChunkRevision(s), neighbor/halo revisions, schema/config hashes, OriginId jeśli wynik jest origin-relative, JobGeneration.
JobResult zawiera dokładnie ten stamp, koszt i rozmiar. Commit sprawdza całość; wynik starej epoki nie trafia do cache aktywnego świata. Zadanie origin-independent nie musi być unieważniane samym rebase; kontrakt typu określa tę zależność.

Worker wykonuje czyste obliczenia bez zapisów do UObject lub czynnego b2World. Właściciel domeny instaluje wynik na granicy ticku. Reader widzi snapshot o określonej rewizji. Cancel uniemożliwia publikację wyniku, ale nie kasuje już przyjętej mutacji ani jej trwałego zapisu.

Łączne limity: jobs in flight, bajty wejścia/wyników, commit per tick, zaległość mutacji, ilość historycznych konturów. Priorytet gracza może przerwać przygotowanie niskiego priorytetu, nie transakcję w połowie commit. Zapełnienie kolejki musi zwrócić stan oczekiwania/odmowy i nie blokować głównego wątku nieograniczonym oczekiwaniem.

Zalecenie: tile SoA, bitmask dirty/active, cache statycznych chunków w postaci kompresowanej/paletowej. RLE/kompresja niech dotyczy zimnego stanu, nie każdej operacji na aktywnej komórce. UE Tasks i istniejące pule są pierwszym wyborem; najpierw poprawny pojedynczy writer, potem równoległe przygotowanie.

## 5. SPEC — WIĄŻĄCE: protokół

Handshake: wersja protokołu, schematu, rejestru materiałów i generatora. Klient z niezgodną deterministyczną bazą nie stosuje delt do własnej innej bazy; otrzymuje kompletny stan albo jawne odrzucenie niekompatybilnej wersji.

SnapshotBegin(id, epoch, revision, bytes, digest), ograniczone części z indeksami, SnapshotEnd. Klient zbiera w buforze z limitem i timeoutem, sprawdza kompletność/hash, publikuje atomowo. Delta(baseRevision,newRevision,TxId,commitTick,payload,digest). Duplikat jest no-op; luka lub zły baseHash powoduje żądanie snapshotu. Pakiety nieaktualnej epoki są odrzucane. Nawet przy reliable transport aplikacyjna rewizja pozostaje potrzebna przy reconnect/resubscribe.

Subskrypcja AOI ma generację; opuszczenie i ponowne wejście nie ożywia poprzedniego strumienia. Transakcja wielochunkowa ma manifest uczestników: klient publikuje spójny podzbiór potrzebny do jego domeny dopiero po dostępności wymaganych części i halo. Nie musi otrzymywać całego świata. Late join otrzymuje checkpoint plus późniejsze delty o wyraźnej granicy ticku, nie mieszaninę momentów.

Serwer przyjmuje intencję destrukcji/akcji, sprawdza zasięg, cooldown, własność, aktualny stan i uprawnienia. Klient nie wysyła autorytatywnego „tu nie ma ściany”. Limitować rozmiar requestów, żądania resync, promień AOI i pracę wywoływaną przez nieprawidłowe dane.

Sieć fizyki odwołuje się do GeometryRevisionBundle. Gdy klient nie ma wymaganego bundle, buforuje w ograniczonym oknie albo resynchronizuje; nie przewiduje ruchu przez nieznaną ścianę. Priorytet: geometria potrzebna do kolizji przed detalem renderu. Zdarzenia wizualne można agregować/gubić zgodnie z ich kontraktem, zatwierdzonych mutacji nie.

## 6. SPEC — WIĄŻĄCE: zapis i odzyskiwanie

Zapisywać deterministyczną bazę (seed+wersja+konfiguracja) oraz zmieniony stan/checkpointy; nie trzeba pełnych kopii niezmienionej skały. Zachować wersję generatora dla istniejącego świata albo wykonać zatwierdzoną migrację. „Nowy generator przy następnym load” nie jest migracją.

PersistTxn wiąże terrain revision, transfery do/z DetachedBody, ekwipunku/nagród i RegionEpoch. Crash w połowie nie może odtworzyć zarówno bryły, jak i wyciętej skały. Użyć dziennika write-ahead lub równoważnego protokołu commit/recovery z checksumami, atomowym manifestem checkpointu i odtwarzaniem idempotentnym. Nie zakładać, że dwa niezależne pliki SaveGame zapisane kolejno są jedną transakcją.

Minimalny test: przerwanie po prepare, po zapisaniu części i po commit, potem reconnect oraz ponowne dostarczenie tej samej operacji. Zaakceptowane dane nie znikają przez eviction RAM. Akceptowalne okno utraty ostatnich nieutrwalonych ticków jest jawnym parametrem produktu; trwały loot/unikalna nagroda wymaga silniejszego potwierdzenia niż kosmetyczny detal.

Zalecenie: rozpocząć od małego append-only journal + okresowy checkpoint. Nie budować rozproszonej bazy danych. Silnik embedded/SQLite rozważyć tylko jeśli dostępność platformowa, transakcje i koszty utrzymania uzasadnią go pomiarem; format rekordów aplikacji pozostaje wersjonowany.

## 7. Plan minimalnego wycinka

F-1: dwa chunki po obu stronach x=0, ujemne adresy, rejestr dwóch solidów, odczyt/render w stylistyce Rain World.
F-2: kontur z seam, actual AST capsule/akcja traversal, stabilny feature handle.
F-3: jeden request usunięcia podpory przecinającej seam, przygotowanie async, commit tick, brak starego uchwytu.
F-4: host/client, late join, duplikat/luka/stara epoka, geometria podczas korekty ruchu.
F-5: checkpoint/restart w połowie transakcji, to samo pole i brak podwójnej bryły/lootu.
F-6: benchmark checkerboard/cienkich podpór i eksplozji, nie tylko łatwej prostej ściany.

To wspólny pionowy wycinek GP-030/040/050. Nie rozpoczynać pełnej chemii, pełnego generatora ani frameworka wszystkich materiałów. Taki zakres wcześnie ujawnia koszt interfejsów, który w pierwotnej kolejności groził ujawnieniem dopiero przy destrukcji.
