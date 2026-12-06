# GP-030 — końcowa ocena wariantów rozwoju
2026-12-06 | FINAL ANALYSIS, nie odbiór etapu ani decyzja Pawła. Zastępuje wcześniejszą rekomendację PARTIAL REWRITE z 5e5bc0a. Podstawa: raporty 01–09 (z deltami), 12, nowe wyniki Testera04 9ed95792 oraz b58e7d97857ce4f1625f76cc01d55b3085a2497f, aktualny main 4423ee9434de054ee79b6cf6490798fd5870960b i bezpośrednio zweryfikowane 112/112 źródeł modułu oraz 124/124 wejść manifestu INT25.

## Werdykt: CONTINUE
Zachować działające Field/Contour/Publication/Consumer/Lifecycle i rzeczywisty wspólny most J1/J2/J3/Box2D/NP. Tester04 potwierdził obecny build bez overlay i napraw, zarówno SP A3 (edit/rebase/retire/reload, realne pixele), jak i ordinary native MP: obie role przekraczają seam, TX1/TX2 zgodne, autoryzowane usunięcie, stara podpora wycofana, host spada o ~20 cm na istniejącą niższą podłogę, klient zachowuje podporę, geometry2/NP aligned, realny render obu ról. Nie wykazano regresji tej funkcjonalności wskutek równoległości GP020/030. Wcześniejsze MP NOT_RUN było blokerem orkiestracji, nie defektem.

Wcześniejszy PARTIAL REWRITE wynikał z niepewności co do aktualnej integracji i kosztu historycznych adapterów. Dziś niewykazana wada nie uzasadnia wymiany już działających komponentów. CONTINUE oznacza świadome ukończenie braków na aktualnym kodzie, nie automatyczne importowanie starych branchy. Mały nowy adapter dla niezintegrowanej funkcji jest zwykłą kontynuacją; jeżeli pomiar udowodni wadę istniejącej ścieżki, selektywna wymiana pozostaje dopuszczalną decyzją techniczną, nie strategią wyjściową.

## Porównanie kosztu
Skala 100 = pozostały nakład CONTINUE; identyczny docelowy zakres GP030, włącznie z minimalnymi granicami 040/050, nie realizacją tych etapów. Przedziały heurystyczne, nie roboczogodziny ani zmierzone tokeny. Obciążenie Astry względne do hipotetycznego przydziału tego samego trudnego zakresu (100 przy CONTINUE), żadnego przydziału tu nie dokonano.

| Wariant | Pozostała praca | Ryzyko | Integracja | Względne obciążenie Astry |
|---|---:|---|---|---:|
| CONTINUE | 100 | Średnie; F5/native i F6 skala jeszcze niepotwierdzone | Najniższy: jedna aktualna baza, zachowany działający seam | 100 |
| PARTIAL REWRITE istniejących adapterów z góry | 115–150 | Średnie–wysokie; ryzyko regresji działającego MP | Dodatkowy koszt ponownego połączenia fizyki, renderu, wire i NP | 115–160 |
| REBUILD rdzenia i mostu | 170–240 | Wysokie/bardzo wysokie | Najwyższy: ponowne rozwiązanie atomowości, topology, authority, MP | 160–240 |

Szacunki nie wynikają z liczby commitów/testów. Zmiana podstawy skali względem poprzedniego raportu jest jawna, więc liczb nie należy odejmować bez normalizacji. Brak dowodu, że przebudowa działającej części jest tańsza. Jeżeli PARTIAL REWRITE ogranicza się do dopisania cienkich brakujących adapterów, praktycznie pokrywa się z CONTINUE.

## Konkretne dyspozycje
- Field, Contour, Publication, Consumer, Lifecycle: zachować; poprawiać tylko konkretne zmierzone wąskie gardło. Używać kompletnego halo/immutable snapshot i single writer/CAS.
- Native J1 renderer/GeometryClosure: obecny side128, dwa owners/pakiety, ograniczone run/resident; zachować bieżący fixture jako dowód, uogólniać wspólnie field, render, solver i transport dopiero dla wymaganego profilu. Nie usuwać guardów.
- B F5: portable journal i oracle zachować. Native durability/restart, CAS/acknowledged head, aktualny codec i autoryzacja nadal potrzebują implementacji. Jeżeli adapter prostszy od przenoszenia historycznego fixture, napisać cienki adapter. Nie mnożyć writerów.
- C F2/F3: Query/negative cases/descriptor oracle zachować. Stare trzy CP114 generated headers nie są aktualnym INT25; wdrożyć minimalne read-side rozpoznanie exact local lease/FeatureKey/descriptor oraz gates. Host support retirement PASS nie jest dowodem klientowego resolvera dla pełnej akcji.
- CP127: zachować receiver i wiedzę o lifetime/jthread oraz cross-binding. Rzeczywisty MP obecnie dowodzi skutecznego TX2/digest/geometry/NP; nie dowodzi pełnych niezależnie wyeksportowanych canonical bytes MIN ani native Windows build receivera. Jeśli wymóg tego dowodu nadal obowiązuje, najpierw sprawdzić prostszą zgodną instrumentację, nie odbudowywać całego starego harnessu.
- F6: historyczne A F6 izolowane pomiary/reference, nie drugi produkcyjny renderer. Zmierzyć rzeczywistą reprezentatywną scenę i wybrać D-02; rzeczywisty snapshot MP 15.32/15.51 ms frame i 251/235 µs step to tylko snapshot, nie benchmark. Nie powtarzać dotychczasowych seam prób bez zmiany granicy.
- GP040: istniejący kod Astry a4e3ff0a, cztery podstawowe nagłówki fa3f40ec są identyczne z INT25. Zachować adapter i historyczne kontrakty; aktualny gameplay callsite, profile, admission, drive/NP, AnimBP i realna akcja pozostają 040. GP050 nie rozpoczynać bez autoryzacji; brak trusted producer blokuje late join, nie GP030.

## Co zachować nawet przy ewentualnej późniejszej przebudowie
Aktualny GP020, Pendulum-H, rig, role writer, reset/logout, pacing/cache/NP; field/contour/raster i ich deterministic/negative oracle; pełny kontrakt ID/stamps/lease/receipt/cutover, UNKNOWN != air, solid-left/ghost, immutable snapshot; actual SP/MP proof, F5 fault matrix, C exact descriptor i gate tests, F6 pixel/scale data, CP114/127 patch i dowody, GP040 lokalny kod i asset boundary; wszystkie gałęzie i archiwa. Nie kasować ani przepisywać historii.

## Warunki zmiany decyzji
Wykazany problem skali, którego nie można rozsądnie usunąć w istniejącym rdzeniu; konkretny defekt kontraktu na aktualnym profilu; lub udowodniony niższy koszt wymiany danego modułu przy zachowaniu wymaganych zachowań. Żaden nie został dziś stwierdzony dla rdzenia. GP030 nadal NOT_ACCEPTED; ryzyka F5/F6 i pełnej integracji są zadaniami do wykonania, nie brakiem danych blokującym start Astry. Ostateczny wybór i przydział pozostają u Pawła.
