# GP-100–120 — materia i sprzężenia

A-006–008, A-011–012. **Tylko §1 jest SPEC — WIĄŻĄCE.** §2–6 są rekomendowaną architekturą/algorytmami i próbami, nie obietnicą gotowej symulacji. Foundation definiuje transakcje, adresy i wersje; Physics definiuje własność ciał.

## 1. SPEC — WIĄŻĄCE: wspólne kontrakty

Każdy moduł ma określone wejście, wynik, cadence i własność danych. Jedna porcja materii nie istnieje jednocześnie jako komórka stała, grain i DetachedBody. Transfer przenosi tożsamość/proweniencję lub ilość w ledgerze; komórka jest zwalniana przy tym samym commit, w którym ciało staje się aktywne.

Model określa jednostki objętości, masy, entalpii i impulsu oraz grubość umownej warstwy 2D dla obliczeń masy/wyporu. Density nie może raz oznaczać kg/m³, a raz masę piksela. Nie wymaga to symulacji głębokości Y.

Strumienie na granicach kafli/chunków są księgowane raz: ilość opuszczająca A jest ilością wpływającą do B, przy tej samej transakcji/flux batch. Limit outflow nie pozwala wydać więcej masy/energii niż istnieje. Brak sąsiada nie oznacza pustki, odpływu w nicość ani braku podpory. Stosować jawny stan UNKNOWN, halo lub zapisany warunek brzegowy.

Kolejność sprzężeń jest jawna i powtarzalna: komendy/mutacje geometrii → krok ciał z ostatnim zatwierdzonym polem sił → wymiana objętości/pędu z fazami → transport materii/energii i reakcje → przygotowanie następnych zmian kolizji → commit według Foundation. Można dobrać inną, udokumentowaną dyskretyzację operatorów w obrębie tego kontraktu; nie dopuszcza się niekontrolowanego dwukierunkowego wywoływania modułów w tym samym ticku. Każdy lag sprzężenia ma znaną długość i test stabilności.

Moduły mogą mieć różną częstotliwość, lecz znają sim tick oraz rzeczywisty czas kroku. Nie pomijać losowo części kafli dla FPS bez zachowania spójnego czasu i bilansu. Jeśli symulacja nie nadąża, jawne ograniczenie aktywnego obszaru, szczegółowości lub tempa musi zachować kontrakty masy i istotne mechaniki.

Serwer jest autorytetem materii. Klienci mogą przewidywać efekty kosmetyczne; nie wymagamy deterministycznego lockstep komórek na wszystkich platformach. Deltę replikować zgodnie z AOI i ważnością, z korektą/snapshotem. Gameplayowy dym/ogień/woda jest danymi, cząstki renderujące nie ustalają obrażeń ani tlenu.

Zdarzenia odrywania, osadzania, reakcji i regeneracji mają TxId. Historia fizyki zawiera używaną geometrię/siły albo stosuje jawny resync na niedostępnej granicy. Nie odtwarzać pełnej chemii całego świata podczas korekty jednego Pawna.

## 2. Zalecenie — materia sypka

Pierwszy model: komórki z fill i typem, aktywne kafle, zachowawcze lokalne transfery. Etap proposal czyta snapshot; resolution rozstrzyga konflikty wielu źródeł do jednego celu; apply publikuje wynik. Kolejność priorytetów naprzemienna lub deterministyczny hash(cell,tick,rule), aby uniknąć stałego dryfu w jedną stronę. Sama losowa kolejność in-place utrudnia równoległość, odtwarzanie i testy.

Gęstość, tarcie/kąt usypu i mieszanie materiałów to parametry modelu, nie bezpośrednia kopia tarcia Box2D. Po uspokojeniu kafel zasypia; zmiana sąsiada, podparcia lub siły go budzi. Zachować bitmask aktywności i dirty granic; nie skanować całego świata co tick. Nie tworzyć body ani Actora per ziarnko.

Kolizja gracza z warstwą piasku potrzebuje kontrolowanego coarse proxy i reguły wypierania, nie odbudowy pełnego konturu każdego przemieszczonego ziarna natychmiast. Test: zapadanie, odsypywanie spod stóp, zakleszczenie przy ścianie, równowaga w spoczynku. Opóźnienie proxy i bilans wypieranego materiału muszą być zmierzone. Pył kosmetyczny może być cząstką; masa gameplayowa pozostaje w polu lub magazynie.

Pierwsze próby: kolumna nad pustką, dwa strumienie w jeden cel, seam z ujemnym chunk, zamknięty pojemnik, uśpienie/wzbudzenie, porównanie sum masy po 10k kroków. Dodać obiekt wypierający piasek dopiero po zachowaniu masy na samym polu.

## 3. Zalecenie — odłączone bryły

Oddzielić „luźny granular” od „spójny kawałek skały”. Material strength/bond rules decydują o spójności. Sam brak pionowego podparcia nie oznacza odłączenia, jeśli istnieje boczne wiązanie. Granica niezaładowanego chunku nie oznacza odcięcia świata.

Używać lokalnych komponentów połączonych w chunkach i grafu połączeń przez seam. Union-find pomaga przy łączeniu, ale nie rozwiązuje rozszczepienia po usunięciu krawędzi. Destrukcja uruchamia ograniczone lokalne relabel/flood work, a duże przypadki kolejkuje; stan UNKNOWN zachowuje dotychczasową własność do rozstrzygnięcia. Nie skanować całej nieskończonej skały przy każdym uderzeniu. Reguła „połączone z dolną granicą świata” nie działa w Abyss; potrzebny jawny model zakotwiczenia i zakres wykrywania.

DetachedBodyDescriptor: EntityId, material tiles/provenance, masa, środek masy, inertia, collider pieces, transform/velocity, origin/epoch i wersja. Wyliczać masę i inertia ze źródłowego pola; uproszczony collider nie może samowolnie zmienić masy. Konwersja teren→body jest jedną transakcją. Początkowy pęd wynika z poprzedniego właściciela i jawnego impulsu destrukcji, nie losowej energii z penetracji.

Collider: ograniczona dekompozycja na wypukłe części z zachowaniem istotnych otworów i grubości. Szachownica i bardzo długi cienki odłamek są testami patologii. Jeśli liczba fragmentów przekracza budżet, użyć opisanej agregacji/ziaren/magazynu drobin zachowującego masę i gameplay, nie kasować skały ani ustanawiać nowej niezniszczalności.

Body→pole dopiero po spełnieniu warunków spoczynku, wolnej objętości i braku więzów/aktywnych interakcji; zbilansować resampling i resztę objętości. Nie „przyklejać” każdej zatrzymanej skrzyni do terenu. Destrukcja wewnątrz ruchomego body wymaga zachowania pędu liniowego/kątowego fragmentów i tego samego TxId. Zachować rozsądne wartości masy/inertia i zakaz zerowej masy dynamicznej.

Ryzyko kosztu nie jest w liczbie pikseli samej tekstury, ale w liczbie aktywnych bodies, convex pieces, kontaktów, joints i historii predykcji. Mierzyć te liczniki oddzielnie.

## 4. Zalecenie — płyny

Pierwszy model CPU: zachowawcze przepływy objętości przez faces siatki, limiter dodatniości i ograniczenie sumy wypływów. Aktywne tiles, uśpione zbiorniki, jawne granice. Częstotliwość dobrać do stabilności i prędkości przepływu, a nie render FPS. Serwer nie powinien zależeć od odczytu zwrotnego GPU. SPH/pełna CFD nie jest domyślnym wyborem dla tego celu.

Prosta CA dół/bok wystarcza do demonstracji wodospadu, lecz nie daje automatycznie ciśnienia, naczyń połączonych i przepływu pod sufitem. Próba techniczna przed rozbudową: U-rurka, śluza, zamknięta kieszeń powietrza i pionowy szyb. Porównać ograniczoną relaksację ciśnienia/poziomu w aktywnych komponentach z modelem wymaganym gameplayowo. Kryteria: bilans masy, czas wyrównania, brak pompowania energii i koszt przy długim szybie. Nie deklarować „realistyczna woda” z samego obrazka opadania.

Różne płyny potrzebują reguł gęstości, wypierania i mieszalności. Nie przechowywać nieograniczonej listy wszystkich substancji w każdej komórce: ograniczona reprezentacja mieszanin z jawnie zdefiniowanym sposobem uproszczenia. Lepkość i napięcie powierzchniowe to późniejsze modele, jeśli wymagane mechaniką.

Wypór: integracja zanurzonej objętości próbkami/kształtem i siła w odpowiednich punktach body; drag oparty o prędkość względną. Mierzyć torque i stabilność częściowego zanurzenia. Przemieszczona bryła wypiera wodę, nie usuwa jej. Jeśli model płynu nie przechowuje pędu, jawnie opisać przybliżenie reakcji; nie twierdzić pełnej zachowawczej dynamiki dwukierunkowej. Unikać podwójnego wyporu z UE i adaptera.

Interfejs faz może powstać równolegle do GP-100 po gotowości Foundation; pełna biblioteka oderwanych skał nie jest koniecznym warunkiem testu U-rurki.

## 5. Zalecenie — energia, ogień, dym, reakcje

Przechowywać energię/entalpię tam, gdzie zmiany masy i faz są istotne; temperatura jest wynikiem masy i pojemności cieplnej. Samo uśrednianie temperatury dwóch różnych materiałów łamie bilans energii. Para wymienia równy przeciwny strumień ciepła; jawna stabilność dt dla przewodnictwa, limiter lub metoda niejawna dla dużych kontrastów.

Reakcje są data-driven tabelą warunków i produktów: wejściowe ilości, próg/tempo, wydzielone/pochłonięte ciepło, gaz, zmiana fazy, stan po reakcji. Kolejność rozstrzyga konflikty, aby dwie reakcje nie zużyły tej samej masy. Walidator tabel sprawdza jednostki, nieujemność i zadeklarowany bilans. Rozdzielić fizyczne zachowanie masy od świadomej grywalnej transmutacji ze źródłem/ujściem.

Ogień jest procesem zużycia paliwa i warunków spalania, nie niezależnym płonącym Actor per komórka. Tlen/utleniacze modelować tylko na poziomie wymaganym przez mechanikę; nie budować pełnej chemii atmosfery bez potrzeby. Dym gameplayowy ma ilość/koncentrację i transport; cząstki graficzne jedynie odczytują pole. Parowanie/skraplanie obejmuje ciepło utajone i ilość fazy. Test szczelnego pojemnika i granicy chunku poprzedza efektowną reakcję łańcuchową.

Wizualna liczba cząstek może się zmniejszyć pod obciążeniem bez zmiany obrażeń czy temperatury. Raportować osobno koszt transportu, reakcji, przebudowy kolizji i replikacji — wybuch może być tani chemicznie, a drogi przez kontur.

## 6. Kolejność minimalnych dowodów

Najpierw wspólny ledger i harness bilansów; potem piasek bez body oraz płyn bez chemii; następnie jeden transfer teren↔bryła i wypieranie płynu; na końcu para materiałów z przewodnictwem i jedna reakcja fazowa. Każdy krok testowany przez seam, unload/reload i multiplayer snapshot/delta. Nie tworzyć wielkiego frameworka wszystkich faz przed pierwszym poprawnym bilansem.

Budżet testować dla lokalnego wybuchu, szerokiej warstwy aktywnej wody, wielu drobin i dwóch oddalonych grup graczy. Jeśli koszt rośnie z całym odkrytym światem, problem jest w aktywacji/schedulerze, nie tylko w optymalizacji pętli.
