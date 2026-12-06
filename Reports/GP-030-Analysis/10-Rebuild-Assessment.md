# GP-030 — opłacalność zachowania implementacji

Data: 2026-12-06. Ocena analityczna, nie decyzja wykonawcza. Podstawa: raporty 01–09, bezpośrednio odczytany kod D:/PWG, zweryfikowane 124/124 wejść manifestu INT25, przypięte gałęzie A/B/C/D oraz dowody INT25/26. Nie wykonano nowej kompilacji, benchmarku ani pomiaru zużycia limitu Astry. Nie zmieniono kodu ani planu.

## 1. Werdykt

**PARTIAL REWRITE — rekomendowany wariant.** Zachować lokalny, działający rdzeń pola materii oraz sprawdzony most do GP-020. Zastąpić lub uprościć tylko ograniczające dalszą pracę fragmenty warstwy integracji, przygotowane pod wąski fixture; wdrażać zgodnie z kontraktem obecnego INT25. Nie traktować historycznych gałęzi wykonawczych jako alternatywnej bazy całego projektu. Nie przenosić ich w całości.

Nie ma obecnie podstaw do wyrzucenia całego GP-030. Jest natomiast uzasadnione porzucenie części dotychczasowej ścieżki jego rozwoju, jeśli utrzymywanie wielu starych wariantów, generatorów patchy i eksperymentalnych adapterów okazuje się droższe od jednej krótkiej implementacji opartej na aktualnym kodzie. Wniosek opiera się na faktycznej implementacji, nie na liczbie commitów czy asercji.

## 2. Rzeczywista wartość i koszt zachowania

| Komponent | Obserwacja kodu / dowodu | Dyspozycja techniczna |
|---|---|---|
| Field.h — Key, split, address, relativeAxis, Registry, Chunk | Poprawny kierunek: int64, floor division, kontrola overflow, stabilne ID, deterministyczny hash logiczny i jednorodna/dense reprezentacja. Brak sprzężenia z UE i solverem. | Zachować. Nie przepisywać bez konkretnego defektu. |
| Contour.h — Halo, contours, Run | Pełne dziewięć stempli, kontrola brakującego halo, solid-left, oddzielne diagonalne komponenty, właściciel seam, ghost endpoints i scalanie prostych odcinków. To użyteczna geometria, nie makieta. | Zachować algorytm/kontrakt. Optymalizacja po pomiarze. |
| Publication.h — Snapshot, FieldStore, Prepared, FeatureRef | Niemutowalne snapshoty, walidacja bazowej rewizji, odrzucanie stale, odbudowa zależnych konturów w jednej transakcji, CAS, niejawny pointer tylko runtime. To zgodne z Foundation. | Zachować semantykę. Uprościć koszt kopiowania mapy całego root, dense copy, pełnego skanowania halo lub set<Edge> tylko tam, gdzie pomiar wykaże problem. |
| LifecycleA2 / J1FieldOwner / J1RenderOwner | Istnieją ograniczone zadania, ukryte przygotowanie renderu, tokeny, gotowość, cancellation. Native generalizacja nieudowodniona. | Zachować model i przydatne mechanizmy; przegląd złożoności; uprościć zarządzanie fixture w razie potrzeby. |
| JointBoundary32 / JointRuntime32 / TerrainBoundary32 | Rzeczywiste przejście terenu do Box2D i aktywacja tickowa; aktualny INT25 potwierdzony źródłowo, w raportach rzeczywiste TX1/TX2, utrata kotwicy, MP i cache. | Chronić działający most. Zmiany tylko dla uogólnienia i wąskich regresji. Nie odtwarzać GP020. |
| J3FieldWireA / J3ReplicaOwnerA / J3 authority/replica | Realna rekonstrukcja pola i synchronizacja w ograniczonym profilu; initial pacing, NP i konkretna semantyka attached/legacy. | Zachować uzgodnioną tożsamość, wire, receipts, limity i gates. Przebudować fixture-specific warstwę tylko gdy potrzeba szerszego profilu. |
| Native FJ1Backend, GeometryClosure | buildHidden przyjmuje wyłącznie dwa pakiety i side128; GeometryClosure <=12 chunków, dwóch właścicieli, do 128 runów. Zależne ograniczenia renderera, field wire, physics i historii. | Główny kandydat do częściowej przebudowy. Uogólniać jednocześnie, nie przez usunięcie walidacji. Zachować obecny fixture jako regresję. |
| A F6 izolowany preview | Cztery przypadki geometryczne, rzeczywiste pomiary i narzędzia. Dwa nowe nagłówki nieobecne w D:/PWG; nie są docelowym rendererem. | Zachować jako diagnostykę/oracle. Nie kopiować drugiego renderera do gameplayu. |
| B F5Journal | Wartościowy prototyp write-ahead/recovery, MaxTransactions=8 i starszy codec. Brak lokalnej integracji z nieodwracalnym CAS i native writer. | Zachować model, kod referencyjny, przypadki crash/receipt. Dostosować lub napisać cienki native adapter od nowa, zamiast rozbudowywać fixture. |
| C Query.h / CP112/114 | Praktyczny query-only kontrakt i testy pełnego deskryptora; profil tylko J2PilotStandingCapsule, stare piny wrapperów nie odpowiadają INT25. | Zachować query i niezależny oracle. Zamiast nakładać stare generated headers, napisać mały aktualny resolver/adaptor, jeśli semantyczny diff nie daje łatwego importu. |
| CP124–127 canonical export | CP124 realny defekt lifetime/jthread; CP127 statycznie poprawiony receiver, brak native build/runtime. To ścieżka dowodowa, nie funkcja gry. | Nie importować automatycznie. Najpierw zbadać, czy rzeczywiste dane INT25 i prostsze wspierane instrumentowanie wystarczą. Zachować wiedzę, ABI i negatywne testy. |
| Wygląd | Rzeczywista rasteryzacja i diagnostyczne renderowanie, ale brak dowodu pełnej reprezentatywnej oprawy GP030. | Zachować raster/material ID, zbudować prostą właściwą scenę; nie kopiować czarnej sceny testowej jako finalnej oprawy. |

## 3. Porównanie trzech wariantów

Skala kosztu: 100 jednostek = szacowany całkowity nakład pracy dla PARTIAL REWRITE. To względna ocena projektowa z przedziałami niepewności, nie godziny, tokeny, procent limitu konta ani estymacja ceny. Zakres w każdym wariancie identyczny: ukończenie GP030 i minimalnych uzgodnionych granic GP040/050; nie pełne późniejsze etapy. Koszt Astry oddzielny: 100 = szacowane obciążenie przy wybranych najtrudniejszych zadaniach PARTIAL REWRITE, o ile Paweł zdecyduje je przydzielić. Faktycznego budżetu i zużycia nie zmierzono.

| Wariant | Pozostała praca (względnie) | Ryzyko techniczne | Koszt integracji z INT25 | Obciążenie Astry (względnie) |
|---|---:|---|---|---:|
| CONTINUE | 115–160 | Wysokie przy mechanicznej kontynuacji starych ścieżek | Wysoki: uzgadnianie branchy, starych profili, nowych wymagań i testów | 125–180 |
| PARTIAL REWRITE | 100 (punkt odniesienia; nie gwarancja) | Średnie–wysokie, ale zawężone do znanych granic | Średni–wysoki: lokalny kod i kontrakty zachowane, wymiana ograniczonej części | 100 |
| REBUILD | 165–235 | Bardzo wysokie: odzyskanie prawidłowej topologii, atomowości i MP | Bardzo wysoki: ponowne połączenie z działającą fizyką, kontrola regresji | 155–240 |

Te przedziały są heurystyką, nie wynikiem pomiarów. Założenie: CONTINUE zachowuje obecną strukturę i rozwija historyczne pakiety, PARTIAL REWRITE zachowuje użyteczne elementy i usuwa tylko kosztowny dług integracyjny, REBUILD odtwarza całe pole i most terenu, ale nie porzuca ukończonego GP020. Gdyby CONTINUE oznaczało już świadomą wymianę tych samych problematycznych modułów, w praktyce pokrywa się z PARTIAL REWRITE i jego koszt zbliża się do 100.

### CONTINUE
Dokończyć dotychczasowe zadania: przenieść B/C i F6, dopasować CP114 do aktualnego kodu, uogólnić renderer/lifecycle i natywny profil, domknąć F5/R02. Zaletą jest zachowanie możliwie dużej ilości kodu i dotychczasowych dowodów. Wadą jest koszt dopasowania wielu starych wąskich profili i przygotowawczych warstw do jednego bieżącego runtime. Ryzyko: dalsza budowa infrastruktury dowodowej zamiast funkcjonalności, powrót NP131, przeoczenie różnic w codec/lease/identity, częste testy integracyjne. Szacunek wyższy głównie przez koszt rozumienia, portowania i utrzymywania historycznych rozwiązań.

### PARTIAL REWRITE
Jeden aktualny baseline: D:/PWG INT25. Zachować rdzeń i sprawdzony fizyczny most, zdefiniować najprostszy uogólniony zakres GP030, wydzielić fixture od runtime. Zbudować tylko potrzebny nowy adapter dla native chunk lifecycle/renderer/closure i ewentualnie nowy native resolver/durable adapter. Części referencyjne B/C i CP127 traktować jako źródło semantyki, nie obowiązkowe importy. Minimalny koszt Astry: skoncentrować ewentualny przydział na jednym spójnym trudnym problemie (np. aktywna geometria i wersjonowane cutover), a niezależne pomiary, proste dane, art i dokumentację pozostawić zwykłym modelom według decyzji Pawła.

### REBUILD
Od nowa: pole, adresowanie, registry, immutable snapshots, kontur, halo, lifecycle, renderer, adapter Box2D, FeatureKey, bezpieczna aktywacja, niezależna rekonstrukcja klienta i podstawy journal. Zachować GP020; trzeba ponownie udowodnić kompatybilność z ruchem, H, rig, historia i authority. Zaletą jest możliwość usunięcia dotychczasowej złożoności; wadą konieczność ponownego odkrywania trudnych problemów już rozwiązanych i ryzyko regresji w działającej grze. Nie istnieje dowód, że podstawowy Field/Contour/Snapshot jest architektonicznie wadliwy lub wymaga takiej wymiany.

## 4. Dlaczego częściowa wymiana może być tańsza od naprawiania

Wniosek dotyczy przede wszystkim fixture-specific adapterów, a nie całej implementacji:
- CP114: stare generated source i aktualne pliki mają inne blob SHA; w obecnym runtime należy odtworzyć minimalne znaczenie Support/lease/descriptor i gating, nie koniecznie przenosić cały stary wariant.
- CP127: kilka wcześniejszych iteracji dotyczyło eksportu dowodów; aktualny INT25 ma już rzeczywisty TX2 i niezależną rekonstrukcję klienta. Pozostaje konkretna różnica między digest/receipt a pełnym rekordem. Nie warto naprawiać złożonego starego narzędzia, jeżeli prostsza legalna instrumentacja dostarczy wymagany dowód; jeżeli nie, zachować poprawiony receiver.
- Generalizacja 128x2: mechaniczne rozszerzanie wielu niezależnych hardcoded limitów może być gorsze niż jedna nowa cienka warstwa konfiguracji/aktywnych właścicieli nad obecnym FieldStore. Nie zmieniać działającego GP020 na zapas.
- F5: prototyp ma ograniczenia fixture; native adapter trzeba zaprojektować wokół rzeczywistej granicy permit/CAS. Jeśli stary Journal nie nadaje się bez rozległego przepisywania, zachować format/testy i napisać minimalny potrzebny komponent na aktualnym kontrakcie.

Nie stwierdzam, że pełny REBUILD będzie tańszy. Przeciwnie: obecne dowody przemawiają za tym, że koszt odzyskania gotowego rdzenia i natywnego seam przekroczyłby oszczędność na usunięciu historycznego długu. Warunek zmiany rekomendacji: pomiar wykaże, że zachowany rdzeń uniemożliwia wymagane spójne skalowanie, a minimalny nowy projekt rzeczywiście upraszcza wszystkie krytyczne ścieżki bez przenoszenia ryzyka do GP020. Dotąd brak takiego dowodu.

## 5. Co zachować nawet przy REBUILD

- Wiążące kontrakty ASTRA A001–A009/A012; całkowitoliczbowe adresy, lokalny origin, stabilne ID i wersje, pełne dependency stamps, UNKNOWN != air, solid-left i ghost, jedno źródło prawdy, jeden writer i zegar, prepare/seal/commit/retire, brak per-cell/per-edge actorów, fail-closed native/NP, bounded resync.
- Aktualny GP020 INT25 i jego 124-elementowy manifest, wybrany Pendulum-H, rig, role writer, reset/logout, poprawkę cache i pacing NP131. Nie traktować ich jako wymienialnego kodu GP030.
- Portable field/contour/raster jako referencję i oracle; deterministic generation-order, negative seam, hole/diagonal, thin support, stale halo, wrong epoch, overflow, topology, budget rejection, CAS conflict, retained-root/retire, invalidacja starego handle.
- Zmierzone konfiguracje A1/F6, zestaw 128/256/512 i dopasowane fizyczne rozmiary, cienki most, radial cut, checkerboard, native R01 actual pixels. Nie powtarzać niezmienionych prób dla samej statystyki.
- J1/J2/J3 exact contracts i dowody: aktualny TX1/TX2, rzeczywista podpora i upadek, render vs collision, rollback/resync, unique local binding i pełny deskryptor, realna zgodność obu ról. Dowody z wcześniejszych DLL zachowują własny zakres.
- F5 fault matrix, niezależny acknowledged head i rozpoznawanie poprawnej starej kopii; C query-only, GatePending/OwnerRejected/GeometryOnly, oracle i nieaktualny uchwyt.
- Wiedza o NP131: rezerwa dla ruchu, rzeczywisty koszt serializacji, limitowana kolejka, unikanie blokującego ładowania i ponownego wyprowadzania identycznej geometrii co tick. Nie maskować problemów.
- CP124 jthread hazard i CP127 cross-binding jako wiedza o błędzie, nie obowiązkowy mechanizm produkcyjny.
- Wszystkie gałęzie, archiwa, raporty i patche. Żadnego kasowania, squashowania ani nadpisywania. Zachować negatywne wyniki.

## 6. Granice pewności

Wysoka pewność co do obecności/nieobecności wskazanych plików, hashów i konkretnych ograniczeń aktualnego kodu; umiarkowana co do względnej opłacalności; niska co do dokładnych jednostek kosztu i limitu Astry. Brak pomiaru nakładu implementacyjnego, native performance docelowej sceny oraz pełnego semantycznego audytu wszystkich legacy Blueprintów. W szczególności nie obiecuję, że częściowa przebudowa zamknie etap bez dodatkowej pracy integracyjnej. To rekomendacja dla Pawła, nie decyzja o przydziale Astry ani autoryzacja przebudowy.
