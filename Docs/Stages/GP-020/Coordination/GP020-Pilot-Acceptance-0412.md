# GP-020 — karta odbioru pilotażu 04–05.12.2026

Okno: 04.12 05:30 – 05.12 05:30 Europe/Warsaw. Obowiązuje [AGENTS.md §§28–29](../../../../AGENTS.md), decyzja 258f7c2b2b81af6049a3bc3e635c4710487705a2. Źródło kryteriów: [plan etapu](../../../../GP-020-DetailedPlan.md#minimal-acceptance-evidence-and-critical-path). Ta karta porządkuje kolejność weryfikacji; nie zmienia architektury, kryteriów, zakresów zespołów ani decyzji o dopuszczeniu. Etap **OTWARTY / CZĘŚCIOWY**.

| Kryterium | Stan i najbliższy dowód | Właściciel koordynacji/dowodu |
|---|---|---|
| Baza techniczna (przed odbiorem etapu) | Lokalny build i start bez renderowania potwierdzone. Pierwsza próba: faktyczny obraz i odpowiedź na wejście na tej samej kopii; zlecenie 7b51abd3447257e30ba2133678e0503ddd4456e0, nie przed 05:30. | Tester 03 |
| Domena i cykl życia | Potrzebny powiązany wynik dla dwóch rzeczywistych pawnów i aktywnego cyklu, w tym reset/rozłączenie/late join. Nie przenosić PASS ograniczonej próby na cały cykl. | D10, Tester 03 |
| Fizyka i ruch | [B044](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/7921915a8e8795e9a57427c19d1120116fd6ddc2) zatrzymał się na parkowaniu hosta; klient nie wykonał skoku. Następna rzeczywista próba dopiero na zmienionej, przypiętej trasie lub po wykazaniu bezpiecznej korekty. | D10, Tester 03 |
| Sieć | Dopiąć rzeczywistą korektę/replay, resync i ciągłość hosta zgodnie z kryteriami planu. Wyniki offline i walidatory nie pokrywają braków MP. | D10, Tester 03 |
| Natywny Pendulum i RIG | [Pierwszy R03](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/882b25da1639f4ffad1b7237db56f244d8f25798) zamknięty jako nieudana próba (UBT exit 6 przed C++). Nie ponawiać historycznego zlecenia. Oddzielnie: minimalny ponowny build na krótkiej ścieżce po rozstrzygnięciu dopuszczalnych zapisów, następnie rzeczywisty Pendulum obu ról i fizyczne wstawanie RIG. | Clementine: zakres następnego zlecenia; P3/H3/R3: własne pakiety; Tester 03: slot |
| Interfejs terenu | Dokończyć wąski odbiór wymiany rewizji, utraty podpory i replay; nie uznawać statycznego CP127 za natywny wynik i nie dublować GP-030. | D10; GP-030 tylko na styku zgodnie z własnym mandatem |
| Wydajność i ochrona | Pomiar p95/p99, sieci/kosztu historii i ochrony/zwolnienia slotu na faktycznej przypiętej próbie. Badać zakres dotknięty zmianą, nie odtwarzać wszystkich starych przebiegów. | Tester 03 |

Wielkość plików, liczba raportów i długość pracy nie stanowią dowodu dostawy. W podsumowaniu wskazać: co zaliczono i jak, co nie przeszło, najkrótszy następny test lub konkretny STOP z właścicielem. Porażka zamyka wykonanie danej próby, nie kryterium etapu. Nie powtarzać zamkniętych prób bez istotnej zmiany.
