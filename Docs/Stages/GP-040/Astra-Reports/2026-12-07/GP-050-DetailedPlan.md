# GP-050 — destrukcja, replikacja, late join i restart

2026-12-11, rewizja wykonawcza po CP890/C22. **PLAN_UPDATED / IMPLEMENTATION_NOT_STARTED.** To zadanie planistyczne: nie wykonano implementacji, kompilacji ani testów. Ścieżka katalogu 2026-12-07 pozostaje stałym odnośnikiem; datę aktualności określa ten nagłówek. Plan całego etapu, przygotowany na zlecenie użytkownika. Nie implementować ponownie GP-030 ani zaakceptowanego zakresu GP-040. Zachować obecne J1 field owner, JointRuntime/Boundary, J3 codec/transport/replica, F5 journal/async gate, ActiveSet i material accounting. Wszystkie nowe typy poniżej są specyfikacją, nie deklaracją ich istnienia.

## 1. Zakres i kryterium produktu

Gracz używa narzędzia Sandbox, rzeczywiście usuwa materiał i przechodzi przez otwór; drugi gracz widzi i fizycznie używa tej samej geometrii. Mutacja seam jest atomowa, chwyty 040 tracą lub zachowują ważność według dowodu, nowa krawędź staje się dostępna. Działają resync, reconnect, late join oraz restart z zachowanym terenem. Docelowe odblokowanie narzędzi/progresja jest poza tym etapem; adapter ma już sprawdzać uprawnienia.

Nie obejmuje: piasku, płynów, odłączania brył, chemii, pełnego streamingu wieloregionowego, regeneracji ani zwiększenia liczby graczy do ośmiu jako warunku tego etapu. Interfejsy muszą zachować RegionEpoch/AOI generation i możliwość rozszerzenia rosteru. Pierwsze dołączenie nowego gracza do działającej sesji z wolnym miejscem jest jednak osobnym testem od powrotu poprzedniego gracza.

### 1.1. Przyjęta baza i zakres ponownego użycia

Źródło stanu: [RAPORT-GP040-DO-GP050.md](../../../../../RAPORT-GP040-DO-GP050.md), 2026-12-11. GP-030 zamknięty na `6aa159b0e6e3a15441d4dc5d75a5357eef518f9e`. GP-040 FINAL w zaakceptowanym zakresie: CP890 source `2509a07fb429ca93aa7acaae3872d4ef54866650`; C22 integration `50515297d0cf6481b1bd2290c8b275a4ac863a05`; raport końcowy `750ef0f3d64b6b22e8d4aab94185762841e9d0c3`. Dokumentacyjny main decyzji `14b72e7f488c8e31741375a59cef20f1fd727350` nie zastępuje source pin.

Ponownie użyć nie tylko GP030 J1/J3/F5, lecz także aktualnych zmian GP040 w `J3FieldWireA.h`, `Persistence/PWGv3D2Runtime.cpp`, `JointRuntime32.h` i `JointBoundary32.h`. Ponadto gotowe: `J3TraversalDependency32.h`, `J3GripCutover32.h`, `J3ProjectedCutover32.h`, `J3CutoverCompressionUE.h`, `J3RemovalAuthority32.h`; native providers/clearance/inventory oraz stan akcji/clip/offer/ACK/start i owned cleanup. **Nie wdrażać K40-C od nowa:** podłączyć produktowe mutacje do istniejącego native continuation/abort CP749/760. Nie przepisywać selekcji AST, fizycznego chwytu, NP9 ani IK.

128/10 cm jest domyślny, 256/5 cm eksperymentalny; oba chunk 12,8 m. Zachować oba, X/Z mechanikę, Y wizualne i Pendulum-H. Docelowy wygląd/organiczna generacja to 060, streaming wieloregionowy 070, regeneracja 090, materia/bryły 100–120, tile-property BEAM/platformy i Narrow Passage 130, skala 150, legacy cleanup 170. Zwykła natywna platforma jest odbieraną bazą, RagdollLevel MovingPlatform to pułapka — nie planować jej „naprawy”. Shimmy/corner Y-only pozostaje NOT_APPLICABLE_XZ. Nie rozszerzać rosteru/kompaktowej postawy jako ukrytej zależności 050.

### 1.2. Granice dowodów

C22 PASS = integracja/piny w zaakceptowanym zakresie; nie pełna macierz V40 ani nowy runtime/CI C22. CP749/760 to Body4 TX1→TX2 i utrzymanie udowodnionej zależności, nie gotowa destrukcja produktowa. C17/18 profil/graf: SOURCE+FIXTURE PASS_SCOPED; live compact v3 MP NOT_RUN. R08 ostatniej poprawki Vault5 dotyczy AP-origin **256/5 D3D11**, nie nowego odbioru 128/10 ani każdego klipu. Zachować CP888 release snapshot i jednorazowy CP890 CR RequestInit przy Approach4→Attached3; nie wywoływać init przy każdej mutacji/replay. Lokalny licencjonowany CR_ParkourIK nie odtwarza się sam z Git — przed przyszłym build/runtime integrator sprawdza pin assetu z raportu, nie uruchamia recept bez potrzeby.

Dzisiejsze planowanie nie powtarza tych dowodów. Przyszłe testy są celowane w zmianę 050 i interfejs z 040; nie otwierają ponownie całej macierzy traversal. Dostępne elementy otrzymują status REUSE, nie nowe zadanie implementacji. Braki historycznych narzędzi nie oznaczają braków produkcyjnych.

### 1.3. Pięć niezależnych wyników produktu

| Wynik | Znaczenie i osobny odbiór |
|---|---|
| Destrukcja | autorytatywna intencja narzędzia → usunięcie solid→air → fizyczny otwór, seam i dependency cutover |
| Synchronizacja MP | gracze już przyjęci do tej samej sesji; delty, resync, korekta przez zmianę terenu; **nie** dowód join |
| Ponowne dołączenie | wcześniej uprawniony principal wraca na nowym connection incarnation; odtworzone uprawnienie, nowa generacja possession, brak powtórzenia starego requestu |
| Pierwsze dołączenie w trakcie sesji | nowy principal z prawem JoinNew, nigdy wcześniej nieprzyjęty do tej sesji; wolny slot, nowa rezerwacja, catch-up; **nie** reconnect capability |
| Restart z zachowaniem terenu | nowy proces/session/domain epoch, ten sam trwały WorldId/RegionEpoch/Tx/material; świeże NP mapping, bez odtwarzania starej klatki silnika |

GP-050 implementacyjnie NOT_STARTED. D50-AUTH-DEV zatwierdzona przez użytkownika: kontrolowane sesje deweloperskie, bez Steam/EOS i produkcyjnego auth. Adapter przyjęcia nadal wymaga implementacji; C22 nie dowodzi jego wykonania. Planowanie i opis przyszłych testów nie są zgodą na ich uruchomienie w tym zadaniu.

## 2. Wiążące decyzje

**R50-01 — tylko autorytatywne usuwanie.** Pierwsza produktowa mutacja zmienia solid→air. Dodawanie materiału wymaga osobnego zakresu i polityki przecięcia z ciałami/fazami. Klient wysyła intencję narzędzia; serwer wyznacza komórki i licznik usuniętej materii. Kosmetyczny podgląd nie zmienia kolizji ani wyboru chwytu.

**R50-02 — jeden writer i commit.** Jedna ograniczona kolejka per domena; istniejący JointRuntime/J1 pozostaje właścicielem publikacji. Nie uruchamiać drugiego CAS terenu z RPC narzędzia. Dirty tiles służą redukcji pracy, nie częściowej publikacji uczestników transakcji.

**R50-03 — pełna tożsamość i idempotencja.** RequestKey gameplay = principal + connection incarnation/pawn generation + monotonic sequence + session/domain epoch. Serwer mapuje go na własny unikalny J1 RequestId; klient nie przydziela globalnego TxId. Duplikat otrzymuje ten sam wynik, zmieniony payload pod tym samym ID jest błędem. Stary request poza retencją otrzymuje Expired, nigdy nową mutację. Wynik committed nie zależy od tego, czy klient otrzymał ACK.

**R50-04 — durable przed sukcesem.** Przyjęcie intencji, przygotowanie, trwały commit, aktywacja i ACK to różne stany. Użyć F5 w tej samej ścieżce co gameplay, nie zapisu po fakcie. Po trwałym rozstrzygnięciu nie wolno po timeout wysłać zwykłego Cancelled i kontynuować na starej geometrii. Szczegóły [K50-A](Integration-Contracts.md#k50-a--commit-ack-i-crash).

**R50-05 — negocjacja jawna.** Wersje schema/codec, generator/config, registry/capability profile, ActiveSet, NP/roster profile i limity są przyjętym kontekstem kanału. Rozmiar pakietu ani deklaracja klienta nie wybiera profilu. Zachować legacy bytes. Nowy bootstrap lub rzeczywiście zmieniony schemat ma osobną wersję; nie formatować ponownie gotowej historii akcji GP040; incompatibility daje odmowę lub jawny pełny snapshot, nigdy best effort decode.

**R50-06 — join jest transakcją członkostwa.** Uprawnienie → jedna rezerwacja → nieaktywny/quarantined controller/pawn → field staging i catch-up → przygotowany checkpoint całej domeny → wspólny tick roster/physics/NP → dopiero input-ready. Nie tworzyć drugiego solvera ani wpuszczać kapsuły przed geometrią. Host działa podczas długiego transferu.

**R50-07 — jawne źródło uprawnienia.** W GP-050 obowiązuje zatwierdzona D50-AUTH-DEV (§7): serwerowy grant w kontrolowanym środowisku deweloperskim. Address/UniqueId/OnPossess, klientowski selector ani encryption flag nie są dowodem tożsamości. Poza jawnym profilem Developer zachować odmowę bez właściwego uwierzytelnienia. Nie oznaczać deweloperskiego grantu jako produkcyjnego TrustedSessionClaim. Rezerwacja, powiązanie z kanałem i barrier pozostają wymagane.

**R50-08 — restart oddziela czas od terenu.** WorldId/RegionEpoch/ChunkRevision/Tx i canonical material pozostają trwałe. Nowa sesja/domain epoch oraz mapowanie czasu NP są nowe. Stare nativeOutputFrame nie jest klatką nowego silnika. Nowy jawny bootstrap checkpoint opisuje ponowną aktywację tej samej zawartości bez udawania destrukcji; K50-C.

**R50-09 — bounded recovery.** Transfery, dekompresja, ogon transakcji, leases historii i kolejki mają niezależne limity. Za wolny klient otrzymuje nowszy checkpoint albo kończy próbę dołączenia. Nie spowalnia bez końca hosta i nie zatrzymuje całej historii. Ephemeral partial buffers nie są trwałym światem.

## 3. P50-1 — rzeczywista intencja narzędzia

Input wykorzystuje aktualny Pawn/controller AST. Narzędzie początkowo tylko w opt-in Sandbox, bez zmiany v2 i progresji. Request przenosi ID/sequence, intentTick, ToolDefinitionId/revision, kierunek/cel w origin-independent adresie + bounded local offset. Nigdy listy materiałów, wysokości siły, zasięgu lub kosztu zaufanych klientowi.

Serwer sprawdza aktualny kanał i pawn generation, epoch, dopuszczalne okno ticku, żywą postać, cooldown/rate budget, dostępność narzędzia, profil, zasięg i line of sight. Geometry/history nieobecna = Await/Reject, nie trace do latest z inną interpretacją czasu. Wersja początkowa **bez lag compensation terenu**: autorytatywny pose i materiał z ticku przyjęcia; intentTick służy wykrywaniu starych komend. Zapisać tę semantykę w UI/testach, nie udawać historycznego trafienia.

Rasterizer: przeliczyć zatwierdzony punkt na chunk+local w jednostkach stałoprzecinkowych; wersjonowana reguła kształtu wybiera środki komórek wewnątrz dysku/kapsuły narzędzia, z jednoznacznym <= na granicy. Promień/range pochodzą z ToolDefinition. Zanim mnoży się liczby lub alokuje: sprawdzić bounded lokalny zasięg, pole bounding box i limit komórek. Różnice względem pobliskiego anchor zamiast globalnego chunk*N. Dla dysku x²+z² użyć zakresu gwarantującego brak overflow; nie polegać na przypadkowym zawijaniu int64. Posortować adresy i usunąć duplikaty.

Przepuścić tylko solid z dozwolonym materiałem. Nic do usunięcia = trwały terminalny NoChange bez nowego Tx; koszt narzędzia zgodnie z jedną wersjonowaną polityką, nie przez ponowne RPC. Każdy RemoveCell zawiera serwerowo odczytany expectedOwner/material. Sink dokładnie równy usunięciu; loot/bryły nie powstają w 050.

## 4. P50-2 — współbieżne mutacje i lokalna przebudowa

Order nadaje autorytet na przyjęciu: monotonic domain command sequence. Fair kolejka per principal z limitem requestów/bajtów; deterministyczne rozstrzygnięcie przy tym samym ticku. Na początku jedna przygotowywana mutacja per domena — odpowiada obecnemu J1 maxPendingRequests. Nie budować wielowriterowego scheduler’a przed pomiarem.

Pakiet prepare obejmuje dotknięte chunki oraz **wszystkich właścicieli derived, których halo zależy od zmienionych danych**. Halo→owner reverse index albo bounded sprawdzenie obecnych ownerów. Same komórki mogą być zmieniane tylko w przyjętym obszarze autorytatywnym. Wyjście poza residency/halo = NotReady, nie implicit air i nie ucięcie kształtu na seam.

Dirty microtiles oznaczają zakres odczytu/rastra. Pełny kontur dotkniętego ownera można nadal rebuildować, jeżeli mieści się w budżecie; to preferowany pierwszy krok. Nie wdrażać ryzykownego stitching wielu części konturu bez potrzeby. Konserwatywnie przebudować wszystkie owner contours, których stamp zmienia się przez halo. Indeksy traversal/render korzystają z tego samego wyniku.

Conflict przed trwałością: przygotować ponownie na nowej przyjętej bazie, utrzymując semantykę tego samego requestu i kolejność. Ponownie sprawdzić zasięg/uprawnienia przed seal, nie rozciągać zaufania w czasie nieskończonej kolejki. Nie powtarzać nieskończenie: po skonfigurowanym limicie retry terminalny Busy/Expired. Po durable nie robić rebase mutacji; recovery obowiązkowe.

Kształt przekraczający limit komórek/runów jest odrzucany atomowo, zanim usunięcie stanie się widoczne. Budżet runów zależy od topologii, nie tylko powierzchni. Opcjonalne duże narzędzie jawnie dzieli efekt na serię transakcji z własnymi ID i progressem; nie nazywać tego jedną atomową eksplozją. Początkowe limity przejąć z obecnego ActiveSet (w tym 512 runs), nie zwiększać jako obejście checkerboard.

Commit obejmuje nowy field, topologię Box2D, traversal invalidations/continuations i renderer. Przyjęty obraz nie może trwale wskazywać przejścia przez starą kolizję. Gotowość zasobów GPU i faktyczne wyświetlenie to osobne dowody istniejącego J2; nie stawiać globalnego warunku, że każdy zdalny gracz musi już pokazać klatkę, zanim serwer zapisze mutację.

## 5. P50-3 — normalna replikacja i resync

Rozszerzyć istniejące J3FieldWire/AuthorityPeer/ReplicaDomain; nie nowy RPC świata. Delta niesie baseTx/baseHash, nową rewizję/Tx, commit tick, pełny manifest uczestników i checksumę. Przesyła zmiany pola, nie meshe/kontury. Klient odbudowuje deterministyczne derived i porównuje zobowiązanie geometrii przed publikacją. Fragmenty transportu nie są fragmentami commit.

Uszeregować strumień per subscription generation. Odebranie n+2 bez n+1: ograniczony bufor i żądanie luki/snapshot; nigdy zastosowanie do dowolnej obecnej bazy. Identyczny duplikat jest no-op, sprzeczna treść pod tym samym ID = błąd kanału. Stara epoka/generation/serial nie może wyczyścić nowego stage.

Obecne logical payloads 1/4 MiB oraz 16 KiB parts nie są rozmiarem bezpiecznego reliable bunch. Zachować małe paced fragments i okno ACK; zbadać tylko dodane komunikaty. Priorytet input/correction nad bulk field. Brak postępu wygasza transfer; duplikat nie odnawia timeoutu. Kompresja sprawdza rozmiar wyjściowy przed alokacją i sumę po dekodowaniu.

AOI w 050 to interfejs jednej bounded aktywnej domeny: BeginSubscription(generation, owner manifest, full halo), leave/cancel, resubscribe. Nie implementować GP-070. Jeśli transakcja dotyka więcej chunków niż interesują klienta, przekazać cały wymagany closure dla jego domeny albo ponowić subscription; nie publikować połowy seam. Budżety i overflow/backpressure jawne.

## 6. P50-4 — spójny catch-up i aktywacja nowego członka

Zachować istniejący kontrakt K50-B z [Integration-Contracts.md](Integration-Contracts.md); to specyfikacja do integracji, nie deklaracja gotowej implementacji join. Osobno są: ContentCheckpoint (immutable terrain cut), JournalTail (kolejne transakcje), DomainActivationCheckpoint (żywe bodies/joints/roster/actions i mapping NP). Jeden starszy field snapshot nie uprawnia do użycia najnowszego body state bez dowodu ich zgodności.

Główne stany: VerifiedReserved → Quarantined → Transferring → CatchingUp → ReadyForBarrier → ActivationSent → Active. Timeout/disconnect przed Active zwalnia dokładnie swoją rezerwację i bufory; callback starej generacji nie usuwa nowszej. Host może odmówić join przy za dużej dynamice/długim ogonie, zachowując obecną sesję.

Nie podmieniać rosteru w istniejącym solverze przez stworzenie drugiego NativeJoinOwner. Wykorzystać obecny owner Attached i rozszerzyć jego przygotowaną transakcję członkostwa. Branches structuralOccupied są ochroną przed drugim właścicielem, nie przeszkodą do usunięcia. Spawn capsule przechodzi rzeczywisty clearance i przyjętą geometrię. Brak bezpiecznej pozycji = oczekiwanie/odmowa, nie teleport do solidu.

Nowy klient nie przewiduje zanim dostanie terminalny activation checkpoint z dokładnym mapping NP. Host nie ufa klientowskiemu READY jako dowodowi fizycznego zainstalowania świata — READY dowodzi jedynie gotowości do wysłania autorytatywnej aktywacji; serwer waliduje wszystkie ID i aktywuje sam.

## 7. P50-5 — deweloperskie przyjęcie przed spawn

**D50-AUTH-DEV — ZATWIERDZONA przez użytkownika 2026-12-11.** GP-050 odbieramy w kontrolowanych sesjach deweloperskich. Nie wdrażać Steam, EOS, własnych kont ani kryptografii. Produkcyjne auth pozostaje NOT_IMPLEMENTED i nie blokuje funkcjonalnego odbioru GP-050. Przed dostępem spoza kontrolowanego środowiska potrzebna będzie odrębna integracja auth. Ta decyzja zastępuje wcześniejszy wymóg wyboru providera w D50-AUTH, nie osłabia autorytetu świata.

### 7.1. Minimalny kontrakt przyjęcia

- Profil `Developer` jest jawny, domyślnie wyłączony i niedostępny w konfiguracji produkcyjnej. Domyślny transport prób lokalnych: loopback; zamknięty zaufany LAN wyłącznie po jawnej konfiguracji operatora. Adres sieciowy sam nie uwierzytelnia gracza. Przyjmujemy zaufanie do uczestników tego środowiska, nie odporność na podszywanie się przez jego złośliwego uczestnika.
- Jeden ograniczony rejestr grantów po stronie serwera, zasilany lokalnie przez operatora/launcher, nigdy z klientowskiego RPC. Wpis: `grantId`, server-assigned `principal`, `JoinNew|ReconnectExisting`, session/domain epoch, profile, expiry, generation oraz stan Pending/Bound/Consumed/Revoked. To nowe pola kontraktu, nie deklaracja gotowego typu.
- Klient przekazuje niesekretny selector `grantId`. Selector wybiera uprzednio przyznane prawo; nie tworzy principal ani prawa i nie jest sekretem uwierzytelniającym. Nie budować usługi wydawania tokenów. Granica bezpieczeństwa to kontrolowana sesja i lokalny operator.
- PreLogin wykonuje dostępne wczesne odmowy. W Login, **przed Super::Login i stworzeniem controller/pawn**, adapter uzyskuje rzeczywisty NewPlayer/UNetConnection, sprawdza profil i Pending grant, wiąże go z exact weak connection index+serial i atomowo rezerwuje jedno miejsce. Sam Address/UniqueId nie wystarcza do tego powiązania. Brak lub inny typ połączenia odrzucić tą ścieżką; lokalny host używa dotychczasowej ścieżki właściciela, nie fikcyjnego zdalnego connection.
- Ten sam server-owned record z jawnym `source=Developer` przechodzi reserve→quarantined possession→attach. Nie fałszować produkcyjnego VerifierDelivery/TrustedSessionClaim i nie zdejmować ich guardów globalnie. Jeżeli obecny typ wymaga produkcyjnego dowodu, dodać wąski, jawnie ograniczony adapter do wspólnego wejścia reservation. Nie tworzyć drugiego NativeJoinOwner ani drugiej reservation po possession.
- Binding jest jednorazowy. Powtórzenie callbacku dla tego samego związania może zwrócić istniejącą reservation, nigdy stworzyć nowej. Inny kanał, wygasły/cofnięty grant, błędna epoka/profil lub brak grantu = odmowa. Nieudany Login/disconnect kończy grant i zwalnia tylko własną reservation; kolejna próba wymaga nowego grantu. Stary callback nie unieważnia nowej generacji.
- JoinNew tworzy nowy principal, nieobecny dotąd w sesji, i wymaga wolnego slotu. ReconnectExisting wskazuje istniejący principal; dopiero po wycofaniu starego kanału/possession może przyznać nową connection/pawn generation. Nie duplikować ciała, nie resetować domeny hosta. Istniejący produkcyjny reconnect capability pozostawić bez osłabiania; w Developer źródłem prawa jest nowy lokalny grant.
- Granty są efemeryczne: nie zapisywać ich w WAL świata. Restart procesu wymaga nowych grantów i nowej session/domain epoch, zachowując teren oraz trwałe rozstrzygnięcia D3/F5. Stare requesty/input nie odzyskują prawa wykonania dzięki ponownemu przyjęciu.

### 7.2. Granice odbioru

A1/A2 mają sprawdzić prawdziwe nowe połączenie, jedno powiązanie i jedną rezerwację; J3 oraz J4 osobno rzeczywisty reconnect i pierwszy join podczas działania hosta. Obowiązuje pełny catch-up field/physics/actions/roster/NP przed input-ready. Przypadki negatywne: brak grantu także na loopback, wygasły/cofnięty grant, ponowne użycie na innym kanale, stara generacja i wyłączony Developer. Żaden nie może aktywować gameplayu ani skasować nowszej rezerwacji.

Raport końcowy: `functional join/reconnect: PASS w profilu Developer` tylko po dowodzie; `production authentication: NOT_IMPLEMENTED / poza odbiorem GP-050`. Nie zastępować realnego join testem samego rejestru. H4 CP37 pozostaje mapą seam, nie obowiązkiem budowy zewnętrznego auth ani instrukcją ponownego użycia starego wrappera.

## 8. P50-6 — trwałość i świeży bootstrap po restarcie

Użyć F5Journal/DurableOwner/AsyncCommitGate. Raport wejściowy wskazuje pozostające specjalizacje testowe (nie wykonywano nowego odczytu kodu w tym zadaniu): ledger dwóch materiałów, replay receipt tx==2, ograniczone fixture/admission. Wykonawca ma uogólnić **konkretne pozostałe granice** w bazie C22, a nie zastąpić journal innym frameworkiem; jeśli przydzielony fragment jest już ogólny, przejmuje jego dowód i nie implementuje go ponownie. Trwały sink = posortowane stable MaterialId→count, z limitem liczby wpisów i overflow check; zmiana formatu wymaga wersji/migracji, nigdy reinterpretowania starej tablicy.

K50-C rozdziela treść od osi czasu. Zapis minimalny: pełny checkpoint regionu/epoki + kolejne kanoniczne transakcje, hash-chain/integrity, dedup/highwater i konfiguracja. Nie wymaga trwałego zapisu każdej klatki postaci. Po restarcie postacie respawnują zgodnie z zatwierdzonymi regułami bezpiecznej pozycji i nową generacją; pełne wznowienie akcji w połowie montażu jest poza minimalnym zakresem. Świat i zużyta materia pozostają identyczne.

Write→flush→atomowa publikacja manifestu w tym samym systemie plików. Zachować poprzedni kompletny checkpoint do bezpiecznej rotacji. Przed usunięciem segmentu WAL: nowy manifest trwały, zawiera head/hash/dedup, brak lease odbiorcy wymagającego segmentu lub dostępny zastępczy snapshot. Nie używać cleanup do naprawy niezgodnego hash. Odróżniać urwany niezatwierdzony ogon od uszkodzenia środka zatwierdzonego łańcucha.

Po crash między durable a ACK ponowienie requestu odzyskuje committed outcome. Przy checksum error lub braku zaufanego acknowledged witness zachować dotychczasowe fail-closed; nie obniżać trwałego highwater do ostatniego wygodnego pliku. Semantykę niezależnego witness z F5 opisać w produkcyjnym adapterze: ma być trwałym lokalnym commit/manifest record zgodnym z polityką crash, nie argumentem CLI wymyślonym przez testera. Ochrona przed administracyjnym cofnięciem wszystkich plików wymaga zewnętrznego witness i nie jest obiecywana przez sam lokalny WAL.

## 9. Małe zadania wykonawcze — rejestr przydziałów

Status wszystkich poniższych zadań: **PLANNED / NOT_RUN**, nie wyniki testów. Sekcje P50-1…7 starego planu pozostają grupami tematycznymi; trwałe ID konkretnych przydziałów mają postać `050-D1`. Nie tworzyć osobnego zespołu dla każdej karty. Jedna karta = jedna ograniczona zmiana albo jeden konkretny odbiór. Każda może być przekazana innemu wykonawcy po zapisaniu wyniku i zależności.

Każdy wykonawca czyta §1, swoją kartę, jej sekcję P50 i tylko wskazany kontrakt K50 z istniejącego Integration-Contracts. Jako mapę kodu wykorzystuje końcową tabelę raportu. Przed edycją otwiera aktualny fragment C22, nie historię checkpointów. Jeśli funkcja już spełnia kartę, dostarcza odnośnik do kodu/dowodu i brakującą integrację zamiast drugiej implementacji. Odbiór dotyczy exact integration source i profilu, nie nazwy gałęzi.

Wspólny format przekazania: ID karty, pliki/delta i hash/source pin, użyte kontrakty/wersje, konkretne callsites, konfiguracja testu, oczekiwane→rzeczywiste, wynik z zakresem, brakujące elementy i następne ID. Nie dokładać wielostronicowej chronologii. Nowe limity liczbowe wpisuje się do jednej konfiguracji i raportu; test sprawdza realnie przyjęte wartości, nie wymyślone uniwersalne SLA.

### Destrukcja — P50-1/2

#### 050-D1 — wejście narzędzia i autoryzacja intencji
- **Cel:** jeden istniejący input Sandbox postaci hosta/AP daje intencję narzędzia; odbiorca serwerowy weryfikuje tożsamość, generację, profil, cooldown, zasięg i LOS. Jeszcze bez edycji pola.
- **Ponowne użycie:** Pawn/controller AST, istniejący ingress właściciela, `J3RemovalAuthority32.h`, native provider/inventory/clearance. Nie nowy kontroler ani kanał stanu świata.
- **Zależności:** zaakceptowana baza C22; §3. Wersjonowane parametry narzędzia Sandbox ustala wykonawca z istniejących danych, nie klient.
- **Wynik:** mała delta input→validated intent oraz tabela odmów; kontrakt wyjścia dla D2/D3. Serwerowy tick przyjęcia, bez terrain lag compensation.
- **Test odbioru:** po jednym prawidłowym wejściu host/AP dokładnie jedna zwalidowana intencja; zły pawn/epoch, przekroczony zasięg, przeszkoda LOS i cooldown dają zero przyjętych intencji oraz zero zmian Tx. Nie wywoływać bezpośrednio tylko helpera jako dowodu inputu.

#### 050-D2 — kanoniczny kształt i lista usunięć
- **Cel:** przekształcić zwalidowaną intencję w ograniczoną, posortowaną listę solid→air z expected stamps i dokładnym sink.
- **Ponowne użycie:** adresowanie/Material Field/registry GP030, istniejący raster jeśli odpowiada narzędziu, Request/RemoveCell J1; §3 bez drugiego formatu komórek.
- **Zależności:** kontrakt D1; implementacja czysta może powstawać równolegle z podłączaniem inputu.
- **Wynik:** funkcja prepare request, testowe oczekiwane zestawy adresów, reguła granicy kształtu i limity; NoChange bez Tx.
- **Test odbioru:** oba profile, ujemny seam, granica kształtu, mieszane materiały, pusta przestrzeń i przekroczenie limitu: dokładna zgodność listy i sink z ręcznie określonym fixture, zero duplikatów, zero overflow/ucięcia na seam, brak częściowej listy dla błędu.

#### 050-D3 — identyfikator i powtarzalny wynik requestu
- **Cel:** odwzorować principal/incarnation/pawn generation/sequence/epoch na serwerowy J1 RequestId, zachować wynik i watermark.
- **Ponowne użycie:** J1 retained outcomes i istniejące dedup/highwater F5; §2 R50-03 oraz K50-A. Nie tworzyć drugiego ledger transakcji.
- **Zależności:** pola tożsamości D1; może postępować równolegle z D2.
- **Wynik:** adapter kluczy/wyników z bounded retencją i opis trwałych pól dla R1; NoChange/cost mają jedno rozstrzygnięcie.
- **Test odbioru:** 10 identycznych dostarczeń jednego requestu daje najwyżej jeden Tx i jeden koszt; zmieniony payload pod tym samym ID odrzucony; request wypchnięty z cache oraz ze starej generacji nigdy nie wykonuje się ponownie. Pending nie jest Success.

#### 050-D4 — kolejka i pełna closure przygotowania
- **Cel:** podłączyć bounded kolejkę do istniejącego writera i objąć prepare wszystkich ownerów zależnych od zmienionego halo.
- **Ponowne użycie:** JointRuntime/J1/ActiveSet/worker przygotowania; §4. Jedna przygotowywana mutacja na domenę jako punkt wyjścia, pełny kontur dotkniętego ownera zamiast nowego stitching.
- **Zależności:** D1/D2/D3.
- **Wynik:** wejście kolejki, polityka kolejności/fairness/retry i lista stamps closure; nie publikować tutaj drugiego CAS.
- **Test odbioru:** dwa przecinające się requesty + zmiana halo dają jednoznaczną kolejność i brak utraconej aktualizacji; kolejka nigdy nie przekracza skonfigurowanych count/bytes, retry kończy się w limicie; brak halo i >512 runs odrzucone atomowo. Nie zwiększać limitu dla PASS.

#### 050-D5 — produktowa aktywacja przez J1/J3/F5
- **Cel:** doprowadzić przygotowaną mutację do istniejącego durable→active→ACK, bez oddzielnego save po fakcie.
- **Ponowne użycie:** JointBoundary, F5AsyncCommitGate/receipts, aktualne GP040 projected/grip cutover i renderer; K50-A. Zachować rozróżnienie ResourcesReady/DisplayedFrame.
- **Zależności:** D4, R1 dla usunięcia ograniczeń fixture formatu; bieżący kompilowalny punkt integracji.
- **Wynik:** jeden realny callsite commit i odpowiedź narzędzia z Tx/outcome; poprawne terminalne błędy przed/po durable.
- **Test odbioru:** co najmniej trzy kolejne mutacje (wyjście poza TX2), w tym seam: każdy Success ma zgodne durable/published receipts i field/physics/render revision; zero sukcesów przed durable, zero częściowych seam. Spóźnione IO nie aktywuje starego stamp w innym ticku ani nie zwraca Cancelled po durable.

#### 050-D6 — mutacja produktu na istniejącej akcji AST
- **Cel:** skierować usunięcie D5 do już zaimplementowanych dependency continuation/abort, nie implementować chwytu ponownie.
- **Ponowne użycie:** J3TraversalDependency/GripCutover/ProjectedCutover, NativeDependencyAdmission/VaultDependency, historia akcji i owned IK; CP749/760 jako baza zakresowa.
- **Zależności:** D5; §1.2 i istniejący K40-C tylko jako kontrakt, bez nowej implementacji.
- **Wynik:** połączenie produktu z istniejącą invalidacją oraz dokładne przypadki regresji tego połączenia.
- **Test odbioru:** usunięcie pod dłonią → jeden release przed dalszym napędem; odległy koniec run → utrzymanie wyłącznie z proof; usunięte landing/clearance → właściwy abort; nowa krawędź dostępna po commit. Replay przez te ticki: zero podwójnych skutków. Użyć znanych profili/przypadków 040, nie całej macierzy animacji.

### Synchronizacja już przyjętych graczy — P50-3

#### 050-M1 — zgodność wersji i admission profilu
- **Cel:** spiąć nowe pola intencji/checkpointu z aktualnym handshake, zachowując istniejące NP9/compact/cutover.
- **Ponowne użycie:** J3 admission/versioned profile, J3FieldWire i bounded codec. §5/R50-05; bez wymiany starszego modułu kopią z 030.
- **Zależności:** baza C22; uzgodnione wejścia D1/D3 i R1 przed zmianą współdzielonego ABI.
- **Wynik:** tabela obsługiwanych wersji i mała delta negocjacji/decode. Schemat niezmieniony przez zadanie pozostaje bez nowej wersji.
- **Test odbioru:** właściwy profil przyjęty; osobno błędne schema/config/generator/registry/action profile odrzucone lub dostają wyraźnie kompatybilny snapshot. Zero interpretacji nowych bytes jako starego formatu; brak selection profilu według długości pakietu.

#### 050-M2 — delty z nowych mutacji i kolejność
- **Cel:** użyć istniejącego transportu dla kolejnych produktowych Tx i ich pełnych manifestów, z lokalnym odbudowaniem derived.
- **Ponowne użycie:** J3AuthorityUE/ReplicaUE/ReplicaDomain, J3FieldWire oraz aktualny compact/cutover; nie transfer mesha.
- **Zależności:** D5, M1.
- **Wynik:** podłączony strumień delta/outcome z baseTx/hash i testowymi fault points w istniejącym harness.
- **Test odbioru:** trzy kolejne Tx; duplikat, n+2 przed n+1 i inny payload pod tym samym ID: żadna delta nie trafia do złej bazy, każda aktywacja ma równy root/geometry digest po obu stronach. Host i AP zachowują poprawny NP przez seam commit.

#### 050-M3 — resync, subscription i budżet transferu
- **Cel:** odzyskać tę samą już przyjętą sesję po luce/niezgodnej bazie, ograniczając bufory i tempo.
- **Ponowne użycie:** existing snapshot assembler, transfer serial/generation, paced fragments/ACK, compression bounds; AOI tylko jedna aktywna domena, bez GP070.
- **Zależności:** M2.
- **Wynik:** kompletne wywołanie resync oraz przyjęte limity count/bytes/time; nie nowy owner świata.
- **Test odbioru:** loss/jitter/out-of-order i resubscribe w obu profilach dają zgodny snapshot i dalszy poprawny Tx; stary serial/generation nie usuwa nowego stage. Bomb/overflow odrzucone przed dużą alokacją, duplikaty nie przedłużają deadline, szczyt buforów ≤ limity. To nadal nie test reconnect/late join.

### Auth i granica przed spawn — P50-5

#### 050-A0 — konfiguracja zatwierdzonego profilu Developer
- **Cel:** przełożyć już zatwierdzoną D50-AUTH-DEV na konkretną konfigurację i wejście lokalnego rejestru. Nie pytać ponownie o Steam/provider.
- **Ponowne użycie:** obecny GameMode Login i mapa registry/reservation z H4 CP37; §7 jako jedyny kontrakt źródła uprawnień.
- **Zależności:** brak; decyzja użytkownika zamknięta.
- **Wynik:** wskazanie flagi profilu, lokalnego miejsca wczytania ograniczonej listy grantów i callsite przed Super::Login; domyślne wyłączenie i blokada konfiguracji produkcyjnej.
- **Odbiór mierzalny (przegląd):** każde z czterech pól: flaga, źródło lokalne, limit rejestru, callsite ma konkretny symbol/konfigurację; zero nowej usługi auth i zero klientowskiego issuance. A1 implementuje ten kontrakt.

#### 050-A1 — serwerowy grant i jedno powiązanie z kanałem
- **Cel:** wdrożyć minimalny bounded rejestr Developer według §7, z osobnymi JoinNew/ReconnectExisting i jawnym źródłem prawa.
- **Ponowne użycie:** istniejące server-owned reservation/observe, profile M1; nie własna kryptografia ani produkcyjny provider.
- **Zależności:** A0, M1.
- **Wynik:** lokalne zasilenie rejestru, jednorazowe bind/consume/revoke, kontrola session/profile/expiry/generation i exact connection; produkcyjna walidacja nienaruszona.
- **Test odbioru:** poprawny grant na realnym nowym kanale wiąże się raz; brak grantu nawet na loopback, wygasły/cofnięty, inny kanał, stara epoka i Developer off odrzucone. Duplikat callbacku nie tworzy drugiej reservation. Próba klientowskiego stworzenia uprawnienia nie ma dostępnej ścieżki.

#### 050-A2 — jedna rezerwacja PreLogin/Login→possession
- **Cel:** przenieść jedną serwerowo zatwierdzoną reservation Developer przez login i quarantined possession, bez aktywnego inputu.
- **Ponowne użycie:** aktualny GameMode Login, J3NativeRegistry/JoinOwner oraz existing Attached owner. Zachować structuralOccupied; nie wywoływać post-possession seam jako producenta pre-spawn.
- **Zależności:** A1; kontrakt aktywacji K50-B.
- **Wynik:** minimalna delta reserve→attach, anulowanie dokładnej reservation i cleanup po timeout/logout.
- **Test odbioru:** jeden poprawny login = jedna reservation i jedno attach; przerwanie przed/po spawn nie zostawia aktywnego body/input ani wycieku reservation. Opóźniony callback starego kanału nie kasuje nowszej rezerwacji. Odmowa następuje przed aktywnym gameplayem.

### Wspólny catch-up, potem dwa odrębne przyjęcia — P50-4/5

#### 050-J1 — przypięty checkpoint i ograniczony ogon
- **Cel:** przygotować spójny ContentCheckpoint z tail od baseTx+1 bez szczeliny, podczas gdy host nadal mutuje świat.
- **Ponowne użycie:** immutable field lease, istniejący journal/transport, manifest i serial; K50-B. Nie przechowywać drugiej pełnej historii świata.
- **Zależności:** M2, R1. Może postępować bez gotowego A1/A2 na poziomie serwerowego staging; nie dowodzi wtedy native join.
- **Wynik:** owner-side capture+tail i klientowy staging, obsługa overflow/nowego checkpointu.
- **Test odbioru:** mutacja dokładnie na granicy capture jest w bazie albo tail, nigdy w żadnym/obu jako dwa skutki; trzy kolejne Tx podczas transferu kończą się tym samym head/hash. Tail/leases ≤ przyjęty budżet; overflow uruchamia ograniczony restart transferu, host nadal działa.

#### 050-J2 — wspólny barrier roster/physics/field/actions/NP
- **Cel:** dołączyć przygotowaną reservation do istniejącej domeny na jednym autorytatywnym ticku, dopiero potem dopuścić input.
- **Ponowne użycie:** prepared membership/Attached owner, domenowe receipts, snapshot ciał/joints, GP040 action/clip/dependency i sprawdzony reset/mapping NP; K50-B.
- **Zależności:** J1, A2, D6. Jeden integrator współdzielonego ownera.
- **Wynik:** DomainActivationCheckpoint i jedna ścieżka commit/ACK/admission, bez nowego solvera. Krótka rezerwacja terrain commit ma timeout; nie zatrzymuje hosta na czas całego transferu.
- **Test odbioru:** input przed barrier odrzucony; aktywacja ma wspólny field head, roster, body/constraint/action stamp i mapping. Zanik kanału przed/po aktywacji sprzątany właściwą ścieżką, bez cofnięcia hosta i bez teleportu do solidu. READY klienta nie omija walidacji serwera.

#### 050-J3 — ponowne dołączenie uprawnionego gracza
- **Cel:** zakończyć ścieżkę ReconnectExisting w tej samej żywej sesji po zerwaniu połączenia.
- **Ponowne użycie:** istniejący lifecycle principal/retirement, nowy grant ReconnectExisting A1, A2/J1/J2, dedup D3, resync M3; bez świeżej domeny dla samego klienta.
- **Zależności:** J2, M3.
- **Wynik:** kompletna obsługa reconnect wraz z realnym scenariuszem; pin exact nowej connection/pawn generation.
- **Test odbioru:** po destrukcji i rozłączeniu ten sam uprawniony principal wraca na nowym kanale, otrzymuje aktualny teren, wykonuje nową mutację. Stare capability/request/input/callback nie wykonują drugiego skutku. Host nie resetuje świata, nie ma podwójnej kapsuły. Oddzielny wynik od J4.

#### 050-J4 — pierwsze dołączenie nowego gracza w trakcie sesji
- **Cel:** przyjąć principal, który nigdy wcześniej nie należał do tej sesji, na podstawie JoinNew do wolnego wspieranego slotu.
- **Ponowne użycie:** serwerowy grant JoinNew A1, pojedyncza reservation A2 i wspólny catch-up/barrier J1/J2; nie reconnect capability starego gracza.
- **Zależności:** J2, M3; nie wymaga zwiększenia rosteru do 8 ani naprawiania compact posture.
- **Wynik:** ścieżka JoinNew i oddzielny realny scenariusz pierwszego join po destrukcji.
- **Test odbioru:** nowy principal z JoinNew przyjęty do już zmienionego świata, bez JoinNew/bez wolnego slotu odrzucony przed aktywnym spawn. Po barrier widzi i przechodzi ten sam otwór oraz wykonuje nową poprawną mutację. Brak wcześniejszej sesji tego principal zapisany w fixture; reconnect PASS nie zastępuje wyniku.

### Trwałość i restart — P50-6

#### 050-R1 — uogólnienie istniejącego formatu F5
- **Cel:** usunąć tylko pozostałe ograniczenia fixture (np. ledger dwóch materiałów, replay tx==2), zachowując wersjonowanie i zgodność odczytu.
- **Ponowne użycie:** bieżący F5Journal/DurableOwner/PWGv3D2Runtime po C22, canonical root/hash i sink; §8/K50-C.
- **Zależności:** definicja durable outcome/highwater D3; uzgodnienie wersji z M1 przed wspólną edycją.
- **Wynik:** mała delta formatu/adaptacji plus jawny sposób czytania starej wersji lub odmowy/migracji. Brak zmian danych użytkownika.
- **Test odbioru:** isolated zapis/odczyt >2 Tx oraz co najmniej trzech stabilnych MaterialId zachowuje exact material counts/root/ledger/highwater. Nieznana wersja/registry i overflow odrzucone; stare fixture nadal mają wyraźnie poprawny decode albo udokumentowaną odmowę, nie reinterpretację bytes.

#### 050-R2 — odzyskanie rozstrzygnięć po przerwanym commit
- **Cel:** potwierdzić i uzupełnić istniejący WAL recovery na produktowej ścieżce D5, bez budowania nowego journal.
- **Ponowne użycie:** F5 flush/manifest/receipt/witness, fail-closed i dedup; K50-A, §8. Jeśli kod już spełnia przypadek, wystarczy celowany dowód.
- **Zależności:** R1, D5.
- **Wynik:** właściwe fault points/recovery adapter i tabela rozstrzygnięć: przed durable, po durable/przed publish, po publish/przed ACK, po ACK.
- **Test odbioru:** w każdym przypadku odzyskany head i outcome odpowiadają K50-A; ponowienie requestu daje zero podwójnych usunięć/kosztów. Urwany niezatwierdzony ogon naprawialny zgodnie z kontraktem; uszkodzony zatwierdzony środek daje odmowę, nie cichy rollback. Tylko izolowane zapisy.

#### 050-R3 — świeża aktywacja domeny nad odzyskanym terenem
- **Cel:** uruchomić nowy proces/session/domain epoch na zachowanym świecie i umożliwić dalszy normalny MP/Tx.
- **Ponowne użycie:** F5 recovered content, bieżące staging/derived, istniejący bootstrap NP oraz kontrakt K50-C; nie zmieniać starego rootHash ani archived nativeOutputFrame w miejscu.
- **Zależności:** R2, M1, J1 (wspólne content staging). Nie zależy od wybranego auth dla dołączenia do już aktywnej sesji.
- **Wynik:** checked CheckpointActivation/fresh mapping w istniejącym ownerze, bezpieczny nowy spawn; trwałe pole i efemeryczna oś NP rozdzielone.
- **Test odbioru:** zapisać >2 Tx, zamknąć proces, uruchomić nowy: WorldId/RegionEpoch/ChunkRevision/Tx/material/ledger zachowane, domain epoch i mapowanie NP świeże. Gracze początkowej pary po nowym bootstrap przechodzą zapisany otwór i wykonują kolejny Tx. Nie przywracać starej akcji w połowie montażu; terrain-only recovery nie zalicza tego testu.

#### 050-R4 — rotacja checkpointu i retencja ogona
- **Cel:** ograniczyć zapis/retencję bez utraty potwierdzonych transakcji lub danych aktywnego catch-up.
- **Ponowne użycie:** istniejący manifest, WAL, lease i checkpoint; bez regeneracji GP090 i bez cleanup legacy.
- **Zależności:** R2, J1.
- **Wynik:** bounded compaction/rotation i warunek bezpiecznego zwolnienia segmentu; ewentualny odbiorca przechodzi na nowy checkpoint.
- **Test odbioru:** crash przed/po zamianie manifestu oraz aktywny odbiorca starego tail: zawsze dostępny kompletny acknowledged head i dedup; zero usunięć nadal wymaganych danych bez zastępczego snapshotu; po zwolnieniu odbiorcy retencja wraca do przyjętego limitu.

### Integracja i odbiór — P50-7

#### 050-I1 — pierwszy pionowy wycinek produktu dla przyjętej pary
- **Cel:** połączyć narzędzie, trwały commit, MP i reakcję istniejącego AST niezależnie od ukończenia adaptera przyjęcia nowego gracza.
- **Ponowne użycie:** wyniki D/M/R2 i zaakceptowane mechaniki 040; nie pełny rerun V40.
- **Zależności:** D6, M3, R2.
- **Wynik:** jedna przypięta integracja i krótki scenariusz host/AP: intencja→otwór→przejście→utrata/zachowanie chwytu→resync→kolejna mutacja; tabela opóźnień i bytes delta/snapshot.
- **Test odbioru:** 128/10 jako domyślny: obie role inicjują zmianę, obie przechodzą wspólny otwór, seam i resync mają zgodne receipts. 256/5: celowany seam/transport/dependency case zachowuje działanie. Dla ostatniej poprawki Vault5 odwołać się do 256/5 D3D11 R08; nie przypisywać tej próbie dowodu 128/10. Zero dodatkowych Actorów per edge i podwójnych release; koszty zapisane z konfiguracją.

#### 050-I2 — oddzielne odbiory końcowe i przekazanie do 060/070
- **Cel:** zebrać ukończone wyniki bez rozszerzania ich znaczenia i bez ponownego audytu 030/040.
- **Ponowne użycie:** dowody I1/J3/J4/R3/R4 i raport wejściowy z granicami C22; właściwe wiersze dotychczasowego Acceptance.
- **Zależności:** I1, J3, J4, R3, R4; zatwierdzona D50-AUTH-DEV (§7).
- **Wynik:** raport pięciu wyników §1.3 w profilu Developer oraz osobne production auth NOT_IMPLEMENTED, source/build/asset pins, pozostające NOT_RUN/DEFERRED i kontrakty przekazania. Użytkownik odbiera etap; plan nie nadaje sam statusu FINAL.
- **Odbiór mierzalny:** każdy z pięciu wyników ma własny realny dowód i ograniczenie; zero użycia reconnect jako dowodu JoinNew, terrain-only jako restart live, proxy jako autonomous replay, C22 jako blanket PASS. Brak jednego wymaganego wyniku pozostawia ten zakres OPEN, nie usuwa dowodów pozostałych. Do 060: aktualne materiały/profile/graf i skutki destrukcji; do 070: subscription generation/closure/budżety — bez implementacji tych etapów.

## 10. Kolejność, równoległość i punkty integracji

| Fala | Prace możliwe równolegle | Warunek następnej fali / integracja |
|---|---|---|
| 0 — przydział | D1, wstępny kontrakt D3, A0; M1 rozpoznaje wyłącznie używane wersje | przydzielony source C22 i przyjęte granice wejść; bez nowego audytu lub testów bazowych dla samego rozpoczęcia |
| 1 — czyste przetwarzanie | D2, D3; po kontrakcie D3: R1; M1 domyka uzgodnienie wersji | **IP1:** typy/wersje intake, RequestId/outcome i trwałe pola są zgodne; jeden integrator scala dotknięte wspólne deklaracje |
| 2 — mutacja | D4→D5→D6; A1→A2 po konfiguracji A0 | **IP2:** D5 łączy istniejący writer z F5/GP040 cutover. Zmiany Runtime32/JointBoundary nanosi jeden właściciel integracji, nie dwa równoległe overlay |
| 3 — sieć i recovery | po D5: M2→M3 oraz R2; po M2/R1: J1 | **IP3:** M2/R2 mają jeden uzgodniony head/outcome; I1 może zamknąć zwykły MP niezależnie od auth join |
| 4 — odrębne lifecycle | J2 po J1/A2/D6; R3 po R2/M1/J1; R4 po R2/J1 | **IP4:** J2 i R3 współdzielą content staging, lecz nie session epoch/NP anchor. Wspólne callsites scalać seryjnie |
| 5 — konkretne odbiory | J3 i J4 po J2/M3, R3/R4; I1 jeśli jeszcze otwarte | niezależne scenariusze/raporty, realne UE/build sloty współdzielone tylko według aktualnych zasad, nie dwa procesy nad tym samym stanem |
| 6 — przekazanie | I2 | pięć osobnych wyników produktu i jawne ograniczenia; decyzja użytkownika o zakończeniu |

„Równolegle” oznacza niezależne zadania/izolowane delty, nie prawo nadpisania tego samego pliku albo jednoczesnego użycia aktywnego UE. Jeden integrator dla Runtime32/JointRuntime/Boundary/NP i formatów. Wykonawcy intake/raster, transportu i persistence mogą pracować na swoich wąskich fragmentach. Nie cherry-pickować całych starych gałęzi 030/040; zachować bieżące zmiany C22.

Punkty IP to scalenie wyników już wymaganych zadań, **nie osobne wielodniowe audyty ani dodatkowe zespoły**. Po małej zmianie: celowana kompilacja/test kontraktu; pełny runtime tylko dla zmienionej ścieżki i odpowiedniego odbioru. Nie powtarzać zaakceptowanych testów, jeśli kod/zależność/scenariusz nie zostały dotknięte. Gameplay wykonywać przyszłościowo zgodnie z aktualnymi zasadami projektu; dzisiejszy plan nie uruchamia żadnego testu.

## 11. Nierozstrzygnięte kwestie i reguły zamknięcia

1. **D50-AUTH-DEV zamknięta:** użytkownik zatwierdził profil Developer (§7). Brak otwartej decyzji providera. Produkcyjne auth NOT_IMPLEMENTED poza odbiorem 050; A0–A2 i J2–J4 nadal wymagają implementacji i rzeczywistych dowodów funkcjonalnych.
2. Dokładne budżety kolejek/retencji i tuningi narzędzia są parametrami implementacji w przyjętych granicach, nie nową decyzją architektoniczną. Wykonawca przypina je w wyniku karty i mierzy, zamiast wymagać kolejnej konsultacji Astry. Nie zwiększa 512 runs ani nie usuwa guardów bez uzasadnionej decyzji.
3. Braki pokrycia starych mechanik nie stają się automatycznie nowym zakresem 050. Jeśli nowa mutacja ujawni konkretną regresję używanej akcji, naprawić ją wraz z tym przypadkiem. Nie planować pełnej macierzy wszystkich Vault/Beam/masa/kąt/clip ani live compact v3 MP jako ukrytej zależności destrukcji.
4. Statusy: ACCEPTED/FINAL poprzedniego etapu w zakresie decyzji użytkownika; PASS_SCOPED konkretnego scenariusza; OFFLINE/NOT_RUN/DEFERRED osobno. GP-050 finalnie wymaga rzeczywistej destrukcji i MP, obu rodzajów dołączenia oraz restartu live z zachowanym terenem. Sam plan, kompilacja lub zgodność hash nie zamyka etapu.

**Zmiana rewizji 2026-12-11:** podmieniono stan wejściowy na CP890/C22; zachowano R50/K50 i siedem dawnych grup tematycznych; rozbito je na 22 karty wykonawcze, jawne zależności i cztery punkty integracji. Nie wykonano implementacji, testów, uruchomień UE, odczytu surowych logów ani historii checkpointów.


**Doprecyzowanie D50-AUTH-DEV, 2026-12-11:** decyzja użytkownika zamknęła wybór trybu dostępu; zaktualizowano A0–A2 i źródła uprawnień J3/J4. Pozostałe wymagania funkcjonalne oraz granice CP890/C22 pozostają bez zmian.
