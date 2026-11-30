# ASTRA — checkpoint audytu

Status: CZĘŚCIOWY RAPORT, 2026-11-30. Nie ustanawia jeszcze nadrzędnych decyzji; finalne ASTRA.md i moduły są w przygotowaniu. Zapis zabezpiecza pracę analityczną. Audyt samodzielny, bez podwykonawców, kompilacji i uruchamiania UE.

## Zakres potwierdzony

Rzeczywisty odczyt GitHub main: `8bcec8956e80c1742c31153611d8794c55e1e4ac`. Przeczytano plany nadrzędne, plany i postęp GP-000/010/020, AGENTS, CONDUCTORS, Bugs&Solutions oraz istotne raporty D, AUTO, FIX-001/002. Analiza kodu gałęzi GP-020-D: `0badcfab8282918dc90cfd6f0447ea83cafc8b7f`; nie jest to main. Wyniki historycznych testów są raportowane, nie zostały ponownie wykonane przez audytora.

## Ustalenia o największych konsekwencjach

1. Porównanie K/S z GP-020-A nie porównuje dwóch pełnych solverów dynamiki: S używa geometrii Box2D. Szybszy K nie dowodzi przydatności do wzajemnych oddziaływań postaci i ciężkich obiektów.
2. GP-020-D zawiera rzeczywisty wspólny świat Box2D, napęd ograniczony siłą, reakcję na podporę i replay. Nie należy odrzucać tych działających elementów. Obecna integracja nie jest jednak docelowym rozwiązaniem sieciowym: klient rekonstruuje zimny świat z pozycji/prędkości, a serwer zamyka klatkę przez wywołania poszczególnych Pawnów.
3. W Runtime32.inl PredictCold32 odbudowuje świat przy predykcji; MakeSeed odmawia native fixture. Native pendulum wymaga więc więcej niż samych hooków. Snapshot pozy/prędkości nie odtwarza kompletnego stanu solvera. Replay w jednym procesie nie dowodzi poprawnego rollbacku między maszynami.
4. FAIL współczesnego porównania host/client nie jest automatycznie błędem fizyki: późniejszy raport D2 pokazuje znacznie mniejsze odchylenie przy dopasowaniu klatek. Trzeba rozdzielić błąd stanu tej samej klatki od opóźnienia prezentacji. Historyczne FAIL pozostają FAIL.
5. Cztery pełne kroki świata dt/4 nie są równoważne jednemu krokowi dt z czterema podkrokami solvera. Naprawa kontaktów jest wartościowym wynikiem, ale wymaga osobnego budżetu kosztu i nie jest uniwersalną gwarancją.
6. Największym przyszłym ryzykiem jest brak wspólnego kontraktu rewizji terenu, kolizji, traversal, fizyki, sieci i zapisu. GP-030–050 powinny dostarczyć jeden mały wycinek z atomowym zatwierdzaniem mutacji; nie trzy niezależne źródła prawdy.
7. Nieograniczona logiczna głębokość wymaga całkowitoliczbowych współrzędnych chunków i lokalnych domen fizycznych, nie jednego ogromnego świata float. Regeneracja wymaga transakcji epoki i ochrony zależności przez granice regionów.
8. FIX-001 jest pozytywnym przykładem naprawy kontraktu własności AST zamiast strojenia prędkości. GP-020-D uczciwie raportuje FAIL/BLOCKED; brak pamięci i brak zatwierdzonych zmian shared nie dowodzą braku kompetencji.
9. AUTO ma istniejący runner i artefakty; nie należy rozpoczynać trzeciego systemu testowego. Test działania gry w tle pozostaje NOT_RUN. Zgoda na pojedynczy pilot z chwilowym focusem nie stanowi ogólnej zgody na przejmowanie pulpitu.

## Projektowane zalecenie

Docelowo jeden właściciel każdego stopnia swobody: Box2D dla oddziałujących brył 2D, AST Mover/StateManager jako zachowany kontrakt intencji i mechanik, prezentacja jako odbiorca. Wspólny zegar i koordynator domeny, ograniczona predykcja domkniętego zbioru oddziaływań, wersjonowana geometria terenu, stabilne identyfikatory, potwierdzane zdarzenia idempotentne. Bez przepisywania AST i bez zastępowania fizyki 2D blokadą osi Chaos.

## Praca pozostała

Dokończyć specyfikacje fundamentu, materii, generacji/streamingu, mapę GP-000–160, ocenę dowodów/agentów i rejestr ryzyk. Oddzielić wiążące decyzje od propozycji i hipotez. Przygotować zwięzłe ASTRA.md i minimalne dodatki AGENTS/CONDUCTORS. Opublikować atomowo na aktualnym main tylko po sprawdzeniu równoległych zmian. Ten checkpoint nie oznacza zakończenia audytu ani odbioru GP-020.
