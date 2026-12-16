# GP-060 — organiczny, grywalny krajobraz i pierwszy odbiór stylistyki

2026-12-11. PLAN_READY / IMPLEMENTATION_NOT_STARTED_IN_THIS_DELIVERY. Plan lokalny na zlecenie użytkownika; nie wykonano implementacji, kompilacji ani testów gry. Dokumentacja zastępuje ogólnikowy przydział 060, nie zmienia ukończonego zakresu 030/040 ani zadań 050. §2–7 są kontraktem wykonawczym; parametry oznaczone jako startowe podlegają strojeniu i odbiorowi, nie są pomiarami.

## 1. Wynik i minimum kontekstu

Grywalny pionowy wycinek: powierzchnia, wejście do podziemi, wielopoziomowe komory, pętle i zejście, dwie odmienne rodziny biomów wraz z granicą. Prawdziwy AST, Box2D, destrukcja i host/klient na kontraktach 030–050. Użytkownik ocenia krajobraz podczas ruchu i niszczenia, nie pustą scenę bloków ani pojedynczy concept art.

DEC-043 przeniosła pierwszy reprezentatywny odbiór wizualny z 030 do 060; GP-140 rozwija zaakceptowany język artystyczny. Aktualna baza 040: CP890/C22 w zakresie raportu [040→050](../../../RAPORT-GP040-DO-GP050.md). C22 nie dowodzi pełnej macierzy traversal. Stan implementacji 050 sprawdzić w przydziale zespołu; niniejszy dokument nie stwierdza jego ukończenia.

Czytać [ASTRA](../../../ASTRA.md), właściwy profil AGENTS oraz World §1–2, Foundation §1–3; następnie właściwą kartę z [Tasks](Tasks.md). Artysta/proceduralny renderer: dodatkowo [Visual-Spec](Visual-Spec.md). Integrator: [plan 050](../GP-040/Astra-Reports/2026-12-07/GP-050-DetailedPlan.md) tylko D5/D6, M1–M3, J i R na styku. Nie czytać historii checkpointów ani implementować ponownie tych modułów.

Poza zakresem: pełny ekosystem, symulowana erozja w czasie gry, płyny 110, piasek/bryły 100, chemia 120, wieloregionowy scheduler 070, cały Abyss 080, regeneracja 090, nowy POI/traversal BEAM/NarrowPassage 130, finalna biblioteka wszystkich biomów 140. Obecne API mają je umożliwiać, nie realizować ukradkiem. Nie wymagać produkcyjnego auth; Developer z 050 pozostaje właściwym profilem odbioru.

## 2. Decyzje R60

- **R60-01:** najpierw plan połączeń i objętości przechodnich, potem organiczna geometria, następnie dekoracja. Nie tworzyć świata przez przypadkowy noise aż flood-fill przejdzie.
- **R60-02:** Material Field jest jedyną prawdą solid/air. Duży korzeń, po którym można chodzić, jest materią z istniejącą kolizją i traversal. Dekoracyjna winorośl nie jest liną/uchwytem. Żadnej zmiany Y wymaganej do przejścia.
- **R60-03:** geometria, artystyczny piksel i raster ekranu mają osobne skale. Światowa siatka artystyczna jest wspólna dla terenu, roślin i planów tła. Nie uzależniać jej od 128/10 vs 256/5 ani rozdzielczości monitora.
- **R60-04:** domyślna ścieżka oprawy bez gotowych PNG/sprite atlasów otoczenia. Algorytm może wygenerować teksturę, atlas/cache GPU lub render target — to reprezentacja wyniku, nie ręcznie namalowana baza. Obrazy referencyjne nigdy nie trafiają jako tekstury świata. Ręczne POI i licencjonowane assety AST pozostają odrębnym zakresem.
- **R60-05:** generator bazowy jest deterministyczny i wersjonowany; losowość per cel i stabilny adres. CPU serwera generuje materiał kanoniczny. Shader nie wyznacza kolizji ani autorytatywnej topologii.
- **R60-06:** wygląd erozji powstaje przy generacji i shadingu; nie wymaga solvera hydraulicznego ani płynów. Nie nazywać pola wilgotności symulacją wody.
- **R60-07:** zniszczenie nie uruchamia ponownego wygenerowania bazowego materiału. Dekoracja zależna od usuniętej podpory znika/skraca się; nie odrasta natychmiast na świeżej ścianie. Nie naprawiać po destrukcji obowiązkowej trasy przez potajemne odbudowanie świata.
- **R60-08:** Gnijące Doliny są pierwszą rodziną według referencji użytkownika. Druga rodzina jest kontrastem geologii i rytmu przestrzeni, nie recolorem. Roboczy profil Suche Spękane Skały (nazwa nie jest kanonem lore); wykorzystać istniejący zgodny biom, jeśli jest już zdefiniowany. Ostateczny wygląd obu odbiera użytkownik w Bramce A.

## 3. Kontrakty danych i granic

Ponownie użyć istniejącego WorldDescriptor/MaterialRegistry/ChunkKey i typów 030/050. Poniższe nazwy opisują role, nie nakaz tworzenia duplikatów klas:

| Dane | Zawartość / właściciel |
|---|---|
| GenerationDescriptor | seed, GeneratorVersion, geometry config hash, BiomeConfigHash, material/profile version; przypięte do świata |
| RegionPlan | RegionKey, kanoniczne portale, graf komór, required routes, protected clearance, materiałowe duże struktury, bounds wpływu |
| BiomeSample | rodzina X, odmiana według depth=BaseSurfaceZ(X)-Z, wagi przejścia, geologia; surface niezależna od destrukcji |
| GeometryCandidate | bounded canonical field + halo, dependency/version stamps; trafia do istniejącego przygotowania i publikacji |
| VisualDescriptor | niezależna VisualVersion, palety, artPixelCm, algorytmy i limity roślin/tła; zmiana koloru nie zmienia generatora geometrii |
| DecorationDescriptor | stabilny FeatureId, anchor, support footprint, bounded influence, typ/parametry/seed; bez aktora per łodyga |
| BuildStamp | WorldId, RegionEpoch, input revisions/halo, właściwe config versions, origin/subscription generation dla zasobów zależnych od nich |

Granice regionów: EdgeKey z posortowanej pary sąsiadów + osi; hash portalu obejmuje WorldSeed, wersję, EdgeKey. Obie strony otrzymują identyczny punkt, szerokość, kierunek, clearance, materiałową otoczkę. Naprawa wnętrza regionu nie przesuwa portalu. Dla narożników wspólny kanoniczny VertexKey lub jedna deterministyczna reguła własności. Ujemne współrzędne: floor division; wszystkie duże adresy chunk+local, szum liczony z całkowitoliczbowych kluczy i lokalnych różnic, nie float całego świata.

Makroregion topologii nie musi mieścić się naraz w ActiveSet. Parametry regionów i rozmiar sceny dobrać do istniejącego budżetu; w 060 jedna bounded domena grywalna, a plans/portals testowane na sąsiadach. Nie obchodzić limitów 030 przez ich podniesienie lub tworzenie drugiego fizycznego świata.

## 4. Algorytm generacji do wdrożenia

1. **Biome i geologia.** Stabilna segmentacja osi X z ograniczonym przesunięciem granic; cache bazowej powierzchni jako funkcji X. Przejście rodziny trwa przez ustalony fizyczny pas, nie przez dokładnie jeden chunk. Interpolować parametry kształtu i palety; MaterialId wybierać dyskretnie stabilnym ditheringiem/warstwowaniem, nigdy interpolować identyfikatorów lub chemii. Parametry głębokości ograniczone i obliczalne bez generowania wszystkich warstw nad graczem.
2. **Graf regionu.** Kanoniczne portale → węzły komór z ograniczonym jitterem → połączony backbone do wymaganych wejść/wyjść → dodatkowe cykle i ślepe odnogi. Kierunkowość i wymagany powrót jawne. W bounded regionie można użyć deterministycznego drzewa na uporządkowanym zbiorze krawędzi i dodać wybrane cykle; nie globalny spanning tree całego nieskończonego świata. Zaplanować zmienny rytm otwarć/zwężeń, studnie, filary i nawisy. W regionie powierzchniowym baza wysokości jest tylko punktem odniesienia; wynik nie jest pojedynczą podłogą/sufitem dla X.
3. **Rzeźbienie.** Komory jako suma/union elips i kapsuł z bounded domain warp; korytarze jako krzywe o zmiennym promieniu. Odjąć objętość powietrza od warstw materiałowych. Wymagany clearance jest chroniony przed późniejszym dodaniem solidu; podpory/lądowania także mają maskę ochrony przed usunięciem. Masywne mosty korzeni i filary pochodzą z planu materii, nie z etapu kosmetycznego.
4. **Erozyjny charakter.** Wielkoskalowe rozwarstwienie i podcięcia, średnioskalowe zagłębienia/żebra, drobna porowatość. Fizyczne otwory tylko powyżej granicy obsługiwanej przez pole/kolizję; drobne ciemne pory są shadingiem, nie przezroczystym fałszywym tunelem. Bazowy wariant używa bounded filtrów morfologicznych i noise z określoną liczbą przebiegów, nie symulacji całego zlewiska. Jeśli filtr ma promień r i k iteracji, wymagany halo co najmniej k*r plus zasięg pozostałych operatorów; przetwarzać expanded window, publikować tylko interior. Nie klampować na granicy chunka. Gdy budżet nie wystarcza: mniej detalu albo odrzucenie kandydata, nie ucięcie halo.
5. **Kontur i walidacja.** Przepuścić materiał przez istniejący extractor 030 i query/profile 040. Najpierw clearance i kierunkowy graf lokalny, potem wymagane odcinki fizyczne. Flood-fill sprawdza jedynie połączenie powietrza. Każda wymagana krawędź ma profil zdolności, tolerancję, punkt start/landing i kierunek. Używać tylko zaakceptowanych możliwości AST; nie wymagać NarrowPassage, Y-shimmy ani przyszłych pnączy do ukończenia trasy.
6. **Naprawa.** Wybrać pierwszy błąd według stabilnego ID, lokalnie poszerzyć korytarz albo skorygować podporę, zachowując portale i maski sąsiadów. Startowo najwyżej 3 naprawy na połączenie; potem deterministyczny prosty bezpieczny łącznik w obrębie zarezerwowanego korytarza. On też przechodzi ten sam walidator. Jeśli nadal brak rozwiązania: jawnie GenerationRejected, nie aktywować części regionu ani oznaczać PASS. Wszystkie naprawy przed pierwszym commit bazy; zapisać ich deterministyczny wynik/hash. Raportować udział fallbacków, żeby cała jaskinia nie stała się schodkami.
7. **Publikacja.** Istniejący owner 030/050 przyjmuje przygotowaną bazę wraz z derived, replikacją i trwałością. Bazowa inicjalizacja to nie narzędzie solid→air z 050. Do istniejącego zapisu stosować odzyskany stan i właściwą bazę wersji, nigdy zastępować go nowym generatorem. Nie implementować osobnego generator-RPC lub własnego WAL.
8. **Oprawa.** Dopiero przyjęty field/rewizja zasila proceduralne powierzchnie, dekorację i tła opisane w Visual-Spec. Tanie neutralne pokrycie materiału musi istnieć, gdy dekoracje czekają; opóźniona ozdoba nie blokuje fizyki. Nigdy nie pokazywać starego mostu jako aktualnego solidu po commit.

## 5. Destrukcja, dekoracja i zgodność MP

Seed dekoracji nie zawiera ChunkRevision: inaczej każde kopnięcie przelosuje cały chunk. FeatureId = hash(seed, stabilny anchor/lattice candidate, species, VisualVersion). Osobny deterministyczny strumień per gatunek. Rośliny wynikają z bazowych kandydatów i aktualnego podparcia. Rekonstrukcja po ponownym wejściu: bazowy kandydat + przecięcie z bieżącym polem; brak nowego zasiewu na świeżym przecięciu. Po zmianie VisualVersion re-render jest jawny; nie zmienia materii ani zapisanej historii.

Support footprint to mały bounded zbiór kotwic/warunków. Usunięcie kotwicy usuwa zależną dekorację; podwieszony element z dwoma anchorami jest dekoracją, więc można go usunąć w całości po utracie jednego, zamiast symulować linę. Przecięcie ozdobnego korzenia przez nowe air usuwa jego przecinający fragment; nie zostawia pozornego mostu. Duży fizyczny korzeń korzysta z dokładnej tej samej mutacji materii co gleba. Nowa odsłonięta powierzchnia dostaje mineralną/gnilną teksturę wnętrza, nie natychmiast dojrzałą trawę.

Reverse index lub bounded spatial query zbiera dekoracje, których support/influence dotyka dirty closure. Wyniki workerów mają BuildStamp; stary wynik po commit/unload/rebase nie jest instalowany. Własność elementów między chunkami wynika z anchora/kanonicznego owner key; sąsiad może renderować przyciętą część, lecz nie tworzy drugiej instancji. Kandydatów szukać w expanded window o maksymalną długość/rozstaw konkurencji, aby kolejność generacji nie zmieniała wyniku.

Serwer przesyła canonical material i wersje według 050; seed-only nie zastępuje zniszczeń, snapshotów ani tail. Kosmetyczne liście/falowanie nie są replikowane co tick i nie trafiają do NP. Wizualny czas można oprzeć na wspólnym zegarze sesji; różnica fazy wiatru nie jest desynchronizacją fizyki. Skala jakości redukuje tylko kosmetykę, nigdy podpory, clearance ani czytelność solid/air. Dwa klienty mogą mieć inny detal tła, ale identyczną geometrię grywalną. JoinNew, reconnect i restart reuse 050, z dodatkowymi dowodami na nowej organicznej bazie, bez ponownego tworzenia admission.

## 6. Granice wydajności i ryzyka

Brak Actor/UObject/tick per komórka, krawędź, źdźbło czy liść. Bufory/instancing/batch per chunk lub pas renderu, generacja na immutable danych; instalacja przez bieżący renderer. Cache obejmuje widoczny obszar z niewielkim halo, nie cały wygenerowany świat. Rzadkie duże ozdoby nie uzasadniają nieograniczonej liczby komponentów.

Zanim stroić gęstość, każdy pakiet deklaruje liczbowy cap: kandydaci na m², długość/segmenty/rozgałęzienia, atlas/cache bytes, aktywne joby, dirty rebuild bytes i czas uploadu. Zacząć od trzech warstw tła, małej liczby gatunków i jednego atlas/cache per batch, rozszerzać dopiero po pomiarze. Nie deklarować 60 FPS z planu. Budżet wyprowadzić z aktualnej klatki 030–050, raportować CPU/GPU, p95/p99, pamięć i kolejkę przy ruchu oraz seam destruction. Degradacja: mniej drobnych roślin/warstw, nigdy znikanie fizycznych krawędzi.

Ryzyka i reakcje: za dużo porów → przekroczenie konturów/runów → ograniczyć fizyczną mikrogeometrię, pozostawić shading; gęste pnącza → zasłanianie trasy → maska czytelności i budżet siluet; szwy → sprawdzić halo/owner keys przed retuszem; czarne kadry → rozdzielić kontrast planów od ekspozycji; shader zależny od czasu/kamery → nie używać do gameplayu; różnice float → kanoniczna baza serwera i test hash, nie obietnica deterministyczności wszystkich GPU.

## 6.1. Częściowa integracja istniejącego nieba do odbioru GP-060 (decyzja 2026-12-16)

Po zrealizowaniu podstawowych założeń GP-060, tuż przed końcową oceną wizualną, podłączyć wybrane elementy istniejącej oprawy nieba w referencyjnej scenie GP-060. Cel: ocenić powierzchnię, czytelność postaci i przejście do podziemi w możliwie reprezentatywnym kontekście wizualnym. To rozwiązanie przejściowe i wymienialne; nie traktować go jako docelowej architektury oświetlenia ani tła.

- Kolejność: nie wyprzedza generatora i podstawowej oprawy, grywalności, destrukcji, zapisu ani pozostałych podstawowych prac GP-060. Nie zaczynać tej integracji w trakcie domykania podstaw.
- Zakres: wyłącznie warstwa prezentacji. Bez migracji pełnego cyklu dnia i nocy, pogody ani ich logiki rozgrywki. Nie zmieniać materii, kolizji, generatora, zapisów ani synchronizacji.
- Docelowo zbudować nowy system oświetlenia i tła; częściową integrację w 060 można później zastąpić bez zmiany mechanik świata. Nie implementować docelowego systemu w GP-060.

## 7. Odbiór i handoff

Osobne wyniki: G topology/traversability; V stylistyka zatwierdzona przez użytkownika; D destruction/decor response; N MP/join/restart reuse; P performance. Żaden render nie zastępuje G/N, żaden hash nie zastępuje V. Próbki i przyszłe testy w Tasks. Nie zmieniać statusów CP890/C22 ani przyznawać pełnego PASS 040.

Handoff każdej karty: source/config pins, lista zmienionych plików, publiczny kontrakt, parametry i ich jednostki, celowany wynik z limitem zakresu, znane ograniczenie, następna karta. Wspólne MaterialField/JointRuntime/formaty edytuje jeden integrator. Artefakt wizualny zawiera seed, kamerę, rozdzielczość bazową/wyjściową, profil fizyki i VisualVersion; zachować krótki film ruchu i destrukcji obok stilla. Przyszłe testy na izolowanych zapisach. Nie mnożyć raportów zamiast dowodów.

Dostarczono wyłącznie plan. Implementację zaczyna G0 z Tasks; nie ma otwartej decyzji blokującej przygotowanie generatora i pierwszego biomu. Do oceny użytkownika pozostają rzeczywista skala pikseli/kompozycja oraz finalny wygląd drugiej rodziny — oceniać je na pionowym wycinku, nie żądać teraz abstrakcyjnej akceptacji.
