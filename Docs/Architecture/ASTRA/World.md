# GP-060–090 — generacja, streaming, Abyss i regeneracja

A-005–010. §1–4 **SPEC — WIĄŻĄCE** z wyjątkami oznaczonymi „Zalecenie/Kandydat”. §5 to plan weryfikacji. Kontrakty danych i commit są w [Foundation](Foundation.md), nie definiujemy ich ponownie.

## 1. SPEC — WIĄŻĄCE: wspólny model

Region logiczny, chunk danych, kafel symulacji i domena fizyki są różnymi pojęciami. Nie wiązać ich na stałe 1:1. Jeden region może zawierać wiele chunków; jedna aktywna domena obejmuje kontaktujące się części kilku regionów. Biome nie jest właścicielem zapisu ani osobnym zegarem.

WorldDescriptor utrzymuje seed, wersje generatora/reguł i konfigurację. RegionPlan zawiera węzły makrotopologii, kanoniczne portale graniczne, przypisanie biomów i zarezerwowane miejsca funkcji. GeometryBuild wypełnia plan lokalną materią. DerivedBuild tworzy kolizję/traversal/render. Rozdzielenie pozwala zmieniać styl wizualny bez losowania nowej przechodniości.

Generator jest odtwarzalny dla przypiętych wersji i wejść. Nie zakładać bitowej deterministyczności float między platformami bez testu; baza wysłana przez serwer/checksum pozostaje zabezpieczeniem. Każdy etap ma oddzielny deterministyczny strumień losowości lub hash (seed, coordinate, purpose, version). Kolejność ładowania regionów nie może zmieniać ich wyniku.

## 2. SPEC — WIĄŻĄCE: topologia, biomy i przejścia

Portale na wspólnej granicy wyznacza kanoniczny EdgeKey obu regionów, niezależny od tego, który wygenerowano pierwszy. Szerokość, wysokość, kierunek i wymagane zdolności przejścia mają wspólny deskryptor. Obie strony muszą go respektować. Halo jest częścią danych generacji, nie późniejszym retuszem szwu.

Najpierw ustalić graf korytarzy/pomieszczeń i istotne połączenia/progresję, potem rzeźbić materię z zachowaniem wymaganych obszarów przejścia. Nie uzyskiwać przechodniości wyłącznie przez wielokrotne losowanie noise i flood-fill aż „wyjdzie”. Graf może być skierowany; pułapka bez wyjścia i świadomie jednokierunkowy spadek muszą być odróżnione.

BiomeConfig opisuje zakresy rozmiarów jaskiń, rytm zwężeń/otwarć, materiały, wilgotność/temperaturę początkową, ekologiczne/POI reguły i paletę. Rodzina biomów może zależeć od X i głębokości, ale granica nie może łamać portalów. Nie mieszać arbitralnie właściwości chemicznych materiałów przez interpolację kolorów. BiomeConfigHash jest częścią wersji świata.

Walidator generacji sprawdza zdolności dostępne na danym etapie progresji: clearance, lądowanie, powrót/odwrót, zasoby ratunkowe. Docelowa destrukcyjność pozostaje; rezerwacja przejścia obowiązuje podczas tworzenia bazy, nie jest flagą niezniszczalności. Gracz nie dostaje narzędzia destrukcji przed zdolnością radzenia sobie ze skutkami w zakresie ustalonym przez projekt.

Zalecenie algorytmu: makrograf na regionalnej siatce/portalach, kontrolowany spanning backbone + dodatkowe cykle, komory jako połączenia pól odległości/kształtów, korytarze ze zmiennym promieniem, małoskalowy noise i lokalny cellular automaton poza zarezerwowanym clearance. Następnie ograniczona naprawa konkretnych nieudanych połączeń. Unikać globalnego SDF całego świata i kosztownego solvera optymalizacyjnego dla każdego chunku. WFC może dekorować lokalne POI po spełnieniu topologii, nie jest podstawą gwarancji nieskończonego świata.

## 3. SPEC — WIĄŻĄCE: scheduler, wieloregionowość i Abyss

Aktywność jest sumą zainteresowania wszystkich graczy, plus zależności kontaktów, więzów, pocisków i przepływów. Nie streamować wyłącznie wokół hosta. Dodać histerezę i wyprzedzenie ruchu, aby granica AOI nie powodowała thrashingu. Niezależne oddalone grupy nie dzielą jednego ogromnego układu float.

Fizyka używa lokalnych originów. Domena może na początku obejmować jeden mały aktywny obszar; przed GP-070 musi istnieć dowód niezależnych oddalonych graczy. Gdy domeny mogą zacząć oddziaływać, połączenie/transfer następuje przed kontaktem, z halo obejmującym osiągalny ruch i więzy. EntityId pozostaje ten sam, a tick handoff nie podwaja sił. Przy braku gotowości transferu opóźnić aktywację/ograniczyć wejście w niegotowy obszar w jawny sposób, nie przepuścić gracza przez brakującą kolizję.

Split następuje dopiero po utracie zależności i histerezie; długi więz łączący grupy wymaga wspólnej domeny lub jawnie zaprojektowanego modelu sprzężenia, nie cięcia liny przez scheduler. Ruchomy obiekt jest właścicielem materii niezależnie od regionu, w którym aktualnie znajduje się jego środek.

Scheduler rozdziela:
- krytyczne dla najbliższego ticku: kolizje/stan graczy i commit;
- bliskie: generation/halo/meshing i aktywne sprzężenia;
- odroczone: dekoracja, kompresja, checkpoint, regeneracja kandydata.

Budżet jest wspólny dla CPU, pamięci, kolejek, bandwidth i main-thread commit. Nie uruchamiać jednocześnie pełnej liczby workerów UE i dodatkowego niezależnego pool Box2D. Zapobiegać zagłodzeniu niskiego priorytetu, ale nie poświęcać deadline kontaktów dla dekoracji. Mierzyć p95/p99 oraz zaległość, nie tylko średnie.

Abyss nie ma zaprojektowanego ostatniego poziomu. Współrzędne pozostają ograniczone zakresem typu; overflow jest kontrolowanym błędem, nie zawinięciem do innego regionu. Proceduralna nawigacja makro i seed nie wymagają materializacji wszystkich regionów nad graczem. Głębia jest parametrem funkcji biomu/trudności, bez tablicy na każdy poziom od zera. Parametry muszą pozostać numerycznie stabilne, bez wzrostu do nieskończoności.

Odładowanie zatrzymuje lub upraszcza symulację według jawnego modelu. Do czasu decyzji produktu nie udawać, że pełna chemia/płyny działały offline. Event timestamps i analityczne modele uproszczone wymagają osobnej walidacji zachowania po ponownym wejściu. Model nie może wymagać nadrobienia miliardów ticków po długiej nieobecności.

Zalecenie: wariant początkowy „zamrożony zimny region” z zapisanym stanem; później wybrane procesy analityczne. To propozycja wymagająca akceptacji zachowania świata, nie samodzielnie narzucona zmiana wizji.

## 4. SPEC — WIĄŻĄCE: regeneracja i ochrona

Kandydat regeneracji obejmuje region i domknięcie istotnych zależności granicznych. Sprawdzić wszystkich graczy i przewidywany margines wejścia, claims/chronione lokacje, ruchome bryły/więzy, ważne przedmioty, aktywne transfery oraz stan zapisu. „Żaden Pawn w AABB teraz” jest niewystarczające.

Protokół:
1. Wybierz kandydata i zapisz oczekiwane epoch/revisions/protection revision.
2. Przygotuj bazę nowej epoki i pochodne bez zmiany aktywnego świata.
3. Zarezerwuj krótki commit; ponownie sprawdź zajętość i zależności. Jeżeli gracz/claim/obiekt wszedł, odrzuć albo odłóż; nie teleportuj go.
4. Zatwierdź transakcję nowej epoki z ledgerem materii/lootu i trwałym rekordem.
5. Unieważnij stare joby, uchwyty i subskrypcje; dostarcz nowy snapshot. Dopiero po recoverable commit sprzątaj stare dane zgodnie z polityką odzyskiwania.

Sąsiedni region nie musi zmienić epoki tylko dlatego, że nadszedł globalny czas regeneracji. Zachować jego faktyczny stan. Na granicy płynu/temperatury/stabilności bryły transakcja ma jawne warunki brzegowe: regeneruj zgodny klaster albo odłóż część. Nie tworzyć ukrytej ściany i nie teleportować wody jako łatki seam. Regeneracja jest zamierzonym źródłem/ujściem materii z zapisanym bilansem, a nie awarią zachowania masy.

Progresja gracza i wydane unikalne nagrody należą do trwałego ledgeru. Odtworzenie POI nie przyznaje ponownie już wykorzystanej nagrody bez jawnej reguły. Los luźnych przedmiotów i konstrukcji, zasięg/trwałość claimów, częstotliwość i ratunek po destrukcji wymagają decyzji użytkownika (Risks). Dopóki nie ustalono polityki, nie kasować takich danych.

Chronione regiony mogą rosnąć bez końca na dysku; brak arbitralnej głębokości nie zapewnia ograniczonego rozmiaru zapisu. RAM ma eviction, zapis ma mierzone użycie, alarm i zatwierdzoną politykę pojemności. Nie przekształcać limitu dysku w niejawne usunięcie bazy gracza.

## 5. Próby rozstrzygające

GP-060: seed corpus zawierający wąskie tunele, cykle, pionowe ciągi i styk biomów; właściwy AST profil, a nie abstrakcyjny punkt.
GP-070: gracze rozchodzą się, spotykają, przeprowadzają bryłę i więz przez seam; jeden id i brak podwójnego kroku; odrzucenie wyniku starego jobu po rebase/unload.
GP-080: bardzo dalekie dodatnie/ujemne współrzędne, zgodność portalów niezależnie od kolejności generacji; żadnej alokacji proporcjonalnej do absolutnej głębokości.
GP-090: wejście gracza w ostatniej chwili, nowy claim podczas prepare, płyn/bryła przez granicę, crash przed/po commit, pakiet starej epoki, reconnect i nagroda POI. Stosować istniejący harness transakcji z GP-050.
