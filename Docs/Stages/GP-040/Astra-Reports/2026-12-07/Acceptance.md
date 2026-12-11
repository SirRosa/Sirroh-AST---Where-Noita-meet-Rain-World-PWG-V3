# Odbiór i bilety testowe dla GPT

> **Aktualizacja GP-050, 2026-12-11:** obowiązuje [aktualny plan](GP-050-DetailedPlan.md), w szczególności D50-AUTH-DEV w §7 oraz karty §9–11. Użytkownik zatwierdził kontrolowane sesje Developer z lokalnymi grantami serwera. Produkcyjne auth NOT_IMPLEMENTED poza odbiorem 050; nie oczekiwać decyzji providera ani Steam/EOS. Wymagania rzeczywistego join/reconnect, jednej reservation i barrier pozostają. Historyczne instrukcje sprzeczne z tym zakresem są zastąpione.


Nie uruchamiać całej macierzy po każdym helperze. Najpierw test zmienionego kontraktu, kompilacja zmienionej integracji, następnie właściwy scenariusz runtime. Stare zaakceptowane dowody GP-030 pozostają bazą. Ręczne sterowanie gameplayem w UE wykonuje użytkownik; automatyzacja UI/klawiatury/myszy jest zabroniona przez AGENTS. Native harness/commandlet jest dozwolony, ale nie zastępuje testu oryginalnego inputu i obrazu animacji.

Wynik każdego biletu: exact source manifest/build, konfiguracja (side/cell/ActiveSet/transport/action profile), wejścia, oczekiwany i faktyczny wynik, log/receipt, PASS/FAIL/NOT_RUN. Nie utożsamiać exit0 headless z sukcesem assertion; sprawdzić wynik automatyzacji. Nie wymagać nowego długiego benchmarku dla zmiany tekstu/adaptera.

## GP-040

| ID / właściciel | Minimalny scenariusz | Warunek odbioru |
|---|---|---|
| V40-1 integrator | oryginalny input air grab/hang/release host, potem autonomous client | chooser AST wybiera rzeczywisty montage; jeden start, jeden motor, anim/IK i fizyczne release |
| V40-2 solver | grip static i body o dwóch różnych masach; obrót podpory; przeszkoda | skończona siła, równy przeciwny impuls/moment, brak teleportu, poprawne jednostki i carry raz |
| V40-3 NP | correction przez start, phase, loop/section, release | przywrócony ActionState i clip, brak ponownego selector/RPC/notify gameplay, brak starego owned source |
| V40-4 geometry | negative seam, hole, cienki most, diagonalny styk, brak halo, query budget | brak fałszywych chwytów; Unknown/Incomplete nie zamienia się w NoTarget/air |
| V40-5 destruction | zniszczenie pod dłonią; daleki koniec tego samego run; narożnik; landing podczas vault | pierwszy abort przed fizyką, drugi zachowanie tylko z proof, pozostałe ponowna walidacja; replay używa właściwej rewizji |
| V40-6 presentation | korekta do wcześniejszego ticku, reinit AnimInstance, obcy slot/warp, zamiana action generation | cudze cele/montaże zachowane; własne cleanup/IK bez wycieku i niezależnego czasu |
| V40-7 mechanics | shimmy/corner, vault/mantle, hop/drop/backhop, air grab, vertical run, narrow/beam faktycznie dostępne w AST; oba kierunki | osobny wiersz wyniku każdej akcji; brak = udokumentowany brak w produkcie, nie milczący PASS |
| V40-8 graph/perf | dwa profile zdolności, kierunkowy spadek, zniszczenie przejścia, gęstszy teren w tym samym obszarze | graf nie obiecuje powrotu bez akcji; dirty lokalne; Actors/components nie rosną z liczbą edges; liczby query/retention/p95 zapisane |
| V40-9 legacy / native moving support (DEC-040-053) | dotknięte oryginalne kontrakty AST/POI używane przez PWG v3; osobna zwykła natywna ruchoma platforma PWG v3 od zera, bez celowego uderzania gracza i wymuszonego ragdolla; rzeczywiste wejście, jazda, ruch względem podpory i zamierzone zejście | zachowany oryginalny wybór/warp i poprawna prędkość podpory, carry raz; rzeczywisty input/animacja i dowody zgodnie z C21. Porównanie v1/v2 pomocnicze. CP774–778 dotyczą pułapki RagdollLevel, nie jazdy C20 ani defektu ragdolla. |

Do V40-1 potrzebne co najmniej: ActionId/request, montage ID/revision/time, domain tick/native frame, geometry Tx/hash, target/role, drive mode/budget, actual pose/velocity, presentation serial. Brak tych danych uniemożliwia odróżnienie udanej animacji od drugiego writer transformu.

## GP-050

| ID / właściciel | Minimalny scenariusz | Warunek odbioru |
|---|---|---|
| V50-1 tool | host i client niszczą ścianę i przechodzą przez ten sam otwór | rzeczywisty input, autorytatywne usunięcie, obraz/kolizja/traversal zgodne |
| V50-2 authority | zły epoch/owner/profile, poza zasięgiem, przez przeszkodę, spam, NaN/overflow/duży payload | refusal przed kosztowną alokacją/prepare; klient nie zwiększa narzędzia/siły |
| V50-3 concurrency | dwa przecinające się requesty, duplikat, ten sam ID inny payload, retry po utracie ACK i po evict cache | deterministyczny porządek; jedna mutacja/koszt; Expired nie wykonuje ponownie |
| V50-4 topology | seam, halo-only neighbor dependency, checkerboard/run cap, cienka podpora | jeden commit, brak połowy geometrii; atomic refusal przy limicie; żadnego sztucznego collidera per cell |
| V50-5 transport | delta gap, reorder/duplicate, stary serial/epoch/subscription, compressed bomb, progres i brak progresu | bounded assembly, poprawny snapshot resync, duplicates nie trzymają bufora w nieskończoność |
| V50-6 join | świat mutuje podczas snapshotu, join w wolne miejsce nowego principal, reconnect starego, zerwanie w każdym stanie | trusted pre-login reservation raz, host nie resetowany, field+roster+bodies+actions+NP w jednej aktywacji; brak input przed nią |
| V50-7 auth | replay/expiry/revoke, wrong connection incarnation, forged delivery/READY, stary callback po nowym login | odmowa przed aktywnym spawn/input, bez usunięcia cudzej/nowszej rezerwacji |
| V50-8 catch-up | tail przekracza budget, klient nie nadąża, brak native history anchor | nowszy bounded checkpoint albo odmowa join; brak wycieku leases i globalnego stall hosta |
| V50-9 crash | awaria przed/po durable, po publish/przed ACK, urwany ogon, uszkodzony środek, crash podczas compaction | outcomes K50-A, identyczny canonical head/sink/dedup; brak utraty potwierdzonego Tx |
| V50-10 restart | teren po wielu Tx, restart w nowym procesie/session, nowy NP native frame, następna mutacja | zapisane Tx/revisions/material pozostają; nowe mapowanie czasu i bezpieczny spawn; zwykła nowa delta nadal działa |
| V50-11 interoperability | starszy codec, zły generator/config/material hash, checkpoint nowego kind przez starego klienta | wersjonowana odmowa; zero interpretacji nowych bytes jako starego formatu |
| V50-12 040 seam | hang na niszczonym terenie, nowy chwyt, continuation daleko od zmiany, rollback przez commit | brak wisiącej kapsuły/IK i utraty niezmienionego chwytu bez powodu; jeden release |

W V50-6 minimum to obecna obsługiwana pojemność rosteru; dołączenie nowego principal do wolnego slotu jest różne od reconnect. Nie zwiększać rosteru do 8 tylko dla tego biletu. Obie dopuszczone rozdzielczości trzeba objąć testem transport/geometry, dopóki użytkownik nie wybierze profilu produktu; nie ekstrapolować 128/10 na 256/5.

Koszt mierzyć w jednym reprezentatywnym scenariuszu: input→commit tick, prepare/IO/GT publish, changed cells/runs, bytes delta vs full snapshot, queued/retained bytes i resync count. Budżety przyjąć na podstawie aktualnego profilu, nie nieuzasadnionych uniwersalnych ms. Przed odbiorem 050 wymagany jest realny test przejścia przez otwór oraz prawdziwy join, nie same portable PASS.

## Bieżące wykonane sprawdzenia tego pakietu

- Projekt `D:/PWG`, target `AST_V1_18Editor Win64 Development`, Box2D3.2: UBT **Succeeded**, 21 actions, compile + link, 218.06s. Log `Evidence/project-build.log`. C4305 w istniejącym ShowcaseUE — ostrzeżenia, nie poprawiano ich w ramach planowania 040/050.
- Istniejący FieldAdapterTests GP-040 skompilowany z aktualnymi nagłówkami GP-030, MSVC C++20 /W4 /WX: **35 PASS**, `Evidence/field-adapter-current.log`.
- Nie uruchomiono UE gameplay, nie podłączono 040 do Pawn, nie wykonano testów late join ani crash. Nowe plany nie zmieniają tych statusów.
