# Clementine: subagenci a wykonawcy ChatGPT

Stan obserwacji: 5 grudnia 2026 r. Dokument opisuje praktykę PWG v3, OPT i Command Center. Nie zmienia zasad [AGENTS.md](AGENTS.md), uprawnień, ról ani limitów.

**Wniosek:** subagenci są lepszym domyślnym wyborem do krótkich, rozłącznych prac sterowanych przez Clementine. Osobny czat ChatGPT w trybie Thinking/Wysoki jest lepszym domyślnym wyborem na długotrwałą rolę z własną historią, bezpośrednim nadzorem użytkownika i ustalonym warsztatem. To rekomendacja organizacyjna, nie ranking inteligencji modeli. Najmocniejsza konfiguracja dla PWG v3 to połączenie obu form.

## 1. Co to znaczy „wykonawcy Clementine”?

To pomocnicy pracujący wewnątrz zadania Clementine. Każdy może dostać osobny zakres, analizować go równolegle z innymi i zwrócić konkretny wynik. Clementine może dopytać tego samego pomocnika lub wznowić go po zakończeniu bieżącej pracy. To nie są trzy dodatkowe zwykłe czaty w bocznym panelu ChatGPT. Użytkownik kieruje nimi przez Clementine, a wyniki, decyzje i odpowiedzialność spina Clementine.

Subagent nie jest stale działającym procesem. Po oddaniu zadania nie należy zakładać, że dalej pracuje albo sam wróci o określonej godzinie. Ciągłość wymaga następnego przydziału lub działania nadzoru. Osobny czat też nie pracuje bez końca po zakończeniu tury. Uruchomione zadanie, wykonany krok i zweryfikowany wynik to trzy różne stany.

## 2. Porównanie w tym workflow

| Obszar | Subagent Clementine | Osobny czat ChatGPT, Thinking/Wysoki |
| --- | --- | --- |
| Koordynacja | Clementine przydziela i odbiera wynik bez otwierania osobnych kart czatów. Łatwiej rozdzielić trzy analizy i złożyć wyniki. | Widoczne polecenia i odpowiedzi. Jeśli trzeba wznowić zwykły czat bez obsługiwanego kanału wysyłki, może to wymagać normalnego interfejsu. Sam odczyt historii nie dowodzi możliwości wysłania. |
| Widoczność | Brak osobnego wpisu na liście zwykłych czatów. Użytkownik widzi raport nadzoru i uzgodnione artefakty, nie pełną wewnętrzną wymianę. | Użytkownik może wejść, przeczytać, skorygować zadanie albo przejąć prowadzenie. Łatwiejszy audyt rozmowy i bezpośredni handoff. |
| Kontekst | Można dać świeże, celowane zadanie z niewielkim pakietem dowodów. Trzeba jawnie podać decyzje, obowiązujące ograniczenia i kryterium odbioru. | Własna historia ułatwia utrzymanie roli i wieloturowe iteracje. Długa rozmowa może jednak mieszać stare i nowe decyzje. Trwały checkpoint pomaga obu formom. |
| Narzędzia | Dostęp trzeba potwierdzić dla konkretnej operacji i środowiska. Możliwość odczytu nie oznacza zapisu, kontroli ekranu ani dostępu do wszystkich aplikacji. | Może korzystać z narzędzi sprawdzonych wcześniej dla danej roli, ale nadal zależy od aplikacji, konta, stanowiska, sesji i uprawnień. |
| Najlepsze zastosowanie | Analiza logów, porównanie dwóch wersji, niezależna krytyka projektu rozwiązania, audyt plików, weryfikacja manifestów, próbka kompresji. | Dyrygent, Tester, właściciel integracji, specjalista od regresji albo utrzymywana rola z gałęzią, kolejką i historią testów. |
| Główna słabość | Clementine może stać się wąskim gardłem, jeśli nie odbierze wyniku albo da za mało kontekstu. Brak widocznej historii utrudnia bezpośrednie przejęcie pracy. | Więcej pracy przy przekazywaniu zadań, kontroli gotowości i wymianie czatu. Duża liczba otwartych kart może niepotrzebnie obciążać komputer testowy. |

### Czy subagent dorównuje trybowi Wysoki?

Nie ma wyniku porównawczego, który pozwalałby powiedzieć, że każdy subagent jest szybszy, słabszy lub mocniejszy od trybu Wysoki. [Dokumentacja ChatGPT](https://help.openai.com/en/articles/6825453-chatgpt-release-notes) opisuje ustawienie czasu/poziomu rozumowania w ChatGPT; nie jest to dowód równoważności z wykonawcą w innym trybie pracy. Nie zakładam też równej długości kontekstu, takich samych narzędzi, kosztu ani sposobu naliczania limitów na koncie. To są odrębne pytania, których udane zadanie nie rozstrzyga.

- **Wąskie zadanie z dowodami:** dobrze przygotowany subagent może dać użyteczniejszy wynik niż długi czat Wysoki, bo bada jedną hipotezę i nie dziedziczy wszystkich założeń. To przewaga zakresu, nie dowód mocniejszego modelu.
- **Niejasny, wieloetapowy problem:** wybrałabym Wysoki jako głównego właściciela, zwłaszcza gdy potrzebne są kolejne poprawki, build i test na właściwej mapie. Subagent może niezależnie podważyć jedną hipotezę bez zatrzymywania właściciela.
- **Pomiar zamiast zgadywania:** dać obu ten sam pakiet wejściowy, czas, kryteria i dostęp lub rozliczyć różnice w dostępie. Oceniać pierwszy poprawny wniosek, fałszywe alarmy, czas do zweryfikowanego wyniku i liczbę potrzebnych interwencji. Nie liczyć długości odpowiedzi jako jakości.

## 3. ReMCP, NeoStack, GitHub i Command Center

**ReMCP** daje dostęp do konkretnych operacji na sparowanym komputerze; nie robi z pomocnika właściciela stanowiska. Przed przydziałem trzeba ustalić komputer, wymagane działanie, zakres i możliwość jego wykonania. Dobry test dostępu to mały, właściwy dla zadania odczyt, nie założenie, że skoro Clementine może coś zrobić, każdy pomocnik może to samo. Dwa zadania równoległe nie oznaczają dwóch niezależnych procesów Unreal ani bezpiecznego równoległego zapisu. W PWG v3 nadal obowiązuje jeden slot UE/BUILD, jeden właściciel zapisu na danym obszarze i brak ingerencji w aktywną próbę. Preferujemy odczyt albo pracę w tle; pulpit tylko dla konkretnego kroku za zgodą właściciela slotu. Odmowa narzędzia nie jest instrukcją, by powtórzyć operację inną drogą. Więcej: [AGENTS.md, §27–28, §34](AGENTS.md). Dostępność aplikacji i jej uprawnienia to osobne sprawy także według [dokumentacji OpenAI](https://help.openai.com/en/articles/20001495-managing-app-permissions-in-chatgpt).

**NeoStack** jest opcjonalny do celowanego odczytu Blueprintów i assetów UE, jeżeli daje krótszą drogę do dowodu. Nie zakładamy, że każdy subagent ma działające połączenie albo że odczyt assetu zastąpi sprawdzenie gry.

**GitHub** powinien przechowywać stan niezbędny do zmiany właściciela: identyfikator zadania, commit i zakres, wynik, dokładny następny krok. Nie potrzeba commita dla każdego wewnętrznego meldunku. Status z czatu o uruchomieniu to nie dowód na rzeczywisty wynik; kompilacja to nie wynik z gry.

**Command Center** to osobny projekt i osobny mechanizm. Wewnętrzny przydział Clementine nie dowodzi, że CC potrafi samodzielnie doręczyć zadanie do zwykłego czatu. Zweryfikowany [DEC-013](https://github.com/SirRosa/AST-Command-Center/commit/4c009cef33d4c168b9afab60009c1c3f2c76f87b) dotyczy ręcznego panelu i historycznego źródła tylko do odczytu. Wewnętrzni pomocnicy mogą wspierać analizę raportów; nie zastępują jawnego adresata, potwierdzenia gotowości i odbioru w workflow CC. Nie utożsamiamy też limitu operacyjnego CC z dostępną równoległością Clementine ani z jednym fizycznym stanowiskiem testowym.

## 4. Co już sprawdziliśmy

- **OPT:** rozdzielono audyt tylko do odczytu, weryfikowane sprzątanie i bezstratną próbę kompresji. Usuwanie dostało konkretne, zweryfikowane pliki, nie ogólną zgodę na czyszczenie całych katalogów. Próbkę po kompresji porównano po rozpakowaniu, oryginał zachowano. To dowód przydatności podziału, nie automatycznego bezpieczeństwa większego czyszczenia ani prognoza oszczędności dla całego dysku.
- **RIG-Helper:** niezależna analiza zestawiła wymagania pełnego rigu z ograniczeniami istniejących ścieżek testowych. Główny wykonawca nie miał czekać na pomocnika. Taki wynik pozwala odrzucić błędny kierunek, ale nie jest wynikiem z rozgrywki.
- **CP43:** trwały właściciel testu dostarczył [sprawdzalny wynik z rozgrywki MP](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/10d16dbe35e47b14880fd30da315c3df9372866e). To dobry wzór końcowego dowodu z konkretnego buildu, nie dowód przewagi jednego modelu.

## 5. Rekomendowany podział pracy

1. **Właściciel pracuje, pomocnik nie blokuje.** Utrzymuj istniejącego właściciela w zwykłym czacie, a subagentowi zleć jedną odpowiedź potrzebną do decyzji. Jedna osoba lub rola integruje zmianę. GP-026 dostaje rzeczywisty bloker wymagający decyzji, zgodnie z [AGENTS.md](AGENTS.md), nie dodatkowe potwierdzenie rutynowej decyzji.
2. **Pakiet przydziału:** cel, przypięty stan wejścia, jeden oczekiwany dowód, dozwolone zapisy/narzędzia, warunek stopu i wskazanie, kto ma wykonać następny krok. W repo zapisuj wynik potrzebny następcy, nie pełną wymianę wiadomości.
3. **Sprawdzenie końcowe:** Clementine rozróżnia raport subagenta od własnej weryfikacji. Dla dysku sprawdza odzyskane miejsce i chroni dane unikalne, zapis gry, backup i pracę Astry/GP-040. Dla Unreal sprawdza właściwy build, mapę, tryb, kontroler i zachowanie w grze. Dla CC odróżnia przygotowanie ręcznego zadania od faktycznego doręczenia i odbioru.
4. **Nie dodawaj pomocnika dla samej aktywności.** Kiedy blokuje jeden build, zapełniony dysk lub jedno stanowisko, więcej czatów nie usuwa ograniczenia. Pomocnik ma sens, jeśli zdejmie z właściciela konkretne zadanie lub dostarczy dowód, którego brakuje.

Astra/Codex to odrębna opcja eskalacji zgodnie z profilem projektu; ten dokument nie upoważnia do jej uruchamiania. Aktualizować porównanie po nowych sprawdzonych próbach, a nie na podstawie samych deklaracji o możliwościach.
