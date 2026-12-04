# GP-020 — ciągłość kompilacji i kontrolowana wymiana po 0412

Paweł chce odświeżyć kontekst ról GP-020, ale nie kosztem pierwszej kompilacji zawierającej poprawki. Pilotaż od 04.12 05:30 Europe/Warsaw. [Zasady](../../../../AGENTS.md), [incydent](../../../Incidents/2026-12-04-PWG-0412.md), [kryteria etapu](GP020-Pilot-Acceptance-0412.md). Nie wprawiać w ruch starego i nowego właściciela jednocześnie.

## Najpierw dopiąć właściwy zakres kompilacji

- `D:\PWG` to już zbudowana robocza baza, bez automatycznego scalenia nowych gałęzi. Test obrazu/sterowania na bazie jest oddzielnym zleceniem i nie dowodzi nowych poprawek. Nie kompiluj nieokreślonej mieszanki gałęzi, nie modyfikuj oryginału ani backupu.
- **Pierwszy zweryfikowany kandydat zawierający poprawkę GP-020:** 01368b62dfa4fbdba8dadbfa48b69093ead2efd0, dokładny pakiet GP020Measurement z poprawką RIG M0FIXTURE; manifest z 878b9d0bacb90c6b006eda0a55d404af77dc4776. To kandydat do Win64 Editor BuildPlugin, nie kompletna integracja gry. P3/R3 potwierdzają zakres i piny, Clementine rozstrzyga wybór następnego zlecenia, Tester 03 kwalifikuje próbę na krótkiej ścieżce z jawnym zakresem zapisów. Jeśli ścisły kontrakt R03 wciąż nie jest wykonalny, nie pozoruj retry: zaproponuj osobną zwykłą próbę kompilacji tego kandydata z nazwanymi standardowymi zapisami i odrębnymi kryteriami. Nie zamawiaj kolejnego walidatora tego samego pytania.
- **Kandydat D10 CP127** 7fe344c78260799cc992f16fe82015997efe3aa5 to poprawiony samodzielny odbiorca R02, przyjęty statycznie przez GP-030 (2588f2cae2b8a83ff61b5b906d351fc9f6ae420e). Nie włączać go do buildu gry bez osobnej zaakceptowanej integracji. Kolejny krok tego toru to kompilacja/link samodzielnego odbiorcy z dokładnie przypiętymi wygenerowanymi zależnościami R07, nie UBT/UBA i nie alternatywna wersja R03. GP-030 poza pilotażem.

## Kolejność przejęć (bez zmiany właściciela tym dokumentem)

| Rola | Stan i decyzja |
|---|---|
| D10 | Pozostaje: wspólny punkt integracji GP-020/GP-030 (CP123 ac191e7facf3d3a5a2d3bbcc4bce1ae82c7dac6a i CP127 3ad4731be31c4d8de6bb2afd395a15d2acb78a02). Nie dublować. |
| Tester 03 | Pozostaje: jeden właściciel lokalnego slotu i niezależnej kwalifikacji. |
| P3 i R3 | Pozostają do pierwszej zweryfikowanej kompilacji kandydata lub do przekazania kompletnego pakietu, jeśli inny właściciel potwierdzi gotowość. Głowy: b2f55137fa8ccffaa4f686c9db0cf4287d36e8a9 i 7578fc4df706b451db933e59f2c7770fa8d41524. Żadnego automatycznego zatrzymania tury. |
| H3 | Pierwsza bezpieczna sukcesja. Dotychczasowy zakres CP06 skończony, gałąź `work/gp-020-pendulum-hybrid` wskazuje 21e48da40c025ff93bca64d80905560043c970db. Potrzebne RELEASED, brak nieprzekazanych zmian/procesu i potwierdzony wolny slot. |
| GP-025 | W czasie pilotażu wyłącznie doradca i źródło historii; nie tworzyć następcy-Dyrygenta ani nie likwidować historii. |

### Gotowy zakres dla H4, dopiero po zwolnieniu H3

Przejmij wyłącznie `work/gp-020-pendulum-hybrid`, potwierdź dokładny HEAD 21e48da40c025ff93bca64d80905560043c970db, przeczytaj AGENTS §§28–29, incydent i kartę odbioru. Nie resetuj gałęzi. Ostatni odbiór: D10 CP121 (źródło 898bb098131e58b90b857fd91b5a7639a7a7d110, CI 47170778045), H3 CP06 niezależnie odrzucił akcje spoza modułu, kolizje ID i zamienione dowody; kontrola dodatnia zaliczona. B0 nadal BLOCKED; stare certyfikaty v1 nie przechodzą automatycznej migracji. To dowód offline, bez zaliczenia H03, R03/H04 ani natywnego Pendulum. Najbliższy krok własnego toru: gdy pojawi się rzeczywisty wynik/pakiet od Testera, sprawdź tylko nową lukę wpływającą na akceptację hybrydowego Pendulum, nie powtarzaj CP121 i nie uruchamiaj sam UE. Jeżeli nie ma nowego materiału, podaj najbliższy warunek wznowienia, bez tworzenia testów dla samego ruchu. Bez zapisu na cudzych gałęziach i zajmowania slotu. Checkpoint do 15 minut.
