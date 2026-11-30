# GP-020 — fizyka, AST i sieć

Zakres: A-001–004; §1–4 **SPEC — WIĄŻĄCE**. §5–7 to zalecenia migracji i uzasadnienie. Stan kodu i dowody: [Evidence](Evidence.md). Ta specyfikacja nie przyznaje slotu runtime ani nie znosi pauzy użytkownika.

## 1. SPEC — WIĄŻĄCE: właściciele i krok

| Warstwa | Jest właścicielem | Nie jest właścicielem |
|---|---|---|
| AST input/StateManager/akcje | intencji, wyboru mechaniki, parametrów zdolności | ostatecznej pozycji po kontakcie |
| Koordynator domeny 2D | ticku, członkostwa, komend, historii i kolejności commit | renderDeltaTime i kolejności Actor Tick |
| Box2D | pozycji/prędkości fizycznych brył, kontaktów i więzów | progresji, identyfikatorów sieciowych i plików zapisu |
| Adapter Mover | mapowania intencji i wyników na istniejące sync/mode/ground contracts | drugiego rozwiązania ruchu po solverze |
| Prezentacja | interpolacji, animacji, IK i efektów | kolizji gameplayowych |

Zegar ma racjonalny krok (np. 1/60 s jako kandydat startowy) i monotoniczny numer ticku. Integer StepMs=16 z interfejsu nie definiuje samodzielnie 60 Hz. Mapowanie zegara Network Prediction na tick domeny ma jeden jawny kontrakt; bez mieszania world time, czasu ściennego i czasu symulacji.

Kolejność ticku: przyjmij zatwierdzone zmiany członkostwa/trybu i gotowe transakcje geometrii → zbierz intencje dla ticku → oblicz napędy/więzy → wykonaj solver → zapisz stan i zdarzenia → opublikuj wynik do Mover/replication → prezentuj. Brak pakietu klienta nie zatrzymuje całego serwera: jawna ograniczona polityka hold-last/neutral, z numerem ostatnio użytej komendy. Walidacja serwerowa odrzuca przyszłe/spóźnione poza oknem i niedozwolone intencje.

Każda rola sieciowa zna właściciela body. Simulated proxy wizualnie interpolowany nie wprowadza równolegle drugiego fizycznego ciała kolizyjnego. Kolizyjny proxy używany w predykcji musi reprezentować właściwy czas domeny, nie opóźniony transform renderu. Zmiana trybu, respawn, logout, reset, rebase i przejście domeny są zdarzeniami tickowymi, a nie losowym skutkiem callbacku.

## 2. SPEC — WIĄŻĄCE: napęd i kontakty

Konwersja UE cm ↔ solver SI jest centralna; masa, moment bezwładności, siła, impuls, moment siły i prędkość kątowa nie mogą dzielić jednej nieopisanej skali. Parametry ruchu pobierać z faktycznych AST danych; nie zamrażać wartości testowej jako definicji sprintu/skoku.

Napęd styczny bazuje na względnej prędkości punktów kontaktu. Dla stycznej t, podpory o prędkości v_s i rotacji omega_s:
v_rel = dot(v_p + omega_p×r_p − v_s − omega_s×r_s, t).
Efektywna odwrotna masa = 1/m_p + 1/m_s + (r_p×t)^2/I_p + (r_s×t)^2/I_s, z zerowym wkładem ciał statycznych i zablokowanych osi.
Żądany impuls z różnicy do v_target jest ograniczony przez F_drive·h oraz dostępny budżet trakcji. Na podporę dynamiczną działa przeciwny impuls w jej punkcie kontaktu. Nie dublować tego samego tarcia przez kontakt solvera i sztuczny motor.

Powyższe określa znaczenie kontraktu, nie nakazuje konkretnej implementacji impulsu zamiast ograniczonego joint motor. Budżet trakcji może korzystać z obciążenia kontaktu, ale musi obsłużyć pierwszy kontakt, jego utratę i opóźniony impuls z poprzedniego kroku; impuls uderzenia nie daje nieograniczonej siły biegu. Zmiana liczby mikro-kroków nie zwiększa sumarycznego budżetu za sekundę. Brak inputu może oznaczać ograniczone hamowanie, nie natychmiastowe v=0. Air control jest jawną mechaniką napędu, a nie tarciem o niewidzialną podporę.

Skok stosuje ograniczony impuls i reakcję na dynamiczną podporę; coyote time i buffering są częścią historii stanu akcji. Wymuszenie przesunięcia przez root motion jest żądaniem ruchu/napędu, które może zostać zatrzymane. Procedura anty-stuck/teleport ratunkowy jest osobną, serwerowo zatwierdzoną akcją, nie codziennym rozwiązaniem penetracji.

Kontakt ma tolerancję wynikającą z rozdzielczości, skin i tolerancji solvera. Wymaganie absolutnie zerowej penetracji byłoby błędne. Mierzyć maksimum i czas naruszenia, prędkość odseparowania, energię, tunneling i stabilność spoczynku. Stabilność potwierdzić dla mas/rozmiarów docelowej mechaniki oraz przy zmianie terenu, nie tylko dla jednego klocka.

## 3. SPEC — WIĄŻĄCE: AST, więzy i teren

Istniejące animacje, input i semantyka akcji pozostają; fizyczny adapter zwraca wiarygodne floor/support/velocity/mode. Dynamiczna baza ma EntityId i lokalny punkt/normalną, a jej ruch jest uwzględniany jeden raz. Nie dodawać ponownie based movement do przesunięcia już wyliczonego przez Box2D.

Pendulum: prawdziwe ciała, lokalne kotwice i właściwe więzy; zachować masę, geometrię i topologię native mechaniki. Nie zastępować jej podobnym rekwizytem jako dowodem kompatybilności. Aktywacja backendu najpierw waliduje komplet deskryptorów; dopiero potem atomowo wyłącza stary solver i włącza nowy. Niekompletne hooki powodują kontrolowaną odmowę, nie półaktywną hybrydę.

Lina/grapple: więz maksymalnej długości przenosi naciąg, nie ściskanie; zwijanie ma limit siły/pracy. Kabel renderujący nie jest drugim solverem. Łańcuch wymagający zderzeń to wiele ciał/więzów w jednej domenie, z filtrowaniem sąsiadów. Obowiązkowe przypadki: luz→naciąg, obciążenie obu końców, zerwanie/utrata kotwicy, odbudowa historii. Nie zakładać wrappingu liny bez osobnego projektu.

Ragdoll gameplayowy pozostaje 2D: planar rig ciał/więzów steruje wizualnym szkieletem 3D. Przejście capsule↔ragdoll przekazuje pęd i wyłączność kolizji w jednym ticku. Active ragdoll stosuje ograniczone momenty, tłumienie i cele z animacji; nie teleportuje kości. Powrót wymaga sprawdzenia wolnego miejsca dla kapsuły i autorytatywnej decyzji. Czysto wizualny ragdoll nie spełnia testu fizycznej interakcji. Szczegółowy rig wybrać po próbie na istniejącej postaci.

Kotwica terenu zawiera chunk/epoch/revision oraz cechę geometrii; kotwica bryły EntityId+lokalny punkt. Zniszczenie podpory invaliduje lub przekazuje kotwicę w tej samej transakcji (Foundation). Bez automatycznego wskazania najbliższej innej ściany. Obiekty dynamiczne nie mogą stać się bryłą Material Field jednocześnie z pozostawieniem dawnych komórek.

## 4. SPEC — WIĄŻĄCE: sieć i historia

Jednostką koordynacji predykcji jest ograniczona domena oddziaływań, nie niezależny świat na każdego Pawna. Predykcja obejmuje lokalnego gracza oraz domknięcie istotnych kontaktów/więzów, z halo przyszłego ruchu. Jeżeli domknięcie przekracza budżet, jawnie ograniczyć predykcję dalszych obiektów i przejść do autorytatywnego stanu; nie odcinać po cichu oddziałującej połowy więzu. Nie rollbackować całego nieograniczonego świata materii.

Historia zawiera: tick/epoch/origin, ciała i więzy, tryby/zdolności i bufory inputu, członkostwo, komendy, rewizje kolizji, niezatwierdzone zdarzenia. Trwałe efekty mają stabilny EventId; replay nie daje drugi raz lootu, obrażeń ani dźwięku potwierdzonego jako jednorazowy. Historia ma limit czasu i bajtów; pakiet poza oknem wymaga kontrolowanego resetu predykcji. Usunięcie/utworzenie body jest częścią tej historii.

Lokalny snapshot solvera i sieciowy snapshot aplikacji są odrębnymi formatami. Stan pozycji/prędkości jest poprawną podstawą przybliżonego restartu, lecz nie wolno nazywać go wiernym odtworzeniem kontaktów/jointów. Rebind user data i callbacków po restore jest obowiązkiem adaptera. Nie przyjmować surowych obrazów pamięci od niezaufanego klienta. Eksperymentalne snapshoty Box2D wymagają przypiętej kompatybilności i obsługi błędu restore.

Przed docelowym odbiorem porównać: odtworzenie lokalne z tej samej historii oraz korektę z autorytatywnego stanu na drugiej instancji. Przy topologii niedostępnej w historii dozwolony jest jawny barrier/resync; nie stosować najnowszej kolizji do dawnych ticków. Lokalnie spekulowana destrukcja może być efektem wizualnym, zanim serwer i gotowa geometria zatwierdzą ruch przez otwór.

Metryki rozdzielić:
- stan authority i prediction o identycznym tick/epoch/revision;
- wielkość i częstość korekt, replay ticks oraz koszt;
- wiek wyświetlanego stanu i opóźnienie reakcji na input;
- widoczne drgania i błędy kontaktów;
- RTT/jitter/loss osobno od niezsynchronizowanych zegarów ściennych.

## 5. Zalecana najkrótsza migracja

1. **Zachować D, nie zaczynać E/F nowego backendu.** Przypiąć kod, testy, manifesty. D2 runtime build już istnieje; sprawdzić zgodność przed ponownym buildem. Kontynuacja po zdjęciu pauzy i dopuszczeniu zasobów.
2. Z istniejącej telemetrii wyznaczyć tę samą klatkę i role. Jeden celowany runtime dopiero dla brakujących danych czasu/prezentacji oraz logout/reset. Nie powtarzać scenariusza bez hipotezy. Próg 25 cm przy porównaniu dwóch różnych czasów nie dowodzi desync solvera.
3. Mały eksperyment integracji koordynatora: dwa Pawn, odwrócona kolejność callbacków, brak komendy, zmiana trybu, logout/late join. Jedno wejście i jedno wyjście ticku. Zachować użyteczne World32/Session32 i motor, oddzielić fixture od runtime. Najpierw ustalić seam Mover/NP na faktycznym UE5.8.1; nie poprawiać engine ring buffer bez dowodu przyczyny.
4. Jeden persistent świat predykcji domeny, bez PredictCold32 per Pawn per tick. Native seed/deskryptory muszą objąć wszystkie wymagane ciała/więzy. W obecnym kodzie MakeSeed odmawia native fixture: same hooki Pendulum nie zamkną zadania.
5. Zatwierdzony mały zakres shared hooks, potem rzeczywisty native Pendulum host/client oraz utrata kotwicy. Zachować przywracalny v2 i jego celowaną regresję. Zgoda architektoniczna nie zastępuje wymaganej zgody na konkretną modyfikację shared.
6. Minimalny planar ragdoll/recovery i dowód zgodności reprezentatywnej akcji AST przed zamknięciem decyzji GP-020. Nie budować od razu całej biblioteki lin/mostów. Pełny tuning active ragdoll można zaplanować oddzielnie, ale wykonalność i koszt integracji nie mogą pozostać założeniem.
7. Mały test zmiany konturu pod stopą i zniszczenia podpory jako wspólna granica GP-030–050. Nie czekać na pełny generator.

Nie ma podstaw do porzucenia Box2D. **Ślepą uliczką jest produkcyjne utrwalanie zimnej rekonstrukcji świata na każdego gracza, dwóch właścicieli fizyki i łatanie tego rosnącymi progami korekcji.** Nie jest nią sam wspólny solver D.

## 6. Dlaczego ten kompromis

Box2D ma gotowe kontakty, CCD, joints i nową ścieżkę snapshots; własny solver zwiększyłby koszty najbardziej ryzykownej części. K jest wartościowy dla zapytań, lecz dopisanie do niego dwukierunkowej dynamiki, friction, joints i rollbacku odtwarza silnik fizyki.

Oficjalny autor Box2D zaleca geometric mover dla rollback multiplayer i dynamic mover dla fizycznych interakcji, zwykle single-player. To realny koszt wybranego przez użytkownika połączenia celów, nie dowód niemożliwości. Wybór dynamicznej postaci jest świadomy: wymaga ograniczonych domen predykcji i sprawdzania sieci od początku. [Dokumentacja moverów](https://box2d.org/documentation/md_character.html).

Snapshot API jest eksperymentalne; obraz nie zachowuje user data, a błąd uszkodzonego obrazu może pozostawić świat bezużyteczny. Dlatego nie jest formatem trwałego świata PWG. [Dokumentacja snapshots](https://box2d.org/documentation/group__snapshot.html).

## 7. Minimalny pakiet dowodowy

Macierz: gracz↔lekka/ciężka bryła, klin między ścianą a pendulum, stos, pochyła/ruchoma/obracająca się podpora, skok z niej, skrajne proporcje masy, pierwszy kontakt, stop/start/air control, niszczenie podpory, dwaj gracze naciskający ten sam obiekt; potem late join/logout/reset, wymuszona korekta i topologia podczas replay. Nie każdy commit wymaga pełnej macierzy.

Dla zmiany motoru wystarczą dotknięte przypadki motoru plus wybrany native MP. Dla zmiany lifecycle: cykl lifecycle i kontakt współdzielony. Offline invariants poprzedzają drogi runtime; nie zastępują go. Użyć tych samych komend/scenariuszy i porównać energię, penetrację oraz p95/p99 kosztu całej domeny. Liczbowe SLA dopiero według Risks R-01/R-02.
