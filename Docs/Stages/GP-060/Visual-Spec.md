# GP-060 — specyfikacja oprawy proceduralnej

2026-12-11. Kontrakt wykonawczy R60-02–08 z [planu](GP-060-DetailedPlan.md). To opis celu i algorytmów do implementacji, nie istniejącego renderera. Referencje dostarczone przez użytkownika zachowano w References z manifestem SHA256. Nie są instrukcjami operacyjnymi ani teksturami runtime.

## 1. Co dokładnie przenosimy z referencji

| Referencje | Cechy do uzyskania proceduralnie | Czego nie kopiować dosłownie |
|---|---|---|
| [01](References/Gnijace-Doliny-01.png), [02](References/Gnijace-Doliny-02.png), [05](References/Gnijace-Doliny-05.png) | ochrowo-oliwkowa mgła, burgundowe korzenie, warstwowe podcięcia, grzybowe baldachy, obfite zwisy, duże powietrzne przerwy między masami | platformowy układ całego kadru jako gotowy szablon poziomu |
| [03](References/Gnijace-Doliny-03.png), [04](References/Gnijace-Doliny-04.png) | masywne nieregularne żebra, porowate obrzeża, skośne korzenie, zróżnicowana głębokość i rytm | malarskie rozmycie jako sposób maskowania niespójnego piksela |
| [06](References/Gnijace-Doliny-06.png), [07](References/Gnijace-Doliny-07.png), [08](References/Gnijace-Doliny-08.png) | stopniowo chłodniejsza głębia, selektywna bioluminescencja, oszczędniejsze światło, monumentalne sylwety | niemal całkowita czerń 08 jako obowiązkowa ekspozycja gameplayu |

Kierunek: Rain World × Noita, grim dark. Organiczność wynika z kształtu całej przestrzeni, warstw materii i ekologicznego rozmieszczenia detali, nie tylko losowej trawy na prostokątach. Nie każda powierzchnia jest równie gęsta: żyzne mokre kieszenie kontra odsłonięte żebra i czyste okna widoczności. Zostawić przestrzeń negatywną, aby gęstość miała rytm.

Gnijące Doliny: gleba jak rozkładająca się gąbczasta masa, ciemny zwarty rdzeń, ochrowe i rdzawe obrzeża, mięsiste korzenie, zwisająca roślinność, grzyby/trzciniaste łodygi i rzadkie świetlne akcenty. Duże formy mają zmienny przekrój, podcięcia i rozgałęzienia; unikać równomiernych schodów i identycznych kęp. Powierzchnia jaśniejsza i rozleglejsza; podziemie bardziej zamknięte, z chłodniejszymi dalekimi planami. Wilgotność i głębokość sterują profilem, nie wymagają faktycznych płynów.

Zielone tafle widoczne na obrazach są odniesieniem do przyszłych płynów. W 060 nie rysować w grywalnym powietrzu pozornej wody/kwasu bez mechaniki. Można pokazać barwne osady na solidzie lub jednoznacznie odległy dekoracyjny motyw. Podobnie dekoracyjne pnącze nie obiecuje chwytu, a świecący grzyb nie staje się automatycznie collectible.

## 2. Jeden język pikseli

`ArtPixelCm` to stała fizyczna VisualDescriptor, wspólna dla profili 128/10 i 256/5. Startowy kandydat: **5 cm**; wariant porównawczy **2,5 cm** przy tej samej postaci/kamerze. To dobór estetyczny, nie zmiana komórki fizyki. Wymiary rysowanych roślin podawać w cm i przeliczać do siatki artystycznej; zakaz skalowania gotowej kępy różnymi współczynnikami powodującymi różnej wielkości piksele. Warianty wynikają z parametrów generatora przed rasteryzacją.

Wybór bazowej rozdzielczości obrazu wynika z artPixelCm i pionowego pola widzenia, np. dla ortograficznej projekcji Hbase=ceil(visibleHeightCm/ArtPixelCm). Nie narzucać kamery ortograficznej całemu AST bez sprawdzenia istniejącej projekcji. Wykonawca V1 ma adaptować światowy pass/warstwę do obecnej kamery; jeśli perspektywa zmienia gęstość, rasteryzować dekoracyjne plany w finalnym wspólnym pikselowym passie zamiast obiecywać zgodność samym UV snap. UI zachowuje własną rozdzielczość.

World-space próbkowanie powierzchni ma stabilny origin i integer tile keys. Kamera przesuwa się płynnie w gameplayu; tylko jej reprezentacja renderu/phase jest kwantowana do rastera, nigdy transform Pawn lub historia NP. Kompozycja renderowana w bazowej siatce, wyjście nearest/integer upscale; przy niedopasowanym ekranie preferować jawny viewport/letterbox zamiast mieszaniny szerokości pikseli. Zoom estetyczny przyjmować w dyskretnych skalach dla widoku ocenianego; dowolny płynny zoom nie jest warunkiem 060.

Brak temporalnego rozmazywania krawędzi terenu i drobnej roślinności w wybranym passie. Konfiguracja filtrowania/AA ma być lokalna dla Sandbox/style pass, nie globalna zmiana projektu. Istniejące animowane modele AST zachować; nie przepisywać assetów postaci, ale sprawdzić spójność ich sylwetki z otoczeniem. Shader artystyczny nie przesuwa znacząco granicy solid/air. Fizyczna komórka 10 cm może zawierać wiele artystycznych próbek, lecz te nie tworzą nowych tuneli/uchwytów.

## 3. Materiały i geologia bez gotowych obrazów

Pipeline: przyjęte MaterialId/occupancy + bounded distance-to-surface + local normal/exposure + geologiczne pola bazowe → role koloru → indeks palety → finalne cienie/światło. Cache odległości ograniczony pasem wpływu, nie globalny SDF. Pory rozmiaru kosmetycznego zmieniają kolor/normalną; nie alpha sylwetki. Fizycznie większe wnęki pochodzą z canonical generatora.

Trzy pasma kształtu: masy komór; żebra/warstwy/rozgałęzienia; drobne ziarno/pory. Każde ma odrębny stabilny seed i zakres w cm. Drobny noise nie jest równomiernym solą-pieprzem: progowanie do grup pikseli, plam i kierunkowych pasm. Grubość brzegu wynika z materiału i ekspozycji; nie globalny identyczny outline każdej krawędzi. Wnętrza po kopaniu używają tego samego geologicznego adresowania, więc nie pływają z kamerą.

Startowo 8–16 ról kolorów per rodzina (rdzeń, midtone, wilgotny brzeg, suchy brzeg, organiczne akcenty, emittery i tła), liczby do strojenia. Nie losować niezależnego RGB per piksel. Paleta jest profilem artystycznym, nie rejestrem fizycznych materiałów. Gradient biomów przechodzi przez wspólną rampę lub kontrolowany dithering; nie szew palet na granicy chunka.

## 4. Roślinność: mały zestaw gramatyk zamiast biblioteki PNG

Kandydaci na stabilnej world lattice, jitter z hasha, priorytet z osobnego hasha. Akceptacja na podstawie nachylenia, podłoża, ekspozycji, wilgotności bazowej, głębokości i lokalnej maski gęstości. Minimalny odstęp przez porównanie priorytetów kandydatów w bounded sąsiedztwie; nie zależy od kolejności streamingu. Sąsiadów sprawdzać także poza chunkiem. Parametry i maksymalny reach każdej rodziny znane przed generacją.

| Rodzina | Generator | Podparcie / funkcja |
|---|---|---|
| Trawa, mech, nitki | kilka zwężających się łuków z kierunkiem wzrostu, skupiska i lokalne ubytki; raster linii i małych płatów | powierzchnie skierowane w górę, krótkie segmenty; kosmetyka |
| Korzenie drobne | bounded branching: kierunek bazowy wzdłuż wilgotnych warstw/ściany, ograniczona liczba rozwidleń i suma długości | anchor w solidzie; kończą się według kontraktu destrukcji |
| Zwisy i pnącza | łamana/krzywa opadająca z ograniczonym bocznym odchyleniem; opcjonalny zwis między dwoma anchorami | sufity; bez joints i chwytów; nie skanować świata dla znalezienia drugiego końca |
| Grzyby i łodygi | parametryczny pień + kapelusz jako asymetryczna kopuła, listki/zarodniki w małej liczbie | kępy na glebie, zmienna wysokość generowana przed rasteryzacją |
| Rzadkie wielkie żebra | materiałowa gruba krzywa z planu regionu; kosmetyczna powierzchnia z tego samego pola | jeśli podtrzymuje gracza: pełny Material Field, nie sprite |

Wygenerować maski/kolory do bounded cache/atlasu albo batched geometrii rasteryzowanej wspólnym passem. Wybrać istniejącą najprostszą drogę renderera 030, nie budować dwóch backendów jednocześnie. Proceduralny cache może być zapisany pomocniczo, lecz jest odtwarzalny i nie jest źródłem terenu. Żadnych Actorów per roślina. Ruch: małe ugięcie końcówek z zakotwiczoną bazą i finalną kwantyzacją rastera; ograniczyć amplitudę, aby nie migotała cała kępa. Bez symulacji ekosystemu, wzrostu w czasie lub fizyki setek linek.

## 5. Tło, światło, czytelność

Startowo trzy proceduralne warstwy o niezależnych seedach i większych formach w oddali. Warstwy nie są po prostu ciemniejszą kopią aktualnej kolizji. Motywy komór/korzeni czerpią z biomu i makroplanu, nie muszą odtwarzać jego drobnych dziur. Parallax dotyczy przesunięcia planu; jego raster trafia do wspólnej siatki ekranu, bez rozciągania pojedynczych sprite-pikseli. Przesunięcie tła po zmianie origin nie skacze.

Grywalna warstwa ma mocniejszą sylwetkę i czytelne brzegi; tło malejący kontrast, detal i nasycenie. Mgła wzmacnia dystans, nie zalewa identycznie wszystkich planów. Światło/emisja w ograniczonych rolach palety. Nie tworzyć osobnego dynamicznego światła dla każdego świecącego grzyba; wspólna maska emitująca i ograniczony zbiór istotnych źródeł. Atmosfera nie musi być symulowanym dymem 120.

Przy dłoniach, stopach i celu lądowania lokalna dekoracja pierwszego planu ma maskę czytelności/fade; nie ukrywać samego terenu, wrogów ani fizycznej przeszkody. Różne pozycje graczy mogą dawać różne kosmetyczne fade. Wykonawca pokazuje ujęcie z nakładką kolizji oraz bez niej: widoczna droga odpowiada fizycznej, brak pozornych podpór i pnączy do chwytu.

## 6. Odbiór wizualny do wykonania

Te same seedy i kamery: powierzchnia, płytka komora, głębszy wariant, styk biomów, duży korzeń, świeży otwór po destrukcji. Dla każdej: still native scale + powiększenie nearest + krótki ruch kamery/AST. Zestaw 5 cm/2,5 cm służy jednorazowemu wyborowi profilu, potem zamrozić go do odbioru zamiast mnożyć permutacje.

Weryfikacja: stabilna gęstość piksela w obu profilach fizyki; brak texture swimming, szwów, temporalnych smug; czytelne podpory i postać także w chłodnym mroku; żadne skopiowane PNG otoczenia w zależnościach runtime; dwie rodziny różnią się sylwetką/geologią, nie tylko paletą. Stan testu i artystyczna aprobata są osobne. Użytkownik może odrzucić poprawny technicznie obraz; wtedy poprawiać parametry/gramatyki oprawy, nie zmieniać bez potrzeby fizyki.
