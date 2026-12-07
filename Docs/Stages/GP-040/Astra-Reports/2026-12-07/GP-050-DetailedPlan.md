# GP-050 — destrukcja, replikacja, late join i restart

2026-12-07. Plan całego etapu, przygotowany na zlecenie użytkownika. Nie implementować ponownie GP-030. Zachować obecne J1 field owner, JointRuntime/Boundary, J3 codec/transport/replica, F5 journal/async gate, ActiveSet i material accounting. Wszystkie nowe typy poniżej są specyfikacją, nie deklaracją ich istnienia.

## 1. Zakres i kryterium produktu

Gracz używa narzędzia Sandbox, rzeczywiście usuwa materiał i przechodzi przez otwór; drugi gracz widzi i fizycznie używa tej samej geometrii. Mutacja seam jest atomowa, chwyty 040 tracą lub zachowują ważność według dowodu, nowa krawędź staje się dostępna. Działają resync, reconnect, late join oraz restart z zachowanym terenem. Docelowe odblokowanie narzędzi/progresja jest poza tym etapem; adapter ma już sprawdzać uprawnienia.

Nie obejmuje: piasku, płynów, odłączania brył, chemii, pełnego streamingu wieloregionowego, regeneracji ani zwiększenia liczby graczy do ośmiu jako warunku tego etapu. Interfejsy muszą zachować RegionEpoch/AOI generation i możliwość rozszerzenia rosteru. Pierwsze dołączenie nowego gracza do działającej sesji z wolnym miejscem jest jednak osobnym testem od powrotu poprzedniego gracza.

GP-030 zamknięty decyzją użytkownika. Lokalne CP24/25 dokumentują m.in. natywne odtworzenie terenu, nie dowód wszystkich poniższych funkcji. Aktualny kod zawiera F5 i scaled transport; nie przenosić ich ponownie z raportu Astry. Bieżące PreLogin/Login nadal odmawiają nowej zdalnej sesji w aktywnym J3. To konkretna granica do rozwiązania w 050.

## 2. Wiążące decyzje

**R50-01 — tylko autorytatywne usuwanie.** Pierwsza produktowa mutacja zmienia solid→air. Dodawanie materiału wymaga osobnego zakresu i polityki przecięcia z ciałami/fazami. Klient wysyła intencję narzędzia; serwer wyznacza komórki i licznik usuniętej materii. Kosmetyczny podgląd nie zmienia kolizji ani wyboru chwytu.

**R50-02 — jeden writer i commit.** Jedna ograniczona kolejka per domena; istniejący JointRuntime/J1 pozostaje właścicielem publikacji. Nie uruchamiać drugiego CAS terenu z RPC narzędzia. Dirty tiles służą redukcji pracy, nie częściowej publikacji uczestników transakcji.

**R50-03 — pełna tożsamość i idempotencja.** RequestKey gameplay = principal + connection incarnation/pawn generation + monotonic sequence + session/domain epoch. Serwer mapuje go na własny unikalny J1 RequestId; klient nie przydziela globalnego TxId. Duplikat otrzymuje ten sam wynik, zmieniony payload pod tym samym ID jest błędem. Stary request poza retencją otrzymuje Expired, nigdy nową mutację. Wynik committed nie zależy od tego, czy klient otrzymał ACK.

**R50-04 — durable przed sukcesem.** Przyjęcie intencji, przygotowanie, trwały commit, aktywacja i ACK to różne stany. Użyć F5 w tej samej ścieżce co gameplay, nie zapisu po fakcie. Po trwałym rozstrzygnięciu nie wolno po timeout wysłać zwykłego Cancelled i kontynuować na starej geometrii. Szczegóły K50-A.

**R50-05 — negocjacja jawna.** Wersje schema/codec, generator/config, registry/capability profile, ActiveSet, NP/roster profile i limity są przyjętym kontekstem kanału. Rozmiar pakietu ani deklaracja klienta nie wybiera profilu. Zachować legacy bytes. Nowe bootstrap/action schema mają osobną wersję; incompatibility daje odmowę lub jawny pełny snapshot, nigdy best effort decode.

**R50-06 — join jest transakcją członkostwa.** Uprawnienie → jedna rezerwacja → nieaktywny/quarantined controller/pawn → field staging i catch-up → przygotowany checkpoint całej domeny → wspólny tick roster/physics/NP → dopiero input-ready. Nie tworzyć drugiego solvera ani wpuszczać kapsuły przed geometrią. Host działa podczas długiego transferu.

**R50-07 — autoryzacja nie wynika z połączenia.** Address/UniqueId/OnPossess, klientowski token jako plain struct ani flaga encryption nie są TrustedSessionClaim. Obecny capability seam obsługuje powrót już uprawnionego principal, nie pierwsze przyjęcie nowego. Bez rzeczywistego producenta dowodu przed Login zachować fail-closed. Decyzja o usługodawcy opisana w §7; nie blokuje innych pakietów.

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

Algorytm K50-B jest obowiązującą implementacją. Osobno są: ContentCheckpoint (immutable terrain cut), JournalTail (kolejne transakcje), DomainActivationCheckpoint (żywe bodies/joints/roster/actions i mapping NP). Jeden starszy field snapshot nie uprawnia do użycia najnowszego body state bez dowodu ich zgodności.

Główne stany: VerifiedReserved → Quarantined → Transferring → CatchingUp → ReadyForBarrier → ActivationSent → Active. Timeout/disconnect przed Active zwalnia dokładnie swoją rezerwację i bufory; callback starej generacji nie usuwa nowszej. Host może odmówić join przy za dużej dynamice/długim ogonie, zachowując obecną sesję.

Nie podmieniać rosteru w istniejącym solverze przez stworzenie drugiego NativeJoinOwner. Wykorzystać obecny owner Attached i rozszerzyć jego przygotowaną transakcję członkostwa. Branches structuralOccupied są ochroną przed drugim właścicielem, nie przeszkodą do usunięcia. Spawn capsule przechodzi rzeczywisty clearance i przyjętą geometrię. Brak bezpiecznej pozycji = oczekiwanie/odmowa, nie teleport do solidu.

Nowy klient nie przewiduje zanim dostanie terminalny activation checkpoint z dokładnym mapping NP. Host nie ufa klientowskiemu READY jako dowodowi fizycznego zainstalowania świata — READY dowodzi jedynie gotowości do wysłania autorytatywnej aktywacji; serwer waliduje wszystkie ID i aktywuje sam.

## 7. P50-5 — zaufany producer przed Login

**Jedyna decyzja produktowa wymagająca doprecyzowania:** jaki rzeczywisty, obsługiwany przez projekt sposób uwierzytelnienia/uprawnienia gracza ma być użyty? Lokalny odczyt nie potwierdził skonfigurowanego producenta dla NULL/IpNetDriver. Nie można stworzyć autentycznego entitlement z samego kodu struct.

Rekomendacja architektoniczna: wykorzystać istniejącego dostawcę sesji/auth projektu, jeśli został skonfigurowany; nie pisać własnej kryptografii, mini-serwera kont ani zastępczego loginu. Dla prywatnych sesji dopuszczalny jest serwerowy capability-invite, ale wymaga rzeczywistego chronionego issuance/delivery i powiązania weryfikacji z nowym kanałem. Nie aktywować zewnętrznej usługi ani nie publikować sekretów w logu/CLI/options URL bez decyzji użytkownika. To wybór sposobu dostępu, nie powód ponownego audytu fizyki.

Wykonawca producer dostarcza łącznie: konkretny moduł/provider i niejawne konfiguracje zastąpione niesekretnymi ID; callback przed Login z dostępem do exact UNetConnection; weryfikację principal/session/profile/expiry/revocation; odrębne entitlement JoinNew lub ReconnectExisting; monotonic proof sequence; niezależną obserwację weak index+serial. Wynikiem jest zaufany server-owned record, nie klientowski ACK.

PreLogin często nie daje pełnej native connection. Nie keyować rezerwacji samym Address/UniqueId. Zweryfikowany record musi dotrzeć z callbacku dostawcy do Login, gdzie NewPlayer/connection są ponownie sprawdzone. Dopiero ten sam record pozwala wywołać Super::Login i stworzyć quarantined possession. Jedna reservation istnieje przed spawn i jest konsumowana przy attach — post-possession seam nie może reserve drugi raz. Asynchroniczny provider musi użyć wspieranego przez niego sposobu opóźnienia login, bez trzymania surowego wskaźnika i bez blokującego future na GT.

Zachować H4 CP37 jako mapę istniejących seam, nie jako instrukcję wywołania starego wrappera. Dopóki producent nie istnieje, ukończyć P50-1/2/3/6 i portable membership/catch-up; late join pozostaje jawnie nieodebrany. Testowy issuer nie jest produkcyjnym zakończeniem tego zadania.

## 8. P50-6 — trwałość i świeży bootstrap po restarcie

Użyć F5Journal/DurableOwner/AsyncCommitGate. Readback aktualnego źródła wskazuje specjalizacje testowe: ledger dwóch materiałów, replay receipt tx==2, ograniczone fixture/admission. Wykonawca ma uogólnić **konkretne granice**, a nie zastąpić journal innym frameworkiem. Trwały sink = posortowane stable MaterialId→count, z limitem liczby wpisów i overflow check; zmiana formatu wymaga wersji/migracji, nigdy reinterpretowania starej tablicy.

K50-C rozdziela treść od osi czasu. Zapis minimalny: pełny checkpoint regionu/epoki + kolejne kanoniczne transakcje, hash-chain/integrity, dedup/highwater i konfiguracja. Nie wymaga trwałego zapisu każdej klatki postaci. Po restarcie postacie respawnują zgodnie z zatwierdzonymi regułami bezpiecznej pozycji i nową generacją; pełne wznowienie akcji w połowie montażu jest poza minimalnym zakresem. Świat i zużyta materia pozostają identyczne.

Write→flush→atomowa publikacja manifestu w tym samym systemie plików. Zachować poprzedni kompletny checkpoint do bezpiecznej rotacji. Przed usunięciem segmentu WAL: nowy manifest trwały, zawiera head/hash/dedup, brak lease odbiorcy wymagającego segmentu lub dostępny zastępczy snapshot. Nie używać cleanup do naprawy niezgodnego hash. Odróżniać urwany niezatwierdzony ogon od uszkodzenia środka zatwierdzonego łańcucha.

Po crash między durable a ACK ponowienie requestu odzyskuje committed outcome. Przy checksum error lub braku zaufanego acknowledged witness zachować dotychczasowe fail-closed; nie obniżać trwałego highwater do ostatniego wygodnego pliku. Semantykę niezależnego witness z F5 opisać w produkcyjnym adapterze: ma być trwałym lokalnym commit/manifest record zgodnym z polityką crash, nie argumentem CLI wymyślonym przez testera. Ochrona przed administracyjnym cofnięciem wszystkich plików wymaga zewnętrznego witness i nie jest obiecywana przez sam lokalny WAL.

## 9. Harmonogram i właściciele

| Pakiet | Zależności | Wynik do przejęcia |
|---|---|---|
| P50-1 intake/raster/dedup | GP-030; profil narzędzia | jeden rzeczywisty input host/client → Request |
| P50-2 commit/local rebuild | P50-1 + K40-C | mutacja seam bez częściowej aktywacji |
| P50-3 transport/resync | istniejący J3; niezależny od provider auth | poprawny lag/loss/resubscribe, delta bytes |
| P50-4 membership/catch-up | P50-3, aktualny owner domeny | gotowa transakcja rosteru i bootstrap; native pełny join zależy od P50-5 |
| P50-5 producer/login | decyzja sposobu auth; H4 | jedna rzeczywista rezerwacja przed spawn, nowy i powracający principal |
| P50-6 persistence/restart | P50-2, K50-C | save/load/crash + świeży NP nad odzyskanym polem |
| P50-7 integracja/odbiór | pozostałe; rzeczywiste akcje 040 | scenariusze Acceptance, handoff 060/070 |

P50-2/4/6 dotykają wspólnych Runtime32/JointBoundary: jeden integrator nanosi zmiany seryjnie. Nie trzeba osobnego Dyrygenta do każdego kontraktu. Intake/raster i producer mogą być wykonywane odrębnie, po uzgodnionych typach. Nie wstrzymywać całej destrukcji, czekając na konto/usługę auth.

Domknięcie 050: wszystkie rzeczywiście wymagane wiersze Acceptance PASS, w tym late join; brak skonfigurowanego auth musi pozostać jawnym blockerem odbioru tej części. Kontynuacja nie wymaga Astry: pozostały wybór auth jest decyzją produktu, a implementacje mają tu określone wejścia, kolejność i negatywne przypadki.
