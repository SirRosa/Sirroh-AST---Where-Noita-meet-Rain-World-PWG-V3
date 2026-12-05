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
