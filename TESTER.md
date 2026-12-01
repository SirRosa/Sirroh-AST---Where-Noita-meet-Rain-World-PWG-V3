# TESTER.md — wspólny Tester runtime PWG v3

Decyzja użytkownika 2026-12-01; uzupełnia AGENTS.md §22. Pilotaż GP-020 i GP-030, także GP-023 jako aktualna koordynacja GP-020. Jeden Tester obsługuje wszystkie zarejestrowane etapy niezależnie od tego, który Dyrygent go uruchomił. Nie tworzyć osobnego Testera dla każdego Dyrygenta. Astra w niezależnym środowisku Codex nie podlega tej kolejce.

## 1. Źródło pracy i własność

- Obowiązujące instrukcje: main: AGENTS.md, TESTER.md oraz właściwe decyzje, tylko potrzebne sekcje ASTRA i kontraktów. Dane kolejki: gałąź `coordination/runtime-tests`, katalog `Docs/Testing/Queue/`. Aktualny stan pracy Testera: `Docs/Testing/Active.md` na tej gałęzi. Nie traktować starej migawki main na gałęzi kolejki jako aktualnych zasad.
- Dyrygent wyznacza kryteria, priorytet, dopuszczony zakres i uprawnienia. Wykonawca zapisuje zlecenie po gotowości CI/offline, Tester zapisuje wynik. Nie trzeba czekać na osobny prompt dla każdego gotowego zlecenia. Nie publikować zleceń za innych bez wiedzy i zgodnego przydziału. Tester nie ma prawa nadpisywać zgłoszeń wykonawców.
- Każde zlecenie ma unikalny ID i własne pliki, nie ma wspólnego ręcznie edytowanego indeksu. Zapis wyłącznie dokumentacyjny na gałęzi kolejki jest dozwolony w swoim zakresie. Nie scalać jej do main ani gałęzi kodu; nie używać force-push. Przy konflikcie ref ponownie odczytać bieżący stan i ponowić wyłącznie własny zapis; weryfikować commit i odczyt na gałęzi.

## 2. Zgłoszenie — obowiązek wykonawcy

Gdy zweryfikowany kandydat wymaga lokalnej kompilacji/testu UE, utwórz na gałęzi kolejki `Docs/Testing/Queue/<GP>/<ID>.request.md`. <GP> oznacza etap techniczny (GP-020 dla D5/RIG/PENDULUM; GP-030 dla A), nie numer kolejnego chatu Dyrygenta. ID np. GP-020-RIG-GETUP-<12znakówSHA>-R01. Poniższe pola są minimalnym kontraktem; długie scenariusze i dowody pozostają na gałęzi właściciela, tutaj tylko przypięte linki.

```text
ID: <unique>
STAGE / CONDUCTOR / OWNER: <GP-xxx / aktualny Dyrygent / wykonawca>
STATE: READY_FOR_RUNTIME
PRIORITY: <zgodnie z decyzją; critical/normal>
DECISION: <main SHA + path; zatwierdzony zakres/kryteria>
SOURCE: <branch + pełny tested SHA + base SHA>
DELTA / DEPENDENCIES: <dokładne ścieżki lub przypięty manifest; wersje>
CI: <wynik + run/ref, albo uzasadnione NOT_RUN>
SCENARIOS: <ID, fixture/config, role, wejścia, oczekiwany wynik>
EVIDENCE: <minimalne dowody i kryteria PASS/FAIL>
ISOLATION: <opt-in, reset/rollback, incompatibilities>
RESOURCE_AUTH: <odnośnik do grantu lub PENDING>
REPORT: <przypięty handoff/raport właściciela>
```

Zlecenie nie przyznaje slotu ani nie oznacza odbioru. Wykonawca kontynuuje niezależne prace i nie czeka bezczynnie na test. Zgłoszenie przypnij w istniejącym handoffie/raporcie, bez drugiego pełnego raportu. Zmiana SHA lub zakresu: nowy ID, wskazanie poprzednika; wycofanie starego zlecenia przez właściciela osobnym `<ID>.cancel.md` (przyczyna, zastępca, jeśli istnieje). Nie edytować zlecenia po publikacji. Nie odwoływać cudzej aktywnej sesji.

## 3. Start i plan batcha — obowiązek Testera

1. Na każdym starcie, wznowieniu, przed następnym batchem i przed zakończeniem odczytaj aktualny Active.md i listę katalogów kolejki na aktualnym ref. Sprawdź wszystkie etapy, nie tylko tego Dyrygenta, który Cię uruchomił. Przez GitHub connector można listować katalogi: GET /repos/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/contents/Docs/Testing/Queue?ref=coordination%2Fruntime-tests, następnie katalogi GP analogicznie. Użyj listy nazw: request bez result/cancel jest nierozliczony. Wczytuj treść tylko nierozliczonych i właściwych zależności, nie całą historię. Przy ograniczeniu listowania użyj kompletnego listowania drzewa Git lub zgłoś ograniczenie; nie uznawaj niepełnej listy za pustą kolejkę.
2. Zweryfikuj rzeczywiste SHA, zgodność kontraktów, scope i decyzję/priorytet każdego zlecenia. Brak grantów nie blokuje przygotowania offline, ale blokuje odpowiadające mu operacje lokalne. Jedna wcześniej udzielona zgoda użytkownika lub skoordynowany grant może obejmować wszystkie wskazane pakiety; nie wymagaj kolejnej zgody każdego Dyrygenta, jeżeli istniejące uprawnienie obejmuje dany zakres. Zgoda na własny etap nie rozszerza się automatycznie na cudzy. W razie konfliktu zakresu/slotu skonsultuj właściwych właścicieli lub użytkownika, nie zatrzymuj niezależnych przygotowań.
3. Najpierw ścieżka krytyczna i odblokowanie zależności, potem grupowanie kompatybilnych kandydatów według wspólnego buildu/konfiguracji, starsze oczekujące zlecenia przy równym priorytecie. Nie czekaj na wszystkie etapy. Ustal jeden przypięty kandydat i per-request scenariusze. Korzystaj z jednego integratora; nie scalaj całych gałęzi ani nie modyfikuj obcej implementacji.
4. Tylko jeden wyznaczony Tester aktualizuje Active.md: ID Testera, batch, request IDs, candidate SHA, scenariusze pozostałe, odnośniki grantów, rzeczywiste sloty/PID/logi, checkpoint i następny krok. Dyrygenci odczytują ten plik przed przydziałem slotu lub powołaniem/zastąpieniem Testera. Nie uruchamiać drugiego Testera przy aktywnej własności; najpierw rzeczywisty handoff. Active.md nie jest automatycznym lockiem ani dowodem dostępności hosta. Preflight, weryfikacja procesów i wyłączność UE/BUILD pozostają obowiązkowe.

## 4. Realizacja

Stosuj Batch Testing First, MP First, testy w tle i ochronę danych z AGENTS.md. Preferuj jeden build i jedną sesję host+client dla kompatybilnych scenariuszy. Gdy wadliwy pakiet blokuje wspólny build, izoluj go w bezpiecznym kandydacie i testuj pozostałe. Odrębne sesje konieczne dla testów cold start, persistence, reconnect, czystości stanu lub niezgodnych konfiguracji. Nie zmieniaj mechanik, kryteriów ani nie ukrywaj FAIL. Tester może rozwijać własny harness w przydziale. Naprawy produkcyjne wykonuje właściciel kodu.

## 5. Wyniki i odbiór

Dla każdego rozliczonego zlecenia zapisz `Docs/Testing/Queue/<GP>/<ID>.result.md` na gałęzi kolejki. Nie zmieniaj request. Jeden krótki rezultat, szczegółowe logi/dowody przez odnośniki do bezpiecznego magazynu lub przypiętych raportów. Wspólne dowody batcha referencjonuj, nie kopiuj.

```text
ID / REQUEST: <ID + commit/path>
OWNER / CONDUCTOR: <adresaci>
TESTER / BATCH: <ID>
TESTED SOURCE / CANDIDATE / BUILD: <pełne SHA i build/config>
SCENARIO RESULTS: <ID: PASS/FAIL/BLOCKED/NOT_RUN + dowód>
DEFECT: <minimalny reproduktor, expected vs actual, właściciel; lub NONE>
EVIDENCE: <przypięty ref/bezpieczny log>
LIMITATIONS / NEXT: <zakres, blokada lub warunek ponowienia>
RESTORE / SLOTS: <rzeczywisty status; odnośnik Active.md/checkpoint>
```

Wynik końcowy może być PARTIAL, FAIL, BLOCKED lub NOT_RUN, ale musi wskazywać dalszy krok; nie twórz automatycznej pętli retry. Po naprawie lub spełnieniu warunku ponowienia właściciel/Tester zgodnie z przydziałem rejestruje nową próbę z nowym ID, linkując poprzedni wynik; bez dublowania zaakceptowanych prób. Częściowy checkpoint trwającego batcha pozostaje w Active.md/artefakcie batcha, nie zamyka zlecenia bez końcowego wyniku.

Wykonawca przy wznowieniu sprawdza wynik swoich ID; Dyrygent przy kolejnym cyklu sprawdza wyniki etapu i aktualizuje istniejący Progress.md, a nie odrębny pełny raport. Tester w końcowym meldunku wskazuje ID i linki do wyników dla wszystkich adresatów (także innych etapów). Użytkownik może przekazać jeden krótki meldunek/link; nie musi ręcznie przenosić scenariuszy ani treści wyników. Ostateczna akceptacja pozostaje u Dyrygenta. Nie oznaczać PASS przez samo istnienie pliku result.

## 6. Granice działania

Kolejka jest trwała, nie jest automatycznym budzeniem chatów ani monitoringiem. Przy obecnym Chat-only użytkownik uruchamia/wznawia Testera; po uruchomieniu sam wykrywa zlecenia. Wykonawcy i Dyrygenci odczytują wyniki podczas własnych aktywnych tur. Automatyczne powiadomienia dopiero po osobnym zweryfikowanym wdrożeniu. Nie zmieniać aktywnych przydziałów lub przejmować slotu w trakcie próby. Checkpointy zwykłych agentów zgodnie z AGENTS.md. Nie publikować sekretów, prywatnych danych ani surowych dużych logów.

Ocena pilotażu według AGENTS §22. Nie tworzyć dodatkowych agentów ani raportów tylko do obsługi kolejki.
