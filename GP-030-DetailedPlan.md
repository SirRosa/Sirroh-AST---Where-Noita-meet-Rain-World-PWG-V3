# GP-030 — Detailed Plan, rewizja ASTRA 2026-12-06

Status: IN PROGRESS, nie pełny odbiór etapu. Zakres tej dostawy: problem A / R30-02, R30-08, T02–03. GP-040 zamrożony bez cofania kodu. GP-020 zakończony; GP-050 wymaga osobnego uruchomienia. Ten dokument zastępuje plan operacyjny z 2026-12-01; jego oryginał pozostaje w historii Git (rodzic commita publikacji). Nowsze bezpośrednie instrukcje użytkownika mają pierwszeństwo, w szczególności lokalna praca i publikacja przez wykonawców.

## Punkt wejścia i dowody

Projekt: `D:/PWG`. Pakiet publikacyjny: [handoff, dowody i testy](Docs/Stages/GP-030/Astra-20261206/HANDOFF.md). Nie powtarzać audytu. Obowiązują ASTRA A-001–009/A-012, Foundation SPEC 1–6, Physics SPEC 1–4 na styku solvera.

Zachować INT25 `f7c1220de7d91f7dd6c45e2915d57772bd7aab91`, zaakceptowany manifest i synchronizację main `4423ee9434de054ee79b6cf6490798fd5870960b`. Tester04 `9ed95792` potwierdza portable foundation/consumer i A3, `b58e7d97` zwykły legacy J3 MP: seam i host removal TX2 ze zgodnymi digestami/pikselami oraz utratą podpory. To NIE jest dowód skalowania, F5, akcji GP-040, replay po TX2 ani pełnego GP-030. Nie odtwarzać tych prób bez zmiany ich zależności.

## Wiążące decyzje dla kontynuacji A

### A30-01 — jeden zestaw aktywnej geometrii

Zachować FieldStore, Publication, Lifecycle, koordynatora, solver Box2D 3.2, NP i obecny protokół zatwierdzania. Wprowadzać `ActiveSet` jako lokalną, niemutowalną politykę dopuszczenia: uporządkowane unikalne klucze owners, dokładna unia ich dziewięciochunkowych halo, side i racjonalna skala cm. Nie traktować wszystkich resident jako aktywnych; brak sąsiada nie jest powietrzem. Wszystkie zależne kontury przebudowuje istniejące prepareCaptured, nawet gdy własna rewizja sąsiedniego ownera nie zmieniła się.

Pierwszy rozszerzony wycinek ma stały zestaw przez życie domeny. Zmiana membership/rebase w działającej domenie NIE jest zmianą wektora w miejscu: wymaga osobnej transakcji/epoki zainteresowania z pełną historią i odpowiednimi receipts. Nie dopisywać streamingu GP-070 do tego zadania.

### A30-02 — konfiguracja eksperymentu nie jest wyborem D-02

Domyślny profil legacy zachowuje dwa owners {-1,0},{0,0}, 12 resident, side128, 10cm, 128 runs, origin0/radius2. Jawny profil eksperymentalny obsługuje side128 lub256, do4 owners, unię halo do36 chunków i najwyżej1,048,576 resident cells, do512 runs. Te granice są ograniczonym obszarem implementacji, NIE SLA produktu. Zestaw 4 sąsiadujących owners ma16 resident. Porównanie D-02:128/10cm i256/5cm w takim samym fizycznym obszarze; nie zmieniać tolerancji Box2D ani skalować sylwetki gracza. Brak upraszczania zmieniającego cienkie podpory/clearance. 512 jako trzeci kandydat pozostaje istniejącym benchmarkiem offline, nie automatycznie dopuszczonym profilem native.

Nie podnosić limitu tylko w jednym konsumentcie. Nowy profil jest włączany w composition dopiero po uzgodnieniu field, render, solver/topology wire, field wire, pacing, exact history. Przed tym stare granice odmawiają działania; nie wolno podmieniać profilu INT25 w runtime.

### A30-03 — jedna transakcja i jedna prezentacja

Przepływ bez zmian: capture immutable -> worker prepare -> ContentLease -> hidden GPU resources/fence -> koordynator bind do rzeczywistego N+1 -> wszystkie receipts -> CAS -> gated visibility -> dowód rzeczywistej klatki -> gameplay. Renderer dostaje cały zestaw owners i weryfikuje manifest, pełne halo, raster, lokalne współrzędne, wartości odcinków SI i digest. Brak częściowych aktualizacji widocznego terenu.

Zachować aktywny/staged/retired i nonblocking fences. Co najwyżej dwa batch slots; gdy poprzedni batch czeka na retirement, kolejny stage zwraca Busy. Błąd częściowego uploadu zachowuje batch do fence/cleanup. Nie używać FlushRenderingCommands ani join na GT. Render-thread fence NIE dowodzi wyświetlenia ani zgodności fizyki. Komponenten mają NoCollision.

### A30-04 — limity pamięci, historii i odmowy

Zachować 1 pending request, 32,768 removals/request i 64 ograniczone outcomes. Powiększenie powierzchni pola NIE podnosi liczby zapamiętanych komórek requestu. Duże cięcie dzielić jawnie na transakcje, nigdy po cichu. Używać dotychczasowych liczników input/output/root bytes i weak tracking żywych snapshotów; root trzymany przez rollback nadal zużywa budżet. Nie usuwać takiego root, żeby następna mutacja przeszła.

Konserwatywne koszty, nie pomiar RSS: resident raw MaterialId =2*residentCells; BGRA8 na batch=4*ownerCount*side², dwa batch slots; kanały palety=2*ownerCount*side². Dla256/4/16:2MiB surowych komórek,1MiB BGRA8/batch,512KiB indeksów/bundle. Doliczyć stare/bound/prepared roots, kontury, konwersję SI, requesty, kopie wire, assembly, topology/native snapshots i UObjects/RHI. Existing root accounting celowo wielokrotnie obciąża współdzielone chunki. Scratch contour build ma nadal max65,536 unit edges; builds są sekwencyjne. Nie deklarować limitu RSS na podstawie tych liczników.

Odmowy przed CAS: brak halo, zła epoka/origin/generation, stara baza, za dużo runs/bytes, brak zgody wszystkich konsumentów. Po rozpoczęciu wspólnej instalacji nie ma jednostronnego rollbacku renderer/field; pozostaje istniejący poison/gate/recovery. Queue pressure opóźnia mutację, nie odbiera podłoża graczowi.

### A30-05 — wire i kompatybilność

Zachować wersję1 i jej ograniczenia/kanoniczne bajty dla INT25. Rozszerzenie wymaga jawnego profilu wersji2; handshake wybiera zaufany profil, pakiet nie może zwiększać własnych limitów. Stary peer odmawia v2, nie truncates/downsamples. Przy256/16 samo pole zajmuje2MiB, więc 1MiB/64parts v1 nie może go przenieść.

V2 field snapshot: dokładny uporządkowany resident set, side zgodny z konfiguracją, dane wszystkich komórek, base root hash, activation ID, uporządkowany manifest owners/halo, sink i invalidacje. Delta używa indeksu owner w znanej liście i lokalnego indeksu komórki; u16 wystarcza do side256 (maks indeks65535), nie side512. Bez niejawnego poszerzania formatu. Worker odtwarza pole i kontury niezależnie, canonical re-encode sprawdza każdą metadaną/trailing byte. Nie przesyłać render packet/native key jako autorytetu.

Przyszła integracja v2: cap wiadomości4MiB, part16KiB, max256parts, pojedyncza bounded assembly, timeout i scope epoch/tx. Stare slice/Quantum i backpressure reliable pozostają; większy snapshot ma więcej części, NIE większy fragment UDP. Osobno uaktualnić wszystkie sprawdzenia field transport/ACK/cache; stan aplikacji nie otwiera predykcji przed exact topology+presentation gate.

V2 topology musi osobno dopuszczać do512 segmentów. Obecne TopologyWire32: MaxPacket, FixedAttachedMax oraz decode count<=128 muszą pozostać spójne z Seed validator i GeometryClosure/JointContentDigest. Nie zwiększać limitów bodies/joints/roster przy okazji. World::maxRecords=2048 jest istniejącym sufitem łącznym; sprawdzać wynik po usunięciu starych i dodaniu nowych rekordów. Pusty teren (0 runs) wymaga osobnego uzgodnionego testu/protokołu; na razie jawna odmowa native, bez sztucznego collidera.

Historia wybiera dokładny BoundLease/GeometryStamp dla ticku i tej samej epoki/origin. Poza retained window kontrolowany resync/bariera; nigdy newest terrain dla historycznego ticku. Zamknięcie tego zadania NIE przyznaje Late Join: pozostał GP-050.

## Zadania i kolejność wykonania

| Zadanie | Dokładny zakres | Odbiór |
|---|---|---|
| A1 (Astra) | ActiveSet, uogólnione canonical prepare/removal, async owner, pełne admission, zmienna liczba hidden render resources przy zachowaniu starej ścieżki | testy i status w [handoffie](Docs/Stages/GP-030/Astra-20261206/HANDOFF.md) |
| A2 (codec/replica gotowe, transport pozostał) | Zaufany profil v2 w J3 field codec/replica owner i transport; bez zmiany v1 | initial+delta+resync roundtrip, wrong profile/epoch/base/order, truncation/trailing bytes/overflow; odmowa v1 |
| A3 | JointBoundary/GeometryClosure/digest oraz topology v2 używają tego samego zestawu i limitów; zachować dokładne ghosty i orientację | regenerated native runs zgodne; wrong profile/halo/runs rejected przed zmianą world |
| A4 | Composition przekazuje profil niezmiennie wszystkim konsumentom, preflight capacities i historia; nowa fixture tylko opt-in | brak możliwości zatwierdzenia nieprzesyłalnej geometrii; odmowa przed start/CAS |
| A5 | Jedna celowana próba obu ról dla nowego profilu + D-02 tradeoff | actual frame/render==collision TX1/TX2, seam/support, retained exact history; bounded cleanup/backpressure |

A2 i A3 można opracować niezależnie na kopiach, integruje jeden wykonawca; A4 dopiero po obu. Nie rozbijać ich na długie serie małych raportów. Przydział zawiera ten dokument i konkretne pliki z handoff, nie całą dokumentację projektu. Nie nadpisywać całych modułów historycznymi branchami.

W JointBoundary dodatkowo zastąpić stałe128/10 w floor-support probe konwersją: lokalne cm / racjonalna CellCm -> floor -> split(side), następnie bezpieczne dodanie origin.chunk. Zachować offsety fizyczne kapsuły w cm i test occupancy; nie mnożyć globalnego int64 chunk przez side ani konwertować go do float. Uwzględnić seam/ujemne adresy i overflow. Boundary::cellsSafeFor nadal sprawdza brak nowego solidu w ciele.

## Weryfikacja nowego zakresu (nie powtarzać ogólnego audytu)

Portable:4 owners/16halo dla obu rozdzielczości; radial256 daje240 runs; brak rogu halo; sorted/duplicate/overflow keys; zmiana halo przy niezmienionej rewizji ownera; raster/geometry/digest tamper; stary job/origin/epoch; mały budget; cancelled worker po utracie ownera; retained roots blokują nową pracę, zwolnienie pozwala wznowić; retirement fence blokuje reuse. Delta może dotknąć1,2 lub4 owners, nadal jeden commit. Test maksymalnego u16 indeksu i odmowy>32,768 removals.

Native compile: zmieniony renderer i TU integrujące field/replica/JointBoundary. Wynik compile nie jest dowodem działania GPU. Runtime: jeden opt-in host/client scenario z4owners, matched128/10 vs256/5; TX2 radial/removal support na seam; pełne identyczne manifesty/digest, faktyczna wyświetlona klatka, rzeczywiste kontakty i poprawna utrata podpory; po TX2 ruch i correction/replay dokładnego starego ticku albo kontrolowany resync. Zatrzymanie uploadu/ACK musi utrzymać closed gate i stary terrain, nie częściowe wycięcie. Jedna próbka cleanup po zwolnieniu history leases i GPU retirement. Nie używać automatyzacji UI gameplay; manual user albo dozwolony non-UI harness, z uczciwym zakresem.

Mierzyć: worker contour/render, GT stage/pump, upload bytes i frame time obu ról, raw/charged/history/wire/assembly memory, run/UObject count i backlog; ten sam seed i fizyczne wymiary. Na podstawie tego użytkownik wybiera D-02 albo akceptuje rekomendację. Bez dowodu nie zamrażać5cm/256 jako standardu świata.

## Pozostałe warunki odbioru całego GP-030

A/F6, B/F5 durability i C standing-support query pozostają niezależnymi bramkami (DEC017). B: osobny dziennik/checkpoint/recovery z crash tests, bez dotykania realnych save v2. C: rzeczywisty kontrakt podparcia, nie komplet akcji AST GP-040. Oprawa: prawdziwe rendery wymaganej stylistyki, sylwetka i materiały; dwukolorowy debug raster nie zamyka celu art. Zapis wersjonowania/registry i błędów odczytu pozostaje obowiązkowy. D3/020 nie musi być ponownie otwierane dla ogólnej kwalifikacji; weryfikujemy wyłącznie zmienione styki.

Pełny GP-030 może być zamknięty dopiero po odbiorze tych bramek. R30-02/08 nie są zamknięte samym parametrycznym kodem ani testem portable. Rollback: przywrócić tylko zmienione źródła z preimages po kontroli hash, zachować cudze nowsze zmiany; odbudować właściwy moduł. Nie cofać aktywnego świata per-consumer ani odtwarzać DLL w działającym edytorze.

## Publikacja i zachowane decyzje

Baza publikacji: `d8470b94d9a50f616a7688452364ecb37a000988`. Historyczne kryteria, DEC-017–034 i rozdzielenie właścicieli pozostają w [GP-030-Progress.md](GP-030-Progress.md) oraz dokumentach decyzji; nie są cofane. Rewizja Astry zastępuje kolejność operacyjną problemu A, nie zatwierdza nowych przydziałów, runtime ani zmian B/C. DEC-034 i wyniki Testera04 pozostają dowodami starego profilu. Late Join odroczony do GP-050, Pendulum-H wybrane, GP-020 zamknięty. Zmiany źródłowe są kandydatem, nie załadowanym buildem. Szczegóły zakresu kompilacji i testów: [Evidence](Docs/Stages/GP-030/Astra-20261206/EVIDENCE.md).
