# GP-026-INT — postęp dla dyrygenta GP-026, 2026-12-05

Stan: IN_PROGRESS, INT pozostaje właścicielem UE/BUILD. Nie wymaga GO. GP-020 OPEN; nie wdrożono produkcyjnie.

## Wspólny kandydat
- INT07 wspólna warstwa 122 wejść, odtwarzalna z CP80 + 15 zmienionych źródeł + przypięty asset: cd15f959193e18cd6477a6a6e07a8d68f43e8e36 / ce3fa29fc8bd8bded91c6759ea73ef5e166d6821. UBT exit0, DLL cba4e2d10b5cd4136831dcf271a38152c2565a8a779012f8ef6164c1a4d90c4d, game 8134ba3a2ae7be9dc49c9cd2f5a8a724cdfb376881171362c42b2e5ace1f3e03. Rollback kolejnych delt zachowany lokalnie. Main bez zmian.
- D13 / RIG CP80 / P3 startup / D12 writer CP18+19+22 / pacing NP131 skomponowane i skompilowane. Kompilacja D12 poprawiona, runtime Save nadal otwarty.
- Zwykłe D32: INT04 rzeczywiste kucanie/wstawanie obu ról 4/4, następnie ruch i resync; f3347a52047ca40869c62fbbd4b968308723ca5b. INT07 zmienił wyłącznie transport początkowego attached TX1 od tej wersji.
- NP131: INT04 wysłał 2/22 fragmenty, INT05 6784/10906, INT06 10592/10906, timeout; INT07 realny TX1 10906/10906, 90 fragmentów, zgodny digest, Cutover, ACK, NP5 zgodny host save/client load epoch1/frame64, prezentacja group7, klient ruch 30.32cm / host obserwacja 29.86cm, host 25.50 / klient 25.50, oba exit0 bez ensure. 7f4e70ad74856d0d94ee8d6102d432312aa8ac0c PASS_SCOPED. Nie jest dowodem skali/pełnego kosztu sieci ani braku regresji w każdych warunkach.
- RIG INT07 realny MP run 20261205-INT07-RIG-47d015f9: host 23 ciała/22 jointy, odbiór 23 kości na kliencie, wejście klienta, impuls hosta, recovery SP72 committed=1 frame498, client RX_RELEASE frame500. Ruch po recovery host193.27cm, klient44.07cm. Kucanie/wstawanie hosta PASS. Kucanie klienta FAIL: app1254/native4999, half86→60, expected Z59.993 actual/start Z112.000, host exit43. To rzeczywista regresja, naprawiana przez INT, slot zwolniony. Raport nie jest odbiorem RIG.

## Dalej
1. Naprawić źródło rozbieżności native stance po recovery, zachować solver authority, tożsamość i jedną wspólną fizykę. Powtórzyć RIG i kucanie klienta.
2. H03/Pendulum, reset/logout, minimalna mutacja terenu i replay/resync, rzeczywisty D12 host Save/client deny, SP i koszt/stabilność w zatwierdzonym zakresie. Wykorzystać istniejące dowody, testować realne delty; nie rozszerzać etapu.
3. Late join fail-closed pozostaje OPEN: brak trusted pre-Login producer (H4 CP37); brak zgody na przeniesienie kryterium. Nie blokuje wspólnego buildu, końcowe ograniczenie wyłącznie do decyzji Pawła. Oddzielny user report E knockout/recovery AST (obserwacja poprawnej synchronizacji, przyczyna nieustalona); nie utożsamiać z zaliczonym RIG pilotem.

INT kontynuuje naprawę; nie przekazuje stanowiska ani nie prosi o decyzję dyrygenta.

## Aktualizacja INT08/09 — 15:31 CET

INT08 źródła 86d133b5522ed692596b73ee5f0c716e48ea148a / 864a1ee127efbfb592393a3197b92cacbd3f028a; UBT exit0, DLL 85467eaa02438bba726e3020fd337d693eb801e5cac3384a26e6b254786b6116. Engine StanceModifier.cpp kolejność SetCapsuleSize → FTeleportEffect → TeleportTo, które może dostosować pozycję do kolizji Chaos. INT08 zachował exact native output active FStanceModifier Crouch, grounded support, exact owner/clock, bounded vertical correction, canonical D32 pose and journaled shrink. Nie zmieniano silnika ani nie luzowano autorytetu.

Rzeczywista próba 20261205-INT08-RIG-bdde9e43: wejście, ruch klienta, akcja hosta, recovery app496, release app497, ruch hosta 189.24cm, klienta 42.21cm, kucanie/wstawanie hosta PASS. W klienckim kucaniu native correction Z=52.006905, support1, app1275/native5914, host COMMIT player257 Z59.993095 (poprawna pozycja). Następny native5915 w tej samej engine frame123 nie przeszedł StepDomain, domain_clock_or_ownership exit43. FAIL_RUNTIME, slotReleased. Źródło ustalonej pierwszej rozbieżności poprawione, następna granica nadal FAIL. Hipoteza konkretna: cached Mover sync może być poprzednią prezentacją, gdy dwa fixed ticks są w jednej engine frame; nie traktować jej jako potwierdzonej bez następnego runtime.

INT09 przygotowany patch 49d65aec649391cd492433bc2af9f56f2449577d, manifest b2c41b65c1ae5233da5555883e4d07c613d7828c: w następnym common tick odczyt prawdziwego NP pending sync przez istniejący Liaison, sprawdzenie poprzedniego authoritative seed epoch/id/frame/revision/origin, native frame, committed pose, controller and actual capsule; szczegółowy STANCE_BOUNDARY_DENY z pending/cached. Build PID31912, 122 pins 10 rollback; run-int09-rig.py przygotowany. Nie uruchamiać konkurencyjnie UE/build. H03 route przeniesiony bez zmiany algorytmu (sha c0bb9aca361472c8ff8811f5d7f32a14a3372fd45b074246a3a78b9c8a7a7928), run-int09-h03.py przygotowany na następny wolny slot po RIG. H03 + logout rzeczywiste, nie zaakceptowane jeszcze na INT09. GP-020 OPEN, żadnego release INT.
