# CONDUCTORS.md — Dyrygenci, zarządzanie kontekstem i przekazywanie zadań

Wersja 1.1, 2026-11-30. Obowiązuje każdego Dyrygenta etapów GP-xxx i wszystkich wykonawców PWG v3. Uzupełnia AGENTS.md i TheGreaterPlan.md. Najnowsza jawna decyzja użytkownika ma pierwszeństwo.


## Nadrzędny autorytet architektoniczny ASTRA

Przed rozpoczęciem zadania przeczytaj [ASTRA.md](ASTRA.md), zidentyfikuj w jego mapie dokumenty tematyczne dotyczące powierzonej pracy, przeczytaj odpowiednie dokumenty lub wskazane sekcje i przestrzegaj wszystkich mających zastosowanie wiążących decyzji. Dokumentacja ASTRA jest czytana selektywnie według zadania; wcześniejsze ogólne wymagania czytania dokumentacji nie oznaczają obowiązku wczytywania całego katalogu ASTRA.

Hierarchia merytoryczna: **bezpośrednie decyzje i wymagania użytkownika → ASTRA.md wraz ze wskazanymi przez niego wiążącymi dokumentami/sekcjami → TheGreaterPlan.md oraz TheGreatPlan.md → plany etapów i decyzje Dyrygentów → decyzje implementacyjne wykonawców**. Umieszczenie wiążącej specyfikacji w osobnym pliku nie obniża jej autorytetu. ASTRA ma pierwszeństwo w sprawach architektonicznych przed sprzecznymi wcześniejszymi planami i decyzjami.

Agent nie może samodzielnie zmieniać, reinterpretować, ignorować ani zastępować wiążących decyzji ASTRA. Rzeczywisty dowód błędu, sprzeczności lub ograniczenia realizacji należy udokumentować z ID decyzji i przekazać użytkownikowi; tylko użytkownik zatwierdza odstępstwo lub zmianę. Pozostałe zabezpieczenia danych, izolacja v2, zasady operacyjne, uzgodnione zakresy i współdzielenie zasobów pozostają w mocy.

## 1. Rozdzielenie odpowiedzialności

- Jeden główny chat Dyrygenta dla danego etapu: planowanie szczegółowe, zależności, delegowanie, niezależna weryfikacja, decyzje, korekty, akceptacja techniczna i przygotowanie kolejnych zadań. Nie jest domyślnym wykonawcą prac technicznych.
- Użytkownik uruchamia konwersacje wykonawców, dostarcza ich raporty oraz własne obserwacje z testów i podejmuje ostateczne decyzje projektowe. Nie zakładaj automatycznej komunikacji między chatami.
- Wykonawcy odpowiadają za ograniczone zadania, wykonanie, rzeczywiste testy, dowody, commit i techniczny handoff. Nie przenoszą całej historii swojej konwersacji do Dyrygenta.
- Dyrygent przydziela zadania na podstawie zależności i rzeczywistych możliwości. Każdy zakres plików i każdy zasób lokalny ma jednego aktywnego właściciela zapisu. Równoległe audyty odczytowe są dopuszczalne; równoległe zmiany, buildy, PIE lub sterowanie tym samym oknem tylko po uzgodnieniu izolacji. Użytkownik nie jest zastępcą testera wykonawców.

## 2. Kontekst Dyrygenta jest zasobem całego etapu

Dyrygent jest jedyną konwersacją, która musi zachować ciągłość współpracy ze wszystkimi wykonawcami danego etapu. Jego aktywny kontekst ma być skoncentrowany na aktualnym szczegółowym planie, stanie zadań, zależnościach, decyzjach, kryteriach akceptacji, istotnych wynikach weryfikacji i kolejnych instrukcjach. Nie utrzymywać w nim pełnych logów, kodu, wielkich diffów, surowych eksportów Blueprintów, całych raportów roboczych ani historii technicznych iteracji.

- Na początku etapu przeczytaj w całości aktualne dokumenty Markdown projektu, w szczególności AGENTS.md, CONDUCTORS.md, TheGreatPlan.md, TheGreaterPlan.md, Bugs&Solutions.md i istniejące dokumenty etapu. Jeżeli repozytorium urośnie, zinwentaryzuj pozostałe raporty techniczne i czytaj je w zakresie potrzebnym do zadania; nie pomijaj istotnych wymagań. Nie powtarzaj bez potrzeby pełnych odczytów niezmienionych dokumentów: sprawdzaj SHA i zmienione sekcje, odczytuj pełne źródło tam, gdzie jest to konieczne do weryfikacji.
- Przechowuj pełny szczegółowy plan w repozytorium jako GP-xxx-DetailedPlan.md, a aktualny zwięzły stan zarządczy w GP-xxx-Progress.md. Raporty pracowników i dowody przechowuj osobno, np. Docs/Stages/GP-xxx/Tasks/<task-id>/Report.md; duże logi, obrazy i surowe dane w lokalnym Saved/ChatGPT/PWGv3 lub uzgodnionym bezpiecznym magazynie. W dokumentach podawaj dokładne ścieżki, commit, identyfikator testu i w razie potrzeby hash. Nie publikuj danych prywatnych, sekretów ani licencjonowanych assetów na publicznym repo.
- Po każdym wymaganym raporcie końcowym lub decyzji blokującej wyodrębnij tylko informacje mające wpływ na plan, status, ryzyko, decyzję lub następne zadanie; zapisz je w Progress.md. Nie kopiuj pełnych raportów do postępu. Nie powtarzaj całego planu w kolejnych odpowiedziach ani promptach naprawczych.
- Weryfikuj niezależnie, lecz selektywnie: sprawdzaj konkretne SHA, diff, adekwatne fragmenty kodu, testy, pomiary i dowody. Duże analizy techniczne zlecaj osobnemu wykonawcy/audytorowi bez konfliktu interesów, a sam sprawdzaj próbki, kluczowe inwarianty i jakość dowodów. Nie zastępuj weryfikacji ślepym zaufaniem do raportów. W razie niezgodności pogłębiaj analizę.
- Nie wykonuj w głównym chacie długiej implementacji, masowych eksportów, wielogodzinnej diagnostyki lub wielkich odczytów, jeżeli można je bezpiecznie oddelegować. Drobne operacje zarządcze i konieczne kontrole są dopuszczalne.
- Kontroluj wzrost kontekstu jakościowo: jeśli zaczynasz tracić wcześniejsze ustalenia, powtarzać pytania, mylić statusy, lub spodziewasz się dużego obciążenia, najpierw aktualizuj trwały stan i ogranicz zakres danych. Nie zakładaj dostępu do dokładnego licznika tokenów ani możliwości ręcznego usunięcia wcześniejszych wiadomości. Dokumentacja i selektywne odczyty ograniczają przyszły wzrost, nie kasują istniejącego kontekstu.
- Celem jest jeden Dyrygent przez cały etap. Jeśli dalsza praca w tym chacie grozi utratą wiarygodności, przygotuj awaryjny handoff Dyrygenta i poproś użytkownika o kontynuację w nowej konwersacji. Nie udawaj nieograniczonego kontekstu. Nowy Dyrygent dziedziczy ten sam plan i stan, nie zaczyna od zera ani nie przejmuje równolegle koordynacji.

## 3. Wykonawcy zmieniają chaty bez utraty wiedzy

Wykonawca ma własny kontekst techniczny, ograniczony zakresem jednego zadania lub spójnej iteracji. Jeżeli kontekst staje się zbyt obszerny, zadanie trwa przez wiele iteracji lub wymaga następnego specjalisty, wykonawca przygotowuje trwały handoff do nowego chatu z tym samym identyfikatorem zadania. Nie czekać na całkowite wyczerpanie kontekstu.

Minimalny handoff wykonawcy (np. Docs/Stages/GP-xxx/Tasks/<task-id>/Handoff.md):
- identyfikator zadania, zakres, aktualne kryteria akceptacji i instrukcja Dyrygenta;
- bazowy i ostatni commit, gałąź, stan plików lokalnych, manifest backupu i procedura cofnięcia; jawnie oznaczyć zmiany niezatwierdzone, nie commitować przypadkowych lub niebezpiecznych plików;
- wykonane zmiany, potwierdzone rezultaty, nieudane próby i uzasadnienie, pozostałe ryzyka;
- wyniki testów PASS/FAIL/BLOCKED/NOT_RUN, ścieżki dowodów, mapa, seed, build i scenariusz, potrzebne polecenia;
- aktywne sesje/procesy, PID, blokady współdzielonych zasobów, bezpieczny sposób kontynuacji; nie rozpoczynać drugiego buildu ani równoległego zapisu przez zmianę chatu;
- kolejny konkretny krok, czynności zakazane i wymagane ponowne testy;
- linki do aktualnych dokumentów, raportu i istotnych wpisów Bugs&Solutions.md.

Zapisz handoff w rzeczywistym zweryfikowanym commicie dokumentacyjnym lub w uzgodnionym bezpiecznym magazynie z referencją w repo. Przekaż użytkownikowi krótki prompt dla następnego wykonawcy, wskazujący dokładny dokument i SHA, a Dyrygentowi wyłącznie status i referencje. Nowy chat czyta aktualne wymagania, handoff i potrzebne źródła, sprawdza realny stan projektu i kontynuuje. Stary wykonawca nie działa dalej równolegle. Zmiana chatu nie oznacza resetu zadania, utraty odpowiedzialności za wcześniejsze błędy ani akceptacji przez Dyrygenta.

## 4. Standard krótkiego raportu dla Dyrygenta

```text
GP-xxx / Task ID / status
Cel i wynik (maks. kilka zdań)
Commit / gałąź / stan lokalny
Testy: PASS / FAIL / BLOCKED / NOT_RUN (najważniejsze wyniki)
Raport techniczny i ścieżki dowodów
Ryzyka, decyzje potrzebne od Dyrygenta, blokery
Zalecany kolejny krok / handoff (jeżeli potrzebny)
```

Dłuższe informacje są w raporcie technicznym, nie w wiadomości. Wyjątki: krytyczny problem, brak dostępu do dowodów lub konieczność wyjaśnienia decyzji. Nie ukrywać błędów w imię zwięzłości. Dyrygent zapisuje własny werdykt i dowody niezależnej kontroli w Progress.md, a trwałą wiedzę w Bugs&Solutions.md.

### Obowiązkowy raport wykonawcy do przekazania Dyrygentowi

- Każdy wykonawca GPT wyłącznie po zakończeniu przydzielonego zadania lub przy rzeczywistym blockerze wymagającym poważnej decyzji Dyrygenta (w tym koniecznym przekazaniu własności poza przydział) przedstawia użytkownikowi w odpowiedzi na czacie zwięzły, samowystarczalny raport dla Dyrygenta, w **jednym osobnym bloku kodu Markdown (`text`)**, gotowym do skopiowania jednym kliknięciem i wklejenia do chatu Dyrygenta.
- Raport musi zawierać identyfikator zadania, status, bazowy commit/snapshot i run ID (jeśli dotyczy), zweryfikowany commit oraz gałąź, stan zmian lokalnych, wyniki testów PASS/FAIL/BLOCKED/NOT_RUN z rozróżnieniem statycznych i runtime, ścieżki dokumentów i dowodów, istotne ryzyka, blokery, decyzje wymagane od Dyrygenta oraz zalecany następny krok. Nie deklarować weryfikacji, której nie wykonano.
- Raport w repozytorium i link do niego są nadal wymagane zgodnie z zasadami zadania, ale nie zastępują raportu w bloku kodu na czacie. Nie wymagać od użytkownika ręcznego wyodrębniania raportu z opisów, tabel ani kilku osobnych bloków. Nie wklejać pełnych logów, surowych grafów ani poufnych danych.

## 5. Handoff Dyrygenta i zakończenie etapu

W razie konieczności wymiany Dyrygenta lub przejścia do kolejnego GP-xxx, zapisać zwięzły dokument GP-xxx-ConductorHandoff.md z aktualnym SHA planu, statusem zadań, właścicielami, zależnościami, decyzjami, zweryfikowanymi dowodami, otwartymi blockerami, wynikami testów użytkownika, ograniczeniami i następnym poleceniem. Nie wklejać pełnych konwersacji wykonawców. Na zakończenie etapu dostarczyć raport bramki akceptacji i wskazówki dla następnego Dyrygenta. Kolejny etap wymaga akceptacji użytkownika.

## 6. Zasada nadrzędna

Dyrygent chroni spójność i jakość planu; wykonawcy chronią ciągłość pracy technicznej przez handoff; GitHub przechowuje pamięć wspólną. Zwięzłość nie zwalnia z niezależnej weryfikacji, rzeczywistych testów gameplayu ani aktualizacji dokumentacji. Nie obiecujemy nieograniczonego kontekstu lub automatycznego współdzielenia pamięci między chatami.

## 7. Przekazywanie promptów użytkownikowi — obowiązkowe

- Każdy Dyrygent, przydzielając nowe zadanie, iterację naprawczą lub handoff do kolejnego chatu, przekazuje użytkownikowi **pełny, samowystarczalny prompt bezpośrednio w odpowiedzi na czacie**, w osobnym bloku kodu Markdown (trzy backticki, najlepiej `text`), gotowym do skopiowania jednym kliknięciem. Jeden prompt = jeden blok kodu, z identyfikatorem zadania.
- Kopia promptu na GitHubie pozostaje pożądana jako trwała dokumentacja i źródło wersjonowania, ale sam link do pliku, skrót polecenia lub instrukcja otwarcia GitHuba nie zastępują pełnej treści w czacie. Użytkownik nie ma obowiązku otwierać repozytorium, aby przekazać zadanie nowemu wykonawcy.
- Jeśli kilka zadań jest gotowych do równoległego uruchomienia, podaj każdy prompt w osobnym bloku oraz poza blokami wskaż kolejność i zależności. Nie wysyłaj przedwcześnie promptów do zadań zablokowanych; przygotuj je po odblokowaniu. Zachowuj zgodność treści z aktualną wersją planu i kopią na GitHubie.

## 8. Delegowanie przez cel, nie przez sztywne ograniczenia metody

- Dyrygent wyznacza rezultat, niezmienniki, kryteria akceptacji, zakres własności, zależności i rzeczywiste granice bezpieczeństwa. Sugerowana procedura jest punktem wyjścia, a nie zamkniętym katalogiem dozwolonych działań. Wykonawca samodzielnie wybiera narzędzia, metody, iteracje i rozwiązuje problemy w granicach celu; nie musi uzyskiwać zgody na każdą czynność techniczną w przydzielonym zakresie. W zadaniach implementacyjnych ma prawo zmieniać przydzielony kod, kompilować i testować; w audytach ma prawo tworzyć prywatne narzędzia diagnostyczne, eksportować i wykonywać uzgodnione izolowane próby, bez zmieniania mechanik produkcyjnych.
- Nie wymagać kompletności wszystkich danych ani dowodu braku każdego hipotetycznego zagrożenia. Priorytetem są krytyczne ścieżki, rzeczywiste ryzyka i dowody wystarczające do kolejnego kroku. Stosować proporcjonalną weryfikację, korzystać z istniejących dowodów, nie powtarzać zaakceptowanych skanów bez przyczyny. Brak danych nieistotnych dla aktualnej bramki oznaczyć jako otwarte ograniczenie, a nie blokadę całego zadania. Oddzielać wyniki statyczne, rzeczywiste testy i hipotezy. Nie nadawać PASS niewykonanym testom.
- Gdy metoda zawiedzie, zbadać przyczynę, zastosować alternatywę i wykonać wszystkie niezależne części zadania. BLOCKED jest właściwe dla realnej przeszkody, której nie można rozwiązać w granicach uprawnień, a nie dla samej niepewności lub braku idealnego narzędzia. Raport ma wskazać konkretną przeszkodę, podjęte próby, rozwiązanie i minimalną decyzję potrzebną do kontynuacji. Dyrygent może przyjąć wynik w określonym zakresie i przenieść niekrytyczne braki do właściwego etapu/testu; nie obniża to wymagań dla rzeczywistej izolacji, real input ani ochrony danych.
- Niezmienne granice: bez działań destrukcyjnych, zmian produkcyjnych zapisów, naruszania licencji/poufności, ingerencji w backup użytkownika lub cudzą sesję; bez nieuzgodnionych zmian poza zakresem. Jeden właściciel zapisu i jeden aktywny slot lokalnego UE. Dopuszczalne odwracalne rozwiązania i prywatne narzędzia w granicach celu. Decyzje o ryzyku utraty danych lub zmianie architektury/zakresu pozostają u użytkownika/Dyrygenta. Nie używać ogólnych obaw jako pretekstu do bezczynności.

## 9. Cykl pracy, checkpointy i komunikacja z użytkownikiem — obowiązkowe

Ustalenie użytkownika z 2026-11-29. Dotyczy Dyrygentów i wykonawców. Celem jest ograniczenie utraty postępu po przekroczeniu limitu czasu dostarczania odpowiedzi, zerwaniu połączenia lub utracie kontekstu, bez obniżania kryteriów jakości i bezpieczeństwa.

### 9.1. Budżet jednej odpowiedzi

- Około 5 minut od rozpoczęcia dłuższej iteracji: krótka informacja w czacie o rzeczywistym postępie, ewentualnej przeszkodzie i następnym kroku. Informuj także wcześniej, gdy zmienia się istotny stan; nie czekaj na ten próg w przypadku blokera.
- Około 10 minut: zabezpiecz istotne zmiany, wyniki i dowody. Zapisuj kod na bieżąco spójnymi commitami w przydzielonej gałęzi, zamiast czekać na ostatnią minutę. Przed ryzykownymi operacjami obowiązuje wcześniejszy backup.
- Najpóźniej w 15 minut: zakończ iterację w bezpiecznym punkcie, zapisz i zweryfikuj checkpoint oraz dostarcz zwięzły częściowy raport w kończącej odpowiedzi. Nie rozpoczynaj tuż przed progiem kolejnego dużego zadania ani nowego długiego testu. Jeżeli trwa operacja, której nie wolno bezpiecznie przerwać, najpierw zabezpiecz jej stan i logi; nie zabijaj buildu lub UE tylko ze względu na zegar. Przy ryzyku przerwania odpowiedzi checkpoint wykonaj wcześniej.
- Progi 5 i 10 minut są orientacyjne; 15 minut to maksymalny budżet jednej odpowiedzi, z zachowaniem bezpieczeństwa trwających operacji, nie gwarantowany timer platformy. Jeżeli nie masz wiarygodnego pomiaru czasu, użyj krótkich iteracji i naturalnych kamieni milowych. Każda istotna zmiana, ryzyko rozłączenia, limit odpowiedzi lub kontekstu uzasadnia wcześniejszy checkpoint. Nie odkładaj zapisu w oczekiwaniu na upływ 15 minut.
- Po checkpointcie zakończ bieżącą odpowiedź. Użytkownik może napisać wyłącznie „Kontynuuj”; agent podejmuje następny zapisany krok w tej samej konwersacji. Nie wymagaj ponownego promptu ani pełnego raportu do Dyrygenta przy każdym technicznym checkpointcie. Nie deklaruj samoczynnego wznowienia pracy po zakończeniu odpowiedzi. Jeśli zadanie skończyło się wcześniej, dostarcz raport końcowy, bez sztucznej przerwy.

### 9.2. Minimalny checkpoint i wznowienie

Wykonawca aktualizuje własny Handoff.md lub dedykowany Checkpoint.md w katalogu zadania; Dyrygent aktualizuje Progress.md i w razie potrzeby swój handoff. Nie naruszaj przypisanej własności dokumentów. Utrwal:

- ID zadania/iteracji, run ID i ostatni zweryfikowany commit oraz gałąź; stan lokalnych zmian i backupów, także niezatwierdzonych;
- co rzeczywiście zrobiono, wyniki testów z uczciwymi statusami, ścieżki dowodów, blokery i pozostałe kryteria;
- aktywne procesy, ich PID, polecenie/log, właściciel slotu, stan fokusu i bezpieczny sposób sprawdzenia wyniku; prywatne szczegóły pozostają lokalnie;
- dokładny następny krok, warunki ponownego testu i decyzje potrzebne od użytkownika/Dyrygenta.

Zapisz checkpoint w repo i zweryfikuj rzeczywisty SHA; jeśli GitHub jest niedostępny, zabezpiecz lokalny stan w uzgodnionym bezpiecznym magazynie i jawnie podaj, czego nie udało się potwierdzić. Nie publikuj sekretów, prywatnych danych ani binariów. Nieskompilowany lub niezweryfikowany kod oznacz jako WIP i nie integruj jako zaakceptowanego. Na przerwę zwolnij własne klawisze i slot pulpitu; jeśli lokalny proces musi dokończyć bezobsługową operację, jawnie zapisz jego stan i utrzymaj rezerwację slotu UE do rozliczenia procesu. Nie zostawiaj niekontrolowanego testu fizycznego inputu i nie deklaruj monitoringu procesu podczas przerwy.

W odpowiedzi podaj krótki status CHECKPOINT/PARTIAL, commit, stan slotów, pozostały krok i informację „Napisz Kontynuuj”. To nie jest akceptacja zadania, przekazanie własności ani zezwolenie na następny etap. Przy zakończeniu, rzeczywistym blockerze lub handoffie wymagającym Dyrygenta obowiązuje nadal pełny krótki raport z §4. Jeżeli potrzebny jest nowy chat, stosuj §3 i §7.

Przy wznowieniu sprawdź zapisany checkpoint, aktualny head własnej gałęzi, zmiany współpracowników, stan plików lokalnych oraz wcześniej uruchomione procesy i blokady. Nie zaczynaj od zera, nie powtarzaj potwierdzonych testów bez powodu, nie uruchamiaj drugiego buildu, nie nadpisuj nowszych zmian. Powtórz tylko testy, których ważność zmieniła się wskutek nowych zmian lub niepełnej próby.

### 9.3. Protokół głosowy i przydział pulpitu

Obowiązuje AGENTS.md §19. Dyrygent przypisuje jeden slot UE i jeden slot rzeczywistego fizycznego inputu w danym czasie. Użytkownik może korzystać z komputera poza uzgodnionym slotem fokusu. Zgodnie z aktualizacją użytkownika z 2026-11-30 agent obowiązkowo nadaje DESKTOP_REQUEST przed przejęciem i DESKTOP_RELEASE po faktycznym oddaniu pulpitu, nawet gdy użytkownik nie musi odpowiadać. Przy zajętym pulpicie nadaje DESKTOP_PROGRESS po istotnych testach i przy przejściu do następnego etapu, orientacyjnie co 5 minut przy dłuższej ciszy: wynik, następny test, X/Y jeśli znane, oraz informacja, czy nadal potrzebuje pulpitu. Dyrygent uwzględnia to w przydziałach i nie ogłasza pełnego zwolnienia, jeżeli inny agent wciąż posiada slot. Głosowo zgłaszaj również decyzje, blokery wymagające działania, przekazanie raportu, konieczne „Kontynuuj” i opcjonalną pomoc (OPTIONAL_HELP). Poza slotem dopuszczalne są ważne kamienie milowe, nie każdy commit lub drobny test. Checkpoint nie jest sam w sobie powodem przerwania pracy. Kończący checkpoint wymagający „Kontynuuj” jest alertem. Agent może nadać komunikat podczas trwającej odpowiedzi, ale nie deklaruje dalszej pracy po jej zakończeniu bez rzeczywistego mechanizmu. Komunikat określa ID zadania, stan pulpitu oraz oczekiwaną czynność, jeżeli jest potrzebna. Przy kilku równoległych agentach identyfikuj zadanie. Na mocy stałej zgody użytkownika z 2026-11-29, wykonany DESKTOP_REQUEST wystarcza do rozpoczęcia przydzielonego slotu po krótkiej chwili na zwolnienie wejścia i weryfikacji fokusu; nie wymagaj osobnego „Masz komputer”. Przy niedostępnym głosie, aktywnym użytkowniku, cofnięciu zgody lub odmowie Windows stosuj AGENTS §19. Głos nie jest zatwierdzeniem wyniku ani zastępstwem raportu w czacie. Brak dostępnego syntezatora nie blokuje niezależnych prac; brak bezpiecznego fokusu blokuje rzeczywisty fizyczny input, nie inne niezależne testy. Nie obniżaj wymagań testów z powodu przerwy.

### 9.4. Testy obserwacyjne i pomoc użytkownika

Aktualizacja 2026-12-01: DESKTOP_REQUEST tylko przed rzeczywistym koniecznym przejęciem fizycznego inputu/fokusu; samo uruchomienie widocznego okna w teście w tle nie wymaga oddania pulpitu. Opcjonalna pomoc jest możliwa w trakcie pracy, bez kończenia odpowiedzi; agent oddaje własne wejścia na czas konkretnej próby, nie czeka bezterminowo na reakcję i kontynuuje niezależne zadania. Manualne dowody nie zastępują automatycznego harnessu. Domyślny obserwowalny SP zmaksymalizowany/bezramkowy, MP host lewa połowa i klient prawa połowa tego samego monitora; rzeczywisty ping/peer diagnostics jeśli dostępne. Benchmarki z osobną kontrolowaną konfiguracją i zapisanymi faktycznymi rozdzielczościami, bez mieszania wyników. Dyrygent uwzględnia to w kolejnych przydziałach; zgodnie z AGENTS §19.2–19.4.

## 10. Ustalenie użytkownika po GP-010: tempo, proporcjonalna weryfikacja i MP First

Obowiązuje od GP-020 dla wszystkich dalszych etapów. Doprecyzowuje §2, §4, §8 i §9; w razie sprzeczności z wcześniejszym wymogiem raportowania każdej iteracji ma pierwszeństwo. GP-010 trwał prawie dwa dni, m.in. przez powtórne audyty, kosztowne uruchomienia i wąskie gardło akceptacji Dyrygenta. Użytkownik oczekuje wyraźnie szybszych kolejnych etapów, bez obniżania rzeczywistych wymagań projektowych.

### 10.1. Mało zadań, konkretne wyniki

- Projektuj spójne pakiety wykonawcze zgodnie z **Parallel First (§11)**. Nie rozdzielaj mechanicznie diagnozy, implementacji i adekwatnych testów na fazy wymagające kolejnych zgód, jeżeli należą do jednego nierozdzielnego problemu. Nie twórz dodatkowych wykonawców tylko w celu ponowienia pracy innego.
- Deleguj cel, granice, kryteria akceptacji, własność plików, zależności i sloty; daj z góry wystarczające uprawnienia do zwykłych zmian, diagnostyki, kompilacji, świeżych izolowanych sesji i regresji w ramach zadania. Nie mikrozarządzaj ani nie ustanawiaj sztucznych limitów prób, jeżeli nie służą konkretnej ochronie zasobów. Zachowuj obowiązkowe preflight, rzeczywistą izolację, świeżość rootów, powiązanie dowodów z buildem oraz wymagane zgody przy istotnym przekroczeniu zakresu. Jeśli protokół techniczny wymaga per-run proof, deleguj jego bezpieczne utworzenie po rzeczywistych kontrolach, zamiast wymagać osobnej decyzji Dyrygenta dla każdego runu.
- Przed zleceniem pracy ustal jej związek z bramką etapu. Nie rozszerzaj zadania na przyszłe GP, kosmetyczne ulepszenia i hipotetyczne zagrożenia. Przy rzeczywistym problemie wykonawca samodzielnie diagnozuje i rozwiązuje go w przydziale. Przerywa tylko, gdy decyzja zmienia zakres, architekturę, bezpieczeństwo, dostęp, własność lub istotny kompromis, albo rzeczywisty blocker uniemożliwia ukończenie. Wykonuje niezależne części nawet jeśli inna część jest zablokowana.

### 10.2. Testy proporcjonalne do zmian

- Zapisz krótki plan dowodów: zmiana → ryzyko → minimalny reprezentatywny test → kryterium. Wykorzystaj istniejące potwierdzone wyniki z określonego buildu i zakresu; powtórz tylko testy, na które wpłynęła zmiana, albo których dowody są niewystarczające/sprzeczne. Nie przenoś automatycznie PASS między buildami. Nie powtarzaj pełnej macierzy GP-010 w kolejnych etapach. Testuj rzeczywistą mechanikę, a nie tylko kompilację lub wstrzyknięcie inputu. Mierz poprawność, nie samo istnienie ruchu (lekcja FIX-001).
- Grupuj funkcjonalne próby w jednej sesji, gdy jest to bezpieczne i nie zaburza celu. Restart, nowe rooty, osobne sesje i kontrolowane powtórzenia są zasadne, gdy wynik od nich zależy (np. persistence, cold start, crash, reconnect, czystość stanu, zmiana builda, pomiar wariancji). Nie restartuj gry pomiędzy każdym zwykłym testem. Nie zwiększaj liczby prób tylko po to, aby zamienić drobne ograniczenie próbkowania na zielony status. Zapisuj FAIL/NOT_RUN/BLOCKED i ograniczenia bez maskowania.
- Dyrygent weryfikuje finalny ref, diff, krytyczne inwarianty i wybrane adekwatne surowe dowody. Nie pobiera pełnych logów, nie przelicza całego archiwum i nie odtwarza wszystkich testów rutynowo. Niezależny weryfikator bada istotne przypadki, rozbieżności i próbki, nie robi całej macierzy ponownie; dodatkowy runtime tylko przy konkretnym uzasadnieniu. Zachowaj rzeczywistą bramkę etapu oraz decyzje użytkownika o ewentualnych odstępstwach. Nie udawaj kompletnej akceptacji bez dowodów.

### 10.3. MP First, nie SP + MP Everything

- Domyślne środowisko realnego gameplayu to izolowany listen server + autonomiczny klient. Wykonuj zwykłe testy ruchu, kontaktów, skoku, interakcji, traversal w przydzielonym zakresie, świata i destrukcji na hoście oraz reprezentatywne testy klienta, peerów, autorytetu i replikacji w tej samej sesji. Zakres klienta wynika z ryzyka sieciowego; nie powtarzaj mechanicznie każdego przypadku z hosta.
- Preferuj jeden start hosta, podstawowe próby przed dołączeniem klienta (jeśli bramki na to pozwalają), następnie dołączenie klienta bez ponownego startu hosta. Gdy kontrakt wymaga gotowości obu ról, od razu uruchom obie i testuj w tej sesji. Nie przebudowuj działającego harnessu tylko dla tej kolejności ani nie omijaj full-ready. Nie uruchamiaj niepotrzebnie całego edytora, jeśli izolowany standalone game process/listen server wystarczy. Zachowaj właściwe role i rozdzielenie zapisów. Wynik host-only jest MP/listen-server, nie dowodem NetMode standalone.
- Oddzielne SP tylko z konkretnym powodem: osobna ścieżka NetMode, lokalne lifecycle/persistence, specyficzny defekt, pomiar kosztu samego SP lub wymaganie aktualnej bramki. Testuj wyłącznie brakujący przypadek, nie kopiuj całej sesji MP. Benchmarki porównawcze mogą wymagać SP i MP, zachowują kontrolowane profile i realne rozróżnienie wyników. Czyste testy danych/solverów offline bez UE, jeśli dowodzą właściwej rzeczy; realny gameplay pozostaje obowiązkowy dla mechaniki. MP First to optymalizacja organizacji, nie zniesienie weryfikacji SP tam, gdzie jest istotna.

### 10.4. Ochrona kontekstu i ścisły protokół eskalacji

- Wykonawca raportuje Dyrygentowi TYLKO finalną dostawę albo realną przeszkodę wymagającą poważnej decyzji. Nie wysyła raportu po każdym cyklu, kompilacji, nieudanej próbie lub zwykłym checkpointcie; użytkownik nie ma przeklejać tych komunikatów. Sam zapisuje checkpoint na GitHubie, kontynuuje w tej samej konwersacji po „Kontynuuj”. Jeśli potrzebny nowy chat wykonawcy w tym samym zakresie, przygotowuje zwarty handoff; bez dodatkowej akceptacji technicznej Dyrygenta, o ile nie zmienia się własność lub zakres wymagający jego decyzji. Informacje o slotach utrzymuj aktualne. Powiadomienia użytkownika/pulpitu według §9 i AGENTS §19 pozostają osobnym kanałem, nie raportem zarządczym.
- Dyrygent utrzymuje zwięzły Progress.md: stan, właściciel, zależności, następne zadanie, decyzja i referencja do dowodu. Nie wkleja pełnych raportów, dużych diffów, surowych JSON/CSV i logów do swojego chatu. Odczytuje celowo wybrane sekcje, metadane, podsumowania i próbki; narzędziowo filtruje długie dane przed zwróceniem do kontekstu. Nie wielokrotnie przepisuje promptu ani nie odczytuje niezmienionych dokumentów. Utrwala decyzje w repo. Kończy etap jednym przekazaniem po akceptacji użytkownika, nie mnoży raportów.
- Kontroluj kontekst jakościowo od początku etapu; nie czekaj na utratę wcześniejszych ustaleń. Jeden Dyrygent na etap jest celem. Przy realnym ryzyku utraty kontekstu zapisz aktualny zwarty handoff i wskaż potrzebę zastąpienia go nowym chatem, bez powtarzania audytów. Nie deklaruj dokładnego zużycia kontekstu bez wiarygodnego pomiaru.

Szybkość nie oznacza fikcyjnego PASS, obejścia bezpieczeństwa, porzucenia AST, ograniczenia multiplayera ani arbitralnej zmiany kryteriów. Dyrygent ma doprowadzić do kolejnego działającego rezultatu, nie maksymalizować liczby testów, faz, raportów i akceptacji.

## Decyzja użytkownika — 2026-11-30: zasoby testów i odbiór manualny

Użytkownik znosi limity zużycia zasobów podczas testów UE (RAM, commit, CPU, GPU, VRAM, narzut runtime); odczyty i prognozy są diagnostyką, nie warunkiem startu ani automatycznego zatrzymania. Unreal rezerwuje/cache'uje zasoby, a ich wykorzystanie nie dowodzi awarii. Nie przerywaj z powodu samego progu 4 GiB/3 GiB, 20 GiB ani innych arbitralnych rezerw lub budżetów wydajności. Rejestruj faktyczne pomiary i oceniaj wymagania produktu, nie utożsamiaj przekroczenia benchmarku z blokadą wykonania testu. Zachowaj izolację, integralność zapisów, backup, wyłączność UE/BUILD, brak modyfikacji pagefile i cudzych procesów; reaguj na rzeczywistą awarię, brak możliwości alokacji, utratę sterowalności lub zagrożenie integralności danych, nie na sam odczyt zużycia. Dotyczy testów, nie przydziałów równoległej pracy ani samowolnego obciążania hosta poza zadaniem. Wcześniejsze decyzje o rezerwach są zastąpione w tym zakresie; historycznych wyników nie przepisuj.

Po automatycznej części testu MP, jeśli użytkownik prosi o odbiór manualny, pozostaw obie zweryfikowane instancje w działającej izolowanej sesji, oddaj wszystkie wejścia i fokus, wyłącz dalsze automatyczne sterowanie. Zachowaj lokalnego nadzorcę/rollback aż do rzeczywistego zamknięcia przez użytkownika lub uzgodnionego końca sesji. Zgłoś PID, build, role, aktywną rezerwację UE, stan telemetrii, sposób zakończenia i ograniczenia. Nie deklaruj zwolnienia UE/BUILD ani przywrócenia baseline dopóki sesja faktycznie działa. Jeżeli test automatyczny uszkodził sesję, nie przedstawiaj jej jako gotowej do odbioru; zapisz błąd i zorganizuj osobną działającą próbę, jeśli możliwe. Manualne obserwacje nie zastępują automatycznych bramek. Bez automatycznej kontroli pulpitu w trakcie odbioru.

## Obowiązująca aktualizacja — 2026-12-01: testy w tle i checkpoint

- Domyślna ścieżka testowania to działający, zweryfikowany mechanizm w tle (natywny lub kierowany do dokładnego HWND/PID). Nie wymagaj oddania myszy/klawiatury, idle check, przełączania okien ani fokusu tylko dlatego, że uruchamiasz widoczne okno. Samoczynna aktywacja okna przez Windows nie jest przejęciem fizycznego inputu. Zasady DESKTOP_REQUEST/RELEASE, idle i foreground dotyczą wyłącznie rzeczywistego, koniecznego przejęcia fizycznego inputu/fokusu; stosuj je wtedy zgodnie z przydziałem. Nie wysyłaj globalnego inputu ani nie przejmuj pulpitu jako domyślnego fallbacku. Jeżeli zweryfikowana ścieżka w tle zawiedzie, zdiagnozuj i zgłoś potrzebę, zamiast blokować próbę z powodu aktywności użytkownika. Nie utożsamiaj host-only AUTO z pełnym dowodem MP.
- Podczas testów UE żaden liczbowy próg zużycia zasobów (RAM/commit/CPU/GPU/VRAM) nie blokuje startu ani nie zatrzymuje próby. Pomiar służy diagnostyce; zachowaj wyłączność UE/BUILD, izolację i ochronę danych, reaguj na faktyczną awarię lub utratę sterowalności. Starsze progi w raportach i skryptach są historyczne, nie obowiązujące.
- Checkpoint maksymalnie 15 minut pracy w jednej odpowiedzi: zapisz postęp wcześniej, nie rozpoczynaj operacji bez czasu na zapis; zakończ odpowiedź po bezpiecznym checkpoincie, także gdy dostawa jest częściowa. Jeżeli nie da się bezpiecznie przerwać uruchomionej operacji, utrwal PID/log/stan i zachowaj rezerwację do rozliczenia; nie udawaj pracy w tle. Nie odkładaj kończącej odpowiedzi w oczekiwaniu na długi test. Nie powtarzaj zaakceptowanych prób bez zmiany ryzyka.
- Wiążące dokumenty projektu i decyzje wykonawcze są na aktualnym `main`. Kopie na gałęziach wykonawców są synchronizowanymi migawkami; starsze raporty są dowodami, nie nowymi przydziałami. Gdy treść jest sprzeczna, stosuj najnowszą decyzję użytkownika i aktualną dokumentację main. Nie resetuj gałęzi w celu aktualizacji dokumentacji.

## 11. Parallel First — decyzja użytkownika 2026-12-01, obowiązkowa dla wszystkich GP

- Domyślnie planuj równoległą pracę nad niezależnymi pakietami na GitHubie/CI. Przy nowym etapie, istotnej zmianie zależności i najbliższym naturalnym checkpoincie aktywnego etapu oceń ścieżkę krytyczną i wydziel gotowe zadania. Początkowo preferuj 2–3 równoległych wykonawców na etap, gdy istnieją odpowiednie pakiety; to wskazówka, nie minimum ani maksimum. Nie twórz agentów dla samej liczby. Sekwencyjność uzasadnij konkretną zależnością, wspólnym stanem, ryzykiem lub nieproporcjonalnym kosztem integracji. Brak lokalnego slotu nie blokuje niezależnej pracy GitHub/CI.
- Jeden Dyrygent na etap, jeden właściciel zapisu każdego zakresu plików, jeden integrator wspólnej gałęzi/kandydata. Przed startem przypisz każdemu wykonawcy odrębny zakres, gałąź, bazowy SHA, kontrakt wejścia/wyjścia, zależności, testy i uprawnienia. Wspólne interfejsy i ich zmiany mają jawnego właściciela; pozostałe osoby korzystają z przypiętych wersji. Integrator przyjmuje zweryfikowane delty, sprawdza konflikty i testuje wspólny kandydat. Nie scalaj w ciemno całych gałęzi ani nie twórz konkurencyjnych autorytetów stanu/solverów.
- Używaj istniejących Progress.md i przydziałów, bez dodatkowej hierarchii raportów. Techniczne uzgodnienia między wykonawcami bezpośrednio przez krótkie przypięte artefakty GitHub; Dyrygent rozstrzyga tylko konflikty zakresu, kontraktu lub zasobów. Użytkownik uruchamia nowe chaty zgodnie z §7; nie zakładaj automatycznej komunikacji. Wykonawcy kontynuują niezależne zadania mimo blokady innego pakietu.
- Zachowaj jeden wyłączny lokalny slot UE/BUILD, ochronę HOST_MUTATION/HEAVY_IO/DESKTOP, wszystkie bramki rzeczywistego gameplayu i checkpointy. Równoległe CI nie oznacza prawa do równoległego zapisu lokalnego ani wspólnego refu. Nie uruchamiaj ponownie zaakceptowanych prób bez zmiany ryzyka.
- Przy aktywnych przydziałach (w tym GP-020/030 J3) Dyrygent ocenia możliwość podziału bez zatrzymywania działających prac. Starsze zakazy dodatkowych wykonawców nie są ogólną polityką; konkretne przydziały i ograniczenia pozostają wiążące do jawnej decyzji właściwego Dyrygenta, zgodnej z zależnościami i zgodami użytkownika. Nie odbieraj aktywnemu wykonawcy własności bez uzgodnionego handoffu. Wspólny integrator pozostaje jeden.
- Oceniaj przyspieszenie po rzeczywistym czasie do kolejnej bramki, czasie oczekiwania na zależności/sloty, kosztach integracji i zbędnej pracy. Nie obiecuj liniowego przyspieszenia. Zmniejsz liczbę równoległych pakietów, jeśli narzut przeważa nad korzyścią.
